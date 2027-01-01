# Building Movian PPSA99456

## Host

The development workstation is `development-host`, Omarchy (Arch Linux). Work directly in `~/work/movian_ps5`. The maintained wrapper `~/ps5-tools/movian-build.sh` uses the local rootless Podman image `movian-ps5-sdk:ubuntu24.04` with the public ps5-payload-sdk. No Windows drive mapping is required. The host wrapper, engine and model configuration are workstation files outside this checkout.

Check the current branch, working tree and index. Preserve the previous package and its hashes. Follow the [lease rules](../AGENTS.md). Only the orchestrator reclaims old locks.

```bash
cd ~/work/movian_ps5
bash scripts/doctor.sh
python3 -B tests/linux_tools.py
python3 -B tests/loop_policy.py
/usr/bin/python3 ~/ps5-tools/hybrid-orchestrator.py --dry-run
```

| Input | Linux path or setting |
| --- | --- |
| Starter source, mounted read-only | `~/work/ps5-homebrew-starter/kit` |
| Public SDK | `~/.ps5-starter/ps5-payload-sdk` |
| Generated kit and pinned zlib | `~/.ps5-starter/kit-work` and its `.deps` |
| Persistent ccache | `~/.ps5-starter/container-home/.cache/ccache` |
| Static FFmpeg | `.deps/ffmpeg-ps5` with avformat, avcodec, avutil, swresample and swscale |
| Portable Node for plugin checks | `~/.local/share/mise/installs/node/latest/bin/node` or `MOVIAN_NODE` |

For a fresh SDK workspace, provision FFmpeg with `bash scripts/build-ffmpeg-ps5.sh` inside the SDK environment. The build obtains pinned Duktape, miniz and Gumbo archives and builds libsmb2 when absent. Missing FFmpeg must fail the playback build. HTTP/HLS-enabled FFmpeg must be rebuilt with the pinned script when upgrading an existing dependency cache (the app build checks the capability marker). The PS5 build requires the guarded-fMP4 capability marker; general TS, master, encrypted and HTTPS HLS remain unsupported. The kit is generated from the starter source. Make permanent changes in this checkout.

## Verification and iteration

```bash
set -e
time ~/ps5-tools/movian-build.sh
cat ~/ps5-tools/logs/build-status.json
time ~/ps5-tools/movian-build.sh build-only
sha256sum build/app/PPSA99456/eboot.bin build/app/PPSA99456.zip
```

Both commands build and verify the signed folder and ZIP. The first runs the base host suite, including the Node plugin checks, native fixtures and torrent cases. The second skips those tests. An exit code of zero and a new PASS for the expected mode identify success. Each invocation replaces the latest log and JSON, so retain timings from the first before starting the second. Look for phase times, per-run ccache hits and Ninja work in `~/ps5-tools/logs/movian-build.log`. A busy kit exits 75. Check the existing build before retrying.

- The wrapper defaults to at most eight application jobs. Override with `BUILD_JOBS`. The runtime uses at most four jobs. Only cold zlib compilation is serial, including setup through the libc path.
- `CHECK_JOBS=1` runs host fixtures serially for diagnosis. Parallel runs use fresh build directories and per-case torrent profiles. `USE_CCACHE=0` disables the compiler cache. Ninja can still skip unchanged inputs.
- The SDK container limits automatically selected ports to 20000–30000 within its own network namespace. The host sysctl stays unchanged.
- Content-based synchronization preserves timestamps for identical inputs and removes obsolete staged files. Only build_info.cpp includes the generated build_id.h. A new minute or commit can require this small compilation and a relink. Signing, integrity checks, a build ID check and single-pass ZIP creation with CRC and 0777 mode checks still run. Every member uses the same local build minute as the footer. Repackaging identical files within that minute gives the same ZIP hash. The ZIP stores MP4 directly and uses level 3 DEFLATE for other files. At two or more check jobs the peer fixture runs while the remaining fixtures compile. Set CHECK_JOBS=1 for serial diagnostics.
- For optional plugin, Matroska or real SMB2/FTP service tests set the corresponding `MOVIAN_HOST_*` paths **inside** a provisioned SDK environment and run `bash scripts/self-check.sh`. A wrapper pass covers the base suite only.
- `MOVIAN_TITLE_ACCESS_TEST=1` is an explicit test option. Do not package console requests. Maintain the game category (0), kit-required badge (1), launchActivity and PPSA99456. The final numeric component of contentVersion supplies the visible vNN.

[Deploy via PS5Upload MCP](DEPLOY.md) only after a green build. A local commit changes the footer input. Rebuild clean HEAD for an owner deployment.
