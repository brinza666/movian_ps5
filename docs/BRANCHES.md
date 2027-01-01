# Branch and release guide

The public experimental source branch is `public/verified-v76-20270101`. It is a sanitized snapshot of the development source, with local identifiers generalized and raw private evidence omitted. It is not a stable binary distribution.

| Branch | Role |
| --- | --- |
| `public/verified-v76-20270101` | Current public preview, host build and branch CI |
| `main` | Earlier published v64 source and notes; retained for historical compatibility |
| `test/native-playback` | Earlier native feature development and public history, parent of the public preview |
| `master` | Legacy experiments; not the maintained application |
| `backup/laptop-20261231-wip` | Recovery snapshot; do not merge indiscriminately |
| `backup/laptop-20261231-sidekick` | Recovery snapshot; do not merge indiscriminately |

Do not force-push, delete historical branches or reuse release tags. Promote tested changes via a reviewable commit or pull request. Confirm any default-branch or Pages-source change separately. Existing public history has not been rewritten; private development logs and account material must not be added.

Use [milestones](MILESTONES.md) and [status](STATUS.md) for the current queue. Version tags and screenshots for old builds are historical evidence, not acceptance for the latest source.
