# Porting plan for PPSA99456

[Milestones and working batches](MILESTONES.md) are the current breadth-first queue. [STATUS](STATUS.md) records verified results and limitations. Check the newest entry before picking a task. The [desktop specification](../SPEC.md) remains the parity target. Follow [AGENTS.md](../AGENTS.md), the owner priorities in `~/ps5-tools/PRIORITIES.md` and the [loop rules](LOOP.md).

## Deferred: recover the authenticated seek

A previously verified December deploy was v76 518bb49; the January 1 private clean v76 startup was verified independently. The public snapshot has its own build ID. On a previous build, seeks to 72.304 s and 75.307 s expired at 30 s. The last observed failure did not identify a unique cause. Confirm the installed build and current process before testing. A later host build alone does not change the console.

1. With deploy authority and both leases, follow [DEPLOY](DEPLOY.md) and [VISIBILITY](VISIBILITY.md). Verify the startup ID and current PID. In the installed plugin catalog use **R3** to open KinoZal.TV. Cross opens its details, where the action is Uninstall. Wait for the page route and artwork independently.
2. Follow a real category, release and item. Check the stored-cookie HTTP(S) descriptor fetch, ordered file selection and the selected file's verified pieces. Record the route type, sizes, counters and elapsed times. Keep account data, URLs, descriptor contents and tracker identifiers private.
3. Establish advancing hardware frames, PCM and media position. Record drops. Seek forward 60 seconds with R2. Capture the target, cache wait, reservation, request result, first post-seek picture and two advancing hardware, PCM and position samples near the target. Preserve a fresh image and filtered trace. Record elapsed time to each event and the reason for any stall.
4. If the wanted piece remains assigned, reproduce that exact assignment in the host peer fixture. Compare a useful alternate, an unavailable alternate and one that disconnects immediately. Keep useful in-flight work until a replacement is viable. Run `tests/torrent_multi_peer.py` via the [full host suite](BUILDING.md). Verify the same R2 on the console after a clean rebuild. A cache slot redirect alone cannot establish successful playback.

## Independent ready tasks: compare other delivery paths

| Path | Evidence still needed |
| --- | --- |
| RuTor and magnet | Browse a real release, resolve metadata from peers, select a file and repeat playback and seek. Distinguish tracker and DHT results. |
| URI dispatch | Exercise `torrent:`, `torrent:browse:`, `torrent:video:` and `magnet:` separately. Compare the selected file and starting offset with desktop behavior. |
| Sustained playback | Measure verified piece throughput, cache occupancy, stalls, hardware, PCM and drops across a window rollover. Check forward and backward seeks and clean stop. |

## Independent ready tasks: prove persistence

Use the title keyring for credentials and title data for cookie name, domain, path, value and expiry. Exercise a full stop, new PID, restored login and authenticated descriptor fetch. Check expired sessions, re-login and explicit sign-out separately. Record only counts, outcomes and timings. Keep user data intact.

## Independent ready tasks: close remaining parity gaps

Compare installed M7 behavior and plugin JavaScript before expanding the API. Back up desktop state before experiments, close the test instance and record build, action and evidence location. Keep GPL notices and [credits](CREDITS.md). Record the YouROK/TorrServer release, pinned dependencies and paths for BitTorrent work.

The M1 [resolver](M1_DNS_PROBE.md) and [access acknowledgement](M1_SANDBOX.md) have independent evidence. Verify HTTP, torrents and STPP separately. Use the [settled binding map](PS5-PORT-BINDING.md). Remaining work includes subtitle rendering, network discovery, resource and player control over STPP, and the per-format matrix in the specification. The older phase plan remains in Git history.
