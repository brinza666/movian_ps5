---
name: movian-ps5-dev-loop
description: Build, deploy and verify the native Movian PPSA99456 test title from Omarchy Linux on development-host.
---

# Movian PS5 development loop

Read [AGENTS.md](../../../AGENTS.md) for authority, leases and scope. Use [the port skill](../movian-ps5-port/SKILL.md) for behavior and [PS5Upload](../ps5upload-ops/SKILL.md) for live checks. Preserve PPSA99455, other titles, saves and system partitions. No bare 9021 connections, no port scans, no push. etaHEN only per [DEPLOY.md](../../../docs/DEPLOY.md). The orchestrator owns leases and commits. Never modify locks or start a live loop for a dry run.

## Establish the baseline

Use Bash in `~/work/movian_ps5` on development-host. Check `git --no-optional-locks status --short --branch`, both diff stats, recent commits and the previous eboot and ZIP hashes. Review the current [status](../../../docs/STATUS.md), [specification](../../../SPEC.md) and owner priorities in `~/ps5-tools/PRIORITIES.md`. Choose a measurable acceptance step. Keep existing edits intact.

```bash
bash scripts/doctor.sh
python3 -B tests/linux_tools.py
python3 -B tests/loop_policy.py
/usr/bin/python3 ~/ps5-tools/hybrid-orchestrator.py --dry-run
```

## Build with the repo lease

```bash
set -e
time ~/ps5-tools/movian-build.sh
cat ~/ps5-tools/logs/build-status.json
time ~/ps5-tools/movian-build.sh build-only
sha256sum build/app/PPSA99456/eboot.bin build/app/PPSA99456.zip
```

The first invocation runs the host suite and SDK build. The second skips the suite. Check the exit status, current mode, PASS, build ID and phase timings. For a failure read the last lines of `~/ps5-tools/logs/movian-build.log`. [Building](../../../docs/BUILDING.md) describes the Podman image, persistent ccache, job limits and optional fixtures. Never delete the shared kit to speed up an ordinary iteration.

## Deploy the tested build

Only in a deploy-enabled run with both leases, use [DEPLOY.md](../../../docs/DEPLOY.md). Rebuild clean HEAD for an owner deployment. The engine is local, so the source directory is `/home/developer/work/movian_ps5/build/app/PPSA99456`. No intermediate Windows copy. The console target is `/data/homebrew/PPSA99456`.

1. Use PS5Upload MCP at `http://127.0.0.1:19113/mcp`, explicit console `192.0.2.238`. Start with engine_status, engine_events_recent and consoles_status. Check the test title registration, processes and focus.
2. Run `bash scripts/deploy.sh --check` for a read-only comparison. Resolve an incomplete check before replacing files. Stop only PPSA99456 if necessary and confirm exit.
3. Use upload_file for a sole eboot change, upload_dir for assets or metadata. Wait for terminal job success. Run `bash scripts/deploy.sh --verify` to require matching bytes.
4. Launch once, then poll focus and process state. Match a new PID, startup log ID and a fresh frame to the build. Follow the PS5Upload skill for timeouts and busy streams.

## Finish

Follow the [loop evidence format](../../../docs/LOOP.md#what-qualifies-as-progress). Keep maintenance markers intact. Verify the selected action. For playback compare video, PCM, drops, seek target and continued picture movement. Record build, action, evidence path, hashes, host results, console results and next unverified criterion in docs/STATUS.md. Run `git diff --check` and inspect the index. Executors leave local commits to the orchestrator. Never record private URLs, account data or tokens.
