# Contributing

## Scope

This is a native PS5 title. Patches should move a [playback acceptance check](docs/PORTING_PLAN.md)
forward with something that builds and, when hardware is available, runs.

Do not:

- Claim console acceptance without a fresh, matching run of PPSA99456.
- Check in `.elf`, `.bin`, `.prx`, or SDK trees.
- Revive `archive/go-overlay` as the shipping path without a libc-calling
  Go runtime that has been shown to survive `_start`.
- Point `PS5_SDK_SETUP.md`-style docs at Sony’s proprietary SDK. This
  project uses the public [ps5-payload-dev/sdk](https://github.com/ps5-payload-dev/sdk).

## Development loop

1. Read [AGENTS.md](AGENTS.md) and the [loop policy](docs/LOOP.md). Check the branch and both diffs. Preserve the owner’s edits and index.
2. On development-host run `bash scripts/doctor.sh`. Only the repo lease holder edits or runs `$HOME/ps5-tools/movian-build.sh`. See [BUILDING.md](docs/BUILDING.md).
3. Add a focused regression test. Label host measurements separately. The controller handles local commits after successful verification. Never push.
4. Only in a deploy-enabled step with both leases, rebuild the clean commit and follow [DEPLOY.md](docs/DEPLOY.md). Use PS5Upload MCP for PPSA99456 only. Confirm matching bytes, startup ID, focus, picture and logs.

## Code style

- C++20, exceptions and RTTI off (boilerplate default).
- 4-space indent.
- Platform calls stay behind `movian::screen` / `movian::pad` / future
  `movian::player` facades. UI code does not call `sce*` directly.
- Logs: `fprintf(stderr, …)` shows up in klog; also append to
  `/download0/movian-ps5.log` for anything a user might attach to a bug.

## Commits

Use a short description of the change with a prefix such as `feat:`, `fix:`, `docs:`, `test:` or `build:`. Keep failure diagnostics in the evidence log.

Every feature commit should update [docs/STATUS.md](docs/STATUS.md) if the
truth table changed.
