# Plugin compatibility batch: callback-based IPTV and next runtime APIs

The existing API-v2 HTTP bridge supported synchronous return values but
ignored the optional callback. A replayed catalog using a pending flag and
error-first callback could fetch HTML without ever emitting rows. The
new bridge completes callback-form requests exactly once on the existing
plugin-job worker, including optional two-argument form, transport/HTTP
errors and callback exceptions. It preserves synchronous behavior and
does not start unmanaged asynchronous jobs.

## Tivix 1.4.0

Owner-provided unmodified archive, privately tested against mocked HTTP
and HTML data: category rows, first page, next-page replay, stream
handoff and error notice. An isolated copy with a unique test identity
and local synthetic base URL was installed using the actual PS5 ZIP
picker. Real category/list/next-page navigation then retrieved generated
channel pages. Both HTTP MP4 and two-segment clear HTTP fMP4 HLS reached
EOF (360 hardware frames each, 576,528 and 577,536 PCM frames respectively,
zero drops). The official live service, native GLW skin, HTTPS HLS and
TS HLS were not verified. The standard directory fallback remains.

## Zona Black 1.0.4

The privately supplied archive was structurally API-v2 compatible, but
an offline startup test reproduced missing native/fs. Additional
missing modules/properties include native/metadata, native/kvstore,
movian/prop property trees/subscriptions, settings metadata and custom
GLW view actions. No real service requests or source resolution occurred.
Do not implement unrestricted FS or self-update/install behavior just to
make imports succeed. Plan independent, bounded compatibility work:

1. Generic per-plugin property/settings namespace and tested passive UI
   fallback; unsupported native view definitions remain explicit.
2. Plugin-private bounded KV store and metadata structures with
   synthetic fixtures, no arbitrary path access or external credentials.
3. Review optional native filesystem use by capability (read-only
   plugin archive and isolated private storage only); defer updater,
   installer and arbitrary filesystem APIs. Keep untrusted plugin ZIPs
   and code out of the public branch.
4. Playback paths: HTTPS segmented streams and TS HLS remain separate
   demux/transport tasks; do not treat successful catalog loading as
   playback acceptance.

## Separate observed defect

During disposable-plugin cleanup the console title exited on native
Uninstall, while the package remained; normal restart and existing catalog
were confirmed. Existing host storage-removal fixtures pass, so a native
uninstall regression test is required. Do not claim a native uninstall
pass or repeatedly attempt the same path. Other plugins were not removed.

### Native KV compatibility
API-v2 plugins may now use `native/kvstore` typed string/integer/boolean
lookups and primitive writes, including defaults. The backing store is scoped
to the executing plugin ID and uses the existing atomic route-completion save.
Tuple keys are serialized as data, not interpreted as paths or fetched URLs.
The store is limited to 256 entries / 32 KiB of native string bytes. Rejected
oversize writes preserve the previous pending value. Node and Duktape 2.7
regressions cover replay, isolation, keys, types and size limits. This is a
bounded compatibility building block, not a claim that the full Zona Black
startup, its external metadata/FS modules, or provider playback are supported.

### Route-local Page model
Page, model and root aliases now share route-local type, metadata, loading,
entry count and source data. Metadata notices/errors can reach the existing
native page notice; a route-local liveness check works through synchronous
pagination and is invalidated on normal or exceptional completion. Node and
Duktape 2.7 tests cover these aliases without provider access. This is not a
GLW property tree: global native properties, createRoot, live property/event
subscriptions and custom GLW actions remain unavailable. Optional custom-view
fallback is preserved.

### Global integer settings
The documented API-v2 `globalSettings.createInt` numeric callback and
persisted option path now work for bounded signed-32-bit integer ranges.
Controller activation cycles through the declared range, including a partial
final step, clamp/default and wrap. Fixed ranges are read-only; invalid
bounds are rejected without allocating a proportional array. The Node suite
and optional actual Duktape/miniz synthetic ZIP regression verify typed
callbacks, writes, reopen/replay and plugin isolation. This is a global
setting compatibility slice, not a native GLW slider or returned property
handle, nor evidence that a specific provider plugin now works.

- [Cookie Bridge](COOKIE_BRIDGE.md): local scoped session import with masked staging and explicit confirmation.
