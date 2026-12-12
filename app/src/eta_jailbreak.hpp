// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

namespace movian::eta_jailbreak {
struct Result {
    // True when the app0 request was present, exact and privately consumed.
    bool enabled;
    // True when the {"PID":...} request was written to /download0/etahen_jailbreak.
    bool dropped;
    // True when a resident daemon unlinked the request as its completion signal.
    bool acknowledged;
    // True when /data opened as a directory after the drop.
    bool data_open;
    // 0 = disabled, 1 = consumption failed, 2 = drop write failed,
    // 3 = written but no daemon acknowledged, 4 = acknowledged but /data
    // still closed, 5 = lift verified, 6 = required module preload failed,
    // drop not written.
    unsigned status;
    const char *path;
};

// Explicit test-build opt-in only. Call once from screen::run after the
// first flip, still single-threaded. Requires /app0/etahen-jailbreak-test.request =
// "PPSA99456\n" and absence of /download0/etahen-jailbreak-test.consumed.
// Consumes the request privately; the operator removes the marker to retry.
// Writes {"PID":"<pid>"} to /download0/etahen_jailbreak for the resident
// jailbreak daemon (PS5-Lapy-JB-Daemon / etaHEN file-drop pattern, see
// EVO-PLAYER-PS5 projects/evoplayer/src/evo_jailbreak.c), polls briefly for
// its unlink completion signal and verifies /data. Never packages a request.
Result request_for_test() noexcept;
// True when this sysmodule id was preloaded during the drop path this
// launch, so the regular loader must skip its own sceSysmoduleLoadModule.
bool module_kept(unsigned id) noexcept;
// True only after the drop was acknowledged and /data verified open.
bool active() noexcept;
}