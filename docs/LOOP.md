# Movian loop on development-host

The working tree is `~/work/movian_ps5`. The Linux controller, client, model selection and shared memory live in `~/ps5-tools` outside Git. [AGENTS.md](../AGENTS.md) defines authority and the [porting plan](PORTING_PLAN.md) defines playback acceptance.

## Maintenance and start checks

Leave `HALT` and `REVIEW_IN_PROGRESS` under owner control. During a review the controller refuses live starts with exit 75 and Cockpit returns HTTP 409 before saving a selection or clearing HALT. A running service needs an operator restart to load new Python code. A separate NAS frontend may need its own update. The local firewall helper only configures access to the agent.

Use these checks from the repository. The two workstation suites need the Linux tools directory. The simulated start uses a temporary repository, test leases and a mocked process launcher. No unit test starts an autonomous loop.

```bash
bash scripts/doctor.sh
python3 -B tests/deploy_check.py
python3 -B tests/linux_tools.py
python3 -B tests/loop_policy.py
python3 -B ~/ps5-tools/test-snapshots.py
python3 -B ~/ps5-tools/test-openrouter-pool.py
/usr/bin/python3 ~/ps5-tools/hybrid-orchestrator.py --dry-run
```

For the exact saved choice, use Cockpit's local authenticated `GET /api/loop/options` then an empty `POST /api/loop/preview`. Pass the returned argument list to the controller with `--dry-run`. Keep authentication out of logs. Expect `--codex-service-tier fast` and `codex exec --service-tier fast -m gpt-6.2-sol --effort high`. An empty start uses the saved choice too. A preview never grants a lease. The legacy `--plan-only` switch performs the same inspection as a dry run.

## Who does the work

| Worker | Normal policy |
| --- | --- |
| Codex | Primary, gpt-6.2-sol, high, fast. A quota failure parks it for 30 minutes. At the next eligible boundary a short, read-only probe must complete successfully without tools. |
| OpenRouter | Host tasks only, strictly `:free` IDs. No pool activity while Codex is healthy. Skip trivial status tasks. Up to two models per turn, 12 steps per attempt, 12 requests per minute, 36 per rolling hour and 900 per day by default. A 429 parks the pool for an hour. Review is off by default and can run at most once per ten successful fallback cycles. Counts cover dispatch and observed OpenCode steps. Provider-side retries may differ. |
| Local Qwen | One 16,384-token slot, 4,096 maximum output. A short advisory turn runs alongside an online worker. With no available online worker the same slot gives a bounded host recommendation, then releases leases while awaiting retry. The model has no console or write tools. |
| Grok | grok-4.7 only on a real blocker, a twice-failed step or repeated lack of progress. At most six escalations per local day. Return to the primary order after escalation. |

The sidekick wrapper snapshots build inputs inside the separate detached worktree and uses its own SDK kit. Keep its tracked edits and notes intact. Shared memory uses `HANDOFF.md`, `journal.jsonl`, `last-action.json` and bounded action artifacts. The journal rolls at 8 MiB, retaining older segments for history. Only the controller should publish results. Never include private URLs, user data or login details.

## What qualifies as progress

A deploy cycle needs a clean commit. If only tracked, unstaged Markdown under `docs/` changed, the controller takes the repo lease, checks the diff, builds, verifies the same files and index, then commits those paths alone. It releases that lease before requesting both leases. A mixed, staged, deleted, untracked or unsafe change stays in place. Resolve it separately. Keep the owner’s index intact. Source changes and deployment belong in separate steps.

End a turn with an accurate `HANDOFF NOTE`, a short `STEP:` line and a final `DONE:`, `BLOCKED:` or `FAILED:` line. The controller records one outcome in history, journal and handoff. A passing build, preflight or input acknowledgement is **HOST-ONLY**. Failed execution or verification is **FAILED**. A reported blocker or incomplete acceptance claim is **BLOCKED**.

For **GREEN** include this line before the note, replacing the placeholders with observed values and paths relative to `~/ps5-tools/logs/`.

```text
ACCEPTANCE: <deploy|playback|seek> pid=<PID> frame=<capture.png> trace=<trace.log>
```

Use a new, nonblank capture and a fresh filtered trace for the turn. Include `PPSA99456 pid=<PID>` and the complete startup ID. The controller checks the image, title PID and eboot size and CRC while the PS5 lease is held. Inspect the visible footer and focus independently. For a deploy include the actual successful `--verify` result. For playback include at least two strictly increasing samples of `hw=N pcm=N pos_ms=N`. For a torrent seek include `torrent seek target_ms=N`, `input seek complete` and `torrent picture after seek` in order, followed by those samples beginning within five seconds of the target. Keep drops and elapsed time with the evidence. A deploy pass covers only deployment.

## Legacy material

Windows `.ps1` and `.cmd` files in this checkout and the workstation tools are historical. The archived overlays, former publisher, Windows build recipes, direct FTP and old engine clients are outside this loop. Use [BUILDING](BUILDING.md) and [DEPLOY](DEPLOY.md). `make check` builds with the host suite, `make build-only` skips the suite, and `make deploy` and `make verify` perform read-only MCP comparisons under the PS5 lease. No Make target transfers files.
