#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Offline workstation tests. Never call Start, Stop, live agents or a console."""
from contextlib import redirect_stdout
import io
import os
from pathlib import Path
import runpy
import sys
import tempfile
import unittest
from unittest.mock import patch

tools = Path(os.environ.get("MOVIAN_TOOLS_DIR", Path.home() / "ps5-tools"))
sys.path.insert(0, str(tools))
from ps5upload_mcp import CONSOLE, DEST, MCPError, PS5Upload, TITLE

loop = runpy.run_path(str(tools / "hybrid-orchestrator.py"))
dash = runpy.run_path(str(tools / "watch-dashboard.py"))
tui = runpy.run_path(str(tools / "starship_cockpit.py"))


class LinuxLoop(unittest.TestCase):
    def setUp(self):
        self.orch = loop["Orchestrator"](loop["build_parser"]().parse_args(["--dry-run"]))

    def test_native_selection(self):
        selection = dict(dash["SEL_DEFAULTS"], max_cycles=3, local_effort="low", grok_effort="medium")
        args = dash["sel_build_args"](selection)
        self.assertEqual(args, tui["build_args_local"](selection, selection["local_model"]))
        parsed = loop["build_parser"]().parse_args(args)
        self.assertEqual(parsed.max_cycles, 3)
        self.assertEqual(parsed.local_model, selection["local_model"])
        self.assertEqual(parsed.local_effort, "low")
        self.assertTrue(parsed.allow_deploy)
        self.assertEqual(dash["linux_loop_args"](["--milestone", "/home/test"]), ["--milestone", "/home/test"])

    def test_process_ownership(self):
        status = dash["_loop_status_local"]
        rows = [dict(pid=100001, ppid=1, name="python3", cmd="python3 " + dash["LOOP_ORCH"]),
                dict(pid=100002, ppid=100001, name="opencode", cmd="opencode run --standalone"),
                dict(pid=100003, ppid=1, name="codex", cmd="codex -C movian_ps5"),
                dict(pid=100004, ppid=1, name="python3", cmd="python3 " + dash["LOOP_ORCH"] + " --dry-run"),
                dict(pid=100005, ppid=1, name="python3", cmd="python3 " + dash["LOOP_ORCH"] + " --plan-only"),
                dict(pid=100006, ppid=1, name="python3", cmd="python3 -c print('hybrid-orchestrator.py')")]
        with patch.dict(status.__globals__, _proc_list=lambda _: rows, AGENT_STATUS=os.devnull):
            found = status()
        self.assertEqual(found["orch_pids"], [100001])
        self.assertEqual([p["pid"] for p in found["children"]], [100002])

    def test_dry_run_logs(self):
        with tempfile.TemporaryDirectory() as temp:
            path = Path(temp)
            with patch.dict(self.orch.log.__globals__, LIVE_LOG=path/"feed", STATUS_PATH=path/"state",
                            GROK_GUARD_PATH=path/"usage", HOME=path), redirect_stdout(io.StringIO()):
                self.orch.log("SYS", "probe")
                self.orch.save_status()
                self.orch.get_grok_usage()
            self.assertEqual(list(path.iterdir()), [])

    def test_model_limit(self):
        def props(url, timeout):
            if url.endswith("/v1/models"):
                return 200, {"data": [{"id": self.orch.local_model.split("/")[-1]}]}
            return 200, {"default_generation_settings": {"n_ctx": 8192}}
        with patch.dict(self.orch._check_local_model.__globals__, http_get_json=props), redirect_stdout(io.StringIO()):
            self.assertFalse(self.orch._check_local_model())

    def test_guard(self):
        scan = loop["test_safety_diff"]
        sample = "diff --git a/net.cpp b/net.cpp\n--- a/net.cpp\n+++ b/net.cpp\n@@ -0,0 +1 @@\n+"
        self.assertTrue(scan(sample + "connect_port(9021);"))
        self.assertFalse(scan(sample + "if (port == 9021) return;"))
        self.assertFalse(scan(sample + "// connect_port(9021);"))


class UploadStatus(unittest.TestCase):
    def test_sequence_and_busy_console(self):
        seen = []
        def tool(name, **args):
            if not name.startswith("engine_"):
                self.assertEqual(args.get("console"), CONSOLE)
            seen.append(name)
            return {
                "engine_status": {"engine": {"version": "test"}},
                "engine_events_recent": {},
                "consoles_status": {"version": "test"},
                "consoles_readiness": {"ready": True},
                "games_installed": {"source": "console", "incomplete": False,
                                    "titles": [{"title_id": TITLE, "source": DEST}]},
                "processes_list": {"truncated": False, "processes": [{"kind": "app", "title_id": "unrelated"}]},
                "console_ui_state": {"home_screen": True, "focus_known": True},
            }[name]
        client = PS5Upload()
        client.connected = True
        client._tool = tool
        client.overview()
        self.assertTrue(client.helper()[0])
        self.assertRaises(MCPError, client.title_status)
        self.assertEqual(seen[:3], ["engine_status", "engine_events_recent", "consoles_status"])

    @patch("ps5upload_mcp.time.sleep")
    def test_transient_read(self, sleep):
        client = PS5Upload()
        transient = {"isError": True, "structuredContent": {"error": "ava1_unreachable"}}
        good = {"structuredContent": {"size": 87, "crc32": 0}}
        with patch.object(client, "_rpc", side_effect=[transient, good]):
            self.assertEqual(client.title_crc("eboot.bin"), (87, 0))
        sleep.assert_called_once_with(0.6)
        with patch.object(client, "_rpc", return_value=transient) as rpc:
            self.assertRaises(MCPError, client.title_crc, "eboot.bin")
            self.assertEqual(rpc.call_count, 3)
        with patch.object(client, "_rpc", return_value=transient) as rpc:
            self.assertRaises(MCPError, client.ui)
            self.assertEqual(rpc.call_count, 1)

    def test_pairing_state(self):
        client = PS5Upload()
        with patch.object(client, "_rpc", return_value={"isError": True, "content": [
                {"type": "text", "text": "not_paired"}]}):
            ready, reason = client.helper()
            self.assertFalse(ready)
            self.assertIn("not_paired", reason)


if __name__ == "__main__":
    unittest.main()
