# Personal preinstalled plugins
Public builds and releases must remain free of private plugin payloads, account
details, session cookies, and endpoint configuration. A separate local build
profile can incorporate owner-supplied API-v2 ZIPs without modifying the source
tree or overwriting the user's installed plugins/settings.

After a regular clean title build, place a local JSON manifest outside the
repository, with an array of objects containing `id`, `path` (absolute local
archive path), and `sha256` (pinned original bytes). Then run:

```sh
python3 scripts/private-plugin-build.py build/app/PPSA99456 \
  /absolute/private/output/PPSA99456 /absolute/private/seeds.json
```

The output must be fresh. It has its own verified ZIP and passive seed index.
The base build is unchanged. The application reads only listed, valid API-v2
manifests and compiles (does not execute) bounded entry scripts at startup.
Already-installed IDs take precedence over the same seed ID. Included
archives are read-only; the ordinary install workflow and per-plugin stores
remain separate. No plugin runs automatically and no external icon is
requested for a seed in the catalog. Syntactic acceptance is not playback or
provider compatibility. Browser extensions are not Movian plugins and must
not be installed as title packages.

Keep the private output out of Git, CI artifacts, Pages and public releases.
Never stage real cookies, login data, or other credentials in a title.

For a native-engine host regression against already extracted SDK vendor
sources, run `MOVIAN_HOST_PLUGIN_HEADERS=/path/to/vendor bash scripts/check-private-seeds.sh`.
It uses only synthetic ZIPs and an isolated temporary directory, checks syntax
without evaluating plugin code, rejects duplicate and invalid entries, verifies
installed-ID precedence and checks that no seed writes to the user profile.

The catalog's detail view explicitly labels included plugins read-only and
omits the unavailable action hint. If an installed ID shadows a different
validated included version, the two versions are shown separately. No update
or replacement of the user's installed archive/settings is performed. The
native-engine catalog fixture includes version visibility and isolation.
