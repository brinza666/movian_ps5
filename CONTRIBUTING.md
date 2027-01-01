# Contributing to Movian for PS5

Thank you for helping make the native port more useful. This is an experimental homebrew project; we value focused, reproducible improvements and honest evidence more than large unverified feature claims.

## Start with a task

Consult the [roadmap](docs/MILESTONES.md), [status](docs/STATUS.md) and [porting plan](docs/PORTING_PLAN.md). Pick one concrete feature or regression, define what will prove it works, and preserve blockers rather than repeatedly retrying the same unsuccessful approach.

## Development

1. Work from the public experimental branch, using your own review branch.
2. Follow [BUILDING.md](docs/BUILDING.md) to provision the public SDK and starter kit. Run the relevant fixture; run the full host self-check and native build before proposing a release.
3. Add a regression test for behavior changes. Separate host and console results; don't claim runtime feature acceptance from build success.
4. Submit a focused change with a concise title and evidence. Keep historical branch and release history intact. The owner's privately configured agent runner has additional [lease and review rules](AGENTS.md); these are not prerequisites for ordinary public contributions.
5. For console testing, use only your authorized isolated test title and follow [DEPLOY.md](docs/DEPLOY.md). Back up and verify all affected bytes, preserve other games and saves, and capture independent runtime evidence.

## Standards

- Native C++20 with 4-space indentation, platform calls behind the appropriate module boundary.
- Keep generated binaries, SDK trees, private environment files, authentication data, raw account logs and runtime request files out of Git.
- Use licensed source and preserve [credits](docs/CREDITS.md), notices and original license headers. Do not copy proprietary implementations.
- Write short commits: `feat:`, `fix:`, `test:`, `docs:`, `build:`.
- Small, independent fixtures should run without accessing real accounts, external media or live consoles.

For public bug reports include the exact build ID, platform/firmware, observed and expected behavior, reproduction steps using authorized fixtures, and a **sanitized** relevant log excerpt. Never include credentials, cookies, personal paths or private console/network details.
