#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Offline loop contracts. The HTTP handler, git and lease tests use temporary roots."""
from contextlib import redirect_stderr
import importlib.util
import io
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import time
import unittest
from unittest.mock import Mock, patch
import zlib

TOOLS = Path(os.environ.get("MOVIAN_TOOLS_DIR", Path.home() / "ps5-tools"))
sys.path.insert(0, str(TOOLS))


def module(name):
    spec = importlib.util.spec_from_file_location(name, TOOLS / (name + ".py"))
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    return mod


class LoopPolicy(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        root = Path(tmp.name)
        self.repo = root / "repo"
        self.repo.mkdir()
        (root / "logs").mkdir()
        (root / "locks").mkdir()
        with patch.dict(os.environ, MOVIAN_REPO_DIR=str(self.repo), MOVIAN_TOOLS_DIR=str(root)):
            self.h = module("hybrid-orchestrator")
            self.w = module("watch-dashboard")
        self.w.ROOT = str(root)
        self.w.LOGS = str(root / "logs")
        self.w.LOOP_HALT = str(root / "HALT")
        self.w.LOOP_ORCH = str(root / "hybrid-orchestrator.py")
        self.w.CONTROL = "local"
        self.w.PREVIEW = False
        self.o = self.h.Orchestrator(self.h.build_parser().parse_args(["--allow-deploy"]))
        self.o.log = Mock()
        self.o._check_console = Mock(return_value=True)
        self.o.invoke_build = Mock(return_value={"ok": True})
        self.o._find_bin = lambda name: "/fixture/" + name
        self.addCleanup(self.o.exit_leases)

    def fixture_repo(self):
        self.note = self.repo / "docs" / "STATUS.md"
        self.note.parent.mkdir()
        self.note.write_text("# Status\n")
        for args in (["init", "-q"], ["config", "user.name", "Fixture"],
                     ["config", "user.email", "fixture@localhost"],
                     ["config", "commit.gpgsign", "false"], ["config", "core.hooksPath", "/dev/null"],
                     ["add", "docs/STATUS.md"], ["commit", "-qm", "base"]):
            self.o.git(*args).check_returncode()
        self.note.write_text("# Status\n\nHost results\n")

    def test_notes_heal_before_deploy(self):
        self.fixture_repo()
        self.o.invoke_build.side_effect = lambda: {"ok": self.o._held == {"repo"}}
        self.o.acquire_step("CODEX", 1, "seek", 5, True)
        self.o.invoke_build.assert_called_once()
        self.assertTrue(self.o.notes_recovered and self.o.clean_head())
        self.assertEqual(self.o._held, {"repo", "ps5"})
        self.assertEqual(self.o.git("show", "HEAD:docs/STATUS.md").stdout, self.note.read_text())
        self.assertIn("HOST-ONLY", self.h.HIST_PATH.read_text())

    def test_mixed_and_staged_preserved(self):
        self.fixture_repo()
        extra = self.repo / "source.cpp"
        extra.write_text("pending")
        self.o.acquire_step("CODEX", 1, "host", 5, True)
        self.assertFalse(self.o.deploy_enabled)
        self.o.exit_leases()
        extra.unlink()
        self.o.git("add", "docs/STATUS.md").check_returncode()
        index = self.o.git("write-tree").stdout
        self.o.acquire_step("CODEX", 2, "host", 5, True)
        self.assertEqual(self.o._held, {"repo"})
        self.assertEqual(index, self.o.git("write-tree").stdout)
        self.o.invoke_build.assert_not_called()

    def test_failed_or_racing_recovery(self):
        self.fixture_repo()
        self.o.invoke_build.return_value = {"ok": False}
        with self.assertRaises(RuntimeError):
            self.o.acquire_step("CODEX", 1, "host", 5, True)
        self.assertFalse(self.o._held)
        self.o.invoke_build.side_effect = lambda: {"ok": bool(self.note.write_text("another edit"))}
        with self.assertRaises(RuntimeError):
            self.o.acquire_step("CODEX", 2, "host", 5, True)
        self.assertFalse(self.o._held)
        self.assertEqual(self.o.git("log", "-1", "--format=%s").stdout.strip(), "base")
        self.assertEqual(self.o.git("diff", "--cached", "--quiet").returncode, 0)

    def test_cooldown_and_restoration(self):
        o = self.o
        with patch.object(self.h.time, "monotonic", return_value=123) as clock:
            o.park_codex()
            o.invoke_proc = Mock(return_value=dict(exit_code=1, timed_out=False, idle=False,
                                                  halted=False, error="limit", tool_calls=0, reply=""))
            self.assertFalse(o.retry_codex())
            o.invoke_proc.assert_not_called()
            clock.return_value = o.codex_retry_at
            self.assertFalse(o.retry_codex())
            self.assertFalse(o.st["use_codex"])
            self.assertFalse(o.retry_codex())
            o.invoke_proc.assert_called_once()
            clock.return_value = o.codex_retry_at
            o.codex_turn_done = True
            o.invoke_proc.return_value.update(exit_code=0, reply="OK", error="")
            self.assertTrue(o.retry_codex())
            self.assertTrue(o.st["use_codex"])
            self.assertFalse(o.pool_needed())
            self.assertIn("read-only", o.invoke_proc.call_args.args[0])
            self.assertNotIn("--dangerously-bypass-approvals-and-sandbox", o.invoke_proc.call_args.args[0])
            self.assertLess(len(o.invoke_proc.call_args.kwargs["stdin_text"]), 100)

    def test_fallback_captures_its_own_lease_snapshot(self):
        o = self.o
        self.fixture_repo()
        o.args.use_codex = False
        events = []
        def before():
            self.assertEqual(o._held, {"repo"})
            events.append("before")
            return "original"
        def worker(*args, **kwargs):
            self.assertFalse(o.deploy_enabled)
            events.append("worker")
            return {"reply": "DONE: fixture"}
        with patch.object(o, "run_intellect_lane", side_effect=worker):
            self.assertTrue(o.run_intellect_lane_if_available(1, 0, before))
        self.assertEqual(o.intellect_lane_before, "original")
        self.assertEqual(events, ["before", "worker"])
        self.assertNotIn("You are CODEX", o.new_intellect_fallback_prompt(1, 0))
        self.assertEqual(self.w.sel_validate({"intellect_review_every": 1})[0]["intellect_review_every"], 10)

    def test_escalations(self):
        o = self.o
        o.test_grok_allowed = Mock(return_value=True)
        o.note_primary_failure("CODEX", "seek", "failed", 1)
        self.assertFalse(o.grok_escalation_pending)
        o.note_primary_failure("CODEX", "seek", "failed", 2)
        self.assertIn("same step", o.grok_escalation_pending)
        o.grok_escalation_pending = ""
        o.note_primary_failure("CODEX", "new", "BLOCKED: runtime", 1)
        self.assertEqual(o.grok_escalation_pending, "blocker")
        for n in range(1, 7):
            self.assertEqual(o.grok_escalation_record(), n)
        self.assertFalse(o.grok_escalation_allowed("blocker"))
        with self.assertRaises(RuntimeError):
            o.grok_escalation_record()
        for bad in ({"grok_escalation_daily_cap": 7}, {"grok_escalation_only": False},
                    {"tandem": False}, {"openrouter_pool": "vendor/paid"}, {"openrouter_pool": ",,"}):
            self.assertIsNotNone(self.w.sel_validate(bad)[1])

    def post(self, path, body=b""):
        # Dispatch an in-memory POST through the real request handler. No listening socket.
        handler = self.w.H.__new__(self.w.H)
        handler.headers = {"Content-Length": str(len(body)), "X-Cockpit-Action": "1"}
        handler.path = path
        handler.rfile = io.BytesIO(body)
        handler._guard = lambda: "localhost"
        handler._is_authenticated = lambda: True
        handler._send = Mock()
        handler.do_POST()
        code, data = handler._send.call_args.args[:2]
        return code, json.loads(data)

    def test_review_blocks_before_halt_or_launch(self):
        self.h.HALT_PATH.write_text("paused")
        self.h.REVIEW_PATH.write_text("maintenance")
        with patch.object(self.o, "_run") as live, patch.object(self.w, "_loop_start_local") as launch:
            with redirect_stderr(io.StringIO()):
                self.assertEqual(self.o.run(), 75)
            self.assertEqual(self.post("/api/loop/start", b"{}")[0], 409)
            self.assertEqual(self.post("/api/loop/start")[0], 409)
            self.assertEqual(self.post("/api/loop/preview")[0], 200)
            launch.assert_not_called()
            live.assert_not_called()
        self.assertEqual(self.h.HALT_PATH.read_text(), "paused")
        self.assertFalse(Path(self.w.sel_file()).exists())

    def test_saved_start_to_codex_argv(self):
        w = self.w
        selection = dict(w.SEL_DEFAULTS, max_cycles=3)
        w.sel_save(selection)
        preview = self.post("/api/loop/preview")[1]
        self.assertEqual(w.configured_loop_args(), preview["args"])
        for body in (b"", json.dumps(selection).encode()):
            with patch.object(w, "loop_status", side_effect=[{"running": False}, {"running": True, "orch_pids": [1]}]), \
                    patch.object(w.time, "sleep"), patch.object(w.subprocess, "Popen") as launch:
                self.assertEqual(self.post("/api/loop/start", body)[0], 200)
                argv = launch.call_args.args[0]
            self.assertEqual(preview["args"], argv[2:])
            parsed = self.h.build_parser().parse_args(argv[2:])
            self.assertEqual(parsed.max_cycles, 3)
            self.assertTrue(parsed.use_codex and parsed.tandem and parsed.grok_escalation_only)
            self.assertEqual(argv[argv.index("--codex-service-tier")+1], "fast")
            self.o.args = parsed
            self.o.invoke_proc = Mock()
            self.o.invoke_codex("SHARED MEMORY fixture")
            self.assertEqual(self.o.invoke_proc.call_args.args[0][1:8],
                             ["exec", "--service-tier", "fast", "-m", "gpt-6.2-sol", "--effort", "high"])

    def test_host_preflight_and_blocked_are_not_acceptance(self):
        o = self.o
        o.changed_files = lambda: ""
        for i, (reply, want) in enumerate([("DONE: preflight", "HOST-ONLY"),
                                         ("DONE: host tests passed", "HOST-ONLY"),
                                         ("BLOCKED: offline", "BLOCKED"),
                                         ("HANDOFF NOTE\nresult: BLOCKED: offline\nDONE: preflight", "BLOCKED"),
                                         ("FAILED: bad build", "FAILED"),
                                         ("DONE: sent button", "HOST-ONLY")]):
            run = dict(reply=reply, attempted=False, exit_code=0, idle=False, timed_out=False, error="")
            reason = o.executor_failure("GROK", run, reply)
            outcome = o.cycle_outcome(run, reason)
            self.assertEqual(outcome, want)
            o.record_cycle(i, "GROK", "host check", outcome,
                           "HANDOFF NOTE\nresult: GREEN\nlast_good: bogus\n" + reply, reason)
            self.assertTrue(o.handoff_read()["result"].startswith(want))
            self.assertNotEqual(o.handoff_read()["last_good"], "bogus")
            self.assertEqual(self.w.parse_loop_history()[-1]["result"], want)
            self.assertEqual(self.w._hist_journal()[-1]["result"], want)
        self.assertEqual(self.w.loop_result("cycle 8 GREEN [GROK] Grok escalation: BLOCKED: missing"), "BLOCKED")
        self.assertEqual(self.w.loop_result("cycle 7 GREEN [LOCAL] host-only full self-check"), "HOST-ONLY")
        self.assertEqual(self.w.loop_result("cycle 7 FAIL [LOCAL] a green build failed"), "FAILED")

    def test_fresh_runtime_evidence(self):
        self.fixture_repo()
        head = self.o.git("rev-parse", "--short=7", "HEAD").stdout.strip()
        run = dict(tool_calls=4, exit_code=0, error="", snapshot={"started_at": time.time() - 3},
                   reply="ACCEPTANCE: seek pid=123 frame=frame.png trace=test.log\nDONE: seek")
        label = f"v76 {head} 2026-12-31 13:15"
        binary = self.repo / "build/app/PPSA99456/eboot.bin"
        binary.parent.mkdir(parents=True)
        binary.write_bytes(label.encode())
        frame = self.h.LOG_DIR / "frame.png"
        trace = self.h.LOG_DIR / "test.log"
        subprocess.run(["magick", "-size", "8x8", "gradient:", str(frame)], check=True)
        samples = "hw=5 pcm=50 pos_ms=60000\nhw=6 pcm=60 pos_ms=61000"
        data = f"PPSA99456 pid=123 {label}\ntorrent seek target_ms=60000\ninput seek complete\ntorrent picture after seek\n"
        trace.write_text(data + samples)
        self.assertFalse(self.o.runtime_proof(run))
        with patch.object(self.h, "PS5Upload") as api:
            self.o.deploy_enabled = True
            with patch.object(self.o, "_held", {"repo", "ps5"}):
                api.return_value.helper.return_value = (True, "")
                api.return_value.title_status.return_value = "PPSA99456 registered, running pid=123"
                api.return_value.title_crc.return_value = (len(label), zlib.crc32(label.encode()))
                run["runtime_proof"] = self.o.runtime_proof(run)
                self.assertTrue(run["runtime_proof"])
                self.assertEqual(self.o.cycle_outcome(run, ""), "GREEN")
                self.o.record_cycle(3, "CODEX", "seek", "GREEN", run["reply"], commit=head,
                                    proof=run["runtime_proof"])
                self.assertEqual(self.w._hist_journal()[-1]["result"], "GREEN")
                self.assertTrue(self.o.handoff_read()["last_good"].startswith("cycle 3: GREEN"))
                self.assertEqual(self.w.parse_loop_history()[-1]["result"], "GREEN")
                self.assertEqual(self.w.loop_result("cycle 3 GREEN [CODEX] seek :: " + run["runtime_proof"]), "GREEN")
                deploy = dict(run, reply=run["reply"].replace("seek", "deploy"))
                trace.write_text(data + "1/1 size and CRC32 matches, match\n")
                self.assertFalse(self.o.runtime_proof(deploy))  # preflight alone
                deploy["attempted"] = True
                self.assertTrue(self.o.runtime_proof(deploy))
                trace.write_text(data + "1/2 size and CRC32 matches, upload_dir\n")
                self.assertFalse(self.o.runtime_proof(deploy))
                trace.write_text(data + samples)
                (self.repo / "app").mkdir()
                source = self.repo / "app" / "change.cpp"
                source.write_text("pending edit")
                self.assertFalse(self.o.runtime_proof(run))
                source.unlink()
                api.return_value.title_crc.return_value = (len(label), 0)
                self.assertFalse(self.o.runtime_proof(run))
                api.return_value.title_crc.return_value = (len(label), zlib.crc32(label.encode()))
                original = frame.read_bytes()
                subprocess.run(["magick", "-size", "8x8", "xc:black", str(frame)], check=True)
                self.assertFalse(self.o.runtime_proof(run))
                frame.write_bytes(original)
                trace.write_text(data.replace("60000", "1000") + samples)
                self.assertFalse(self.o.runtime_proof(run))
                trace.write_text(data.replace("complete", "failed") + samples)
                self.assertFalse(self.o.runtime_proof(run))
                trace.write_text(data + samples.replace("pcm=60", "pcm=50"))
                self.assertFalse(self.o.runtime_proof(run))
                trace.write_text(data + samples)
                os.utime(frame, (1, 1))
                self.assertFalse(self.o.runtime_proof(run))

    def test_shared_tail_rotation_and_redaction(self):
        self.o.changed_files = lambda: ""
        with patch.object(self.h, "JOURNAL_MAX_BYTES", 1):
            for i in range(3):
                self.o.journal_append("LOCAL", "review", f"step {i}", "HOST-ONLY",
                                      notes="https://example.invalid/redaction-fixture")
        self.assertEqual(len(self.w._hist_journal()), 3)
        self.assertNotIn("redaction-fixture", self.o.journal_tail())
        self.assertIn("step 2", self.o.journal_tail())
        self.assertNotIn("step 0", self.o.journal_tail())
        self.assertLess(len(self.o.new_local_message()), 2100)
        self.assertLess(len(self.o.new_sidekick_message(1, "CODEX", "test", 1)), 2200)
        config = json.loads(self.o.local_env()["OPENCODE_CONFIG_CONTENT"])
        self.assertFalse(config["compaction"]["auto"])
        self.assertEqual(config["permission"]["*"], "deny")
        self.assertFalse(config["mcp"]["ps5upload"]["enabled"])

    def test_evidence_keeps_its_original_date(self):
        text = """## 2026-12-31 · Host checks only

Tests passed. The previous console deployment was verified.

## 2026-12-12 — M1

2026-12-12: Milestone 1 passed on the console.
"""
        today, earlier, _ = self.w.parse_status(text, "2026-12-31")
        self.assertEqual([x["status"] for x in today], ["HOST-ONLY"])
        self.assertEqual(earlier[0]["date"], "2026-12-12")
        self.assertEqual(earlier[0]["base_status"], "verified")
        self.assertEqual(self.w.parse_status(text, "2027-01-01")[0], [])

    def test_last_run_without_an_escalation(self):
        w = self.w
        rows = [{"agent": "orchestrator", "role": "loop start", "ts": "2026-12-30T09:00:00"},
                {"agent": "orchestrator", "role": "loop start", "ts": "2026-12-31T14:10:00"},
                {"agent": "CODEX", "role": "executor", "ts": "2026-12-31T14:30:07"}]
        with patch.object(w, "_hist_journal", return_value=rows):
            self.assertEqual(w._tc_last_run_start(), w._hist_epoch(rows[1]["ts"]))
        self.assertEqual(w.journal_result({"result": "GREEN", "step": "preflight"}), "HOST-ONLY")
        self.assertEqual(w.journal_result({"result": "GREEN", "step": "BLOCKED: input"}), "BLOCKED")
        self.assertEqual(w.journal_result({"result": "GREEN"}), "INFO")

    def test_usage_and_cost_roll_over_together(self):
        w = self.w
        usage = Path(w.LOGS) / "intellect-usage.json"
        usage.write_text(json.dumps({"day": "yesterday", "requests": 900}))
        self.assertEqual(w.read_openrouter_pool()["daily_requests"], 0)
        usage.write_text(json.dumps({"day": w.history_today(), "requests": 3}))
        self.assertEqual(w.read_openrouter_pool()["daily_requests"], 3)
        w.TC_COST_CACHE.update(at=time.time(), day="yesterday", data={"stale": True})
        with patch.object(w, "_tc_grok_sessions", return_value=[]), \
                patch.object(w, "_tc_codex_sessions", return_value=[]), \
                patch.object(w, "_tc_local_sessions", return_value=[]), \
                patch.object(w, "_tc_last_run_start", return_value=None):
            cost = w.tc_cost()
            self.assertIn(w.history_today(), cost["periods"]["today"]["label"])
            self.assertTrue(w.tc_cost()["cached"])

    def test_history_day_and_estimated_cost(self):
        w = self.w
        self.assertEqual(w.history_today(), time.strftime("%Y-%m-%d"))
        w.HIST.update(at=w.now(), data={"today": "yesterday"})
        period = {"total": {"usd": 1.25}}
        with patch.object(w, "tc_cost", return_value={"ok": True, "periods": {"today": period}}), \
                patch.object(w, "git_history", return_value={"ok": True, "commits": []}), \
                patch.object(w, "_repo_read", return_value=""), patch.object(w, "_hist_usage_events", return_value=[]):
            history = w.get_history()
        self.assertEqual(history["today"], w.history_today())
        self.assertEqual(history["session_day"], history["today"])
        self.assertTrue(history["cost"]["estimate"])
        self.assertEqual(history["cost"]["periods"]["today"]["total"]["usd"], 1.25)


if __name__ == "__main__":
    unittest.main()
