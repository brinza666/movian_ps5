// SPDX-License-Identifier: GPL-3.0-or-later
#include "eta_jailbreak.hpp"
#include "diagnostics.hpp"
#include "paths.hpp"

#include <cerrno>
#include <cstdio>
#include <cstring>
#include <fcntl.h>
#include <time.h>
#include <unistd.h>

// Not in the headers included here; the SDK stub library provides it, the
// same symbol keyboard.cpp and hwdec.c link against.
extern "C" int sceSysmoduleLoadModule(unsigned id);

namespace movian::eta_jailbreak {
namespace {
bool lift_active = false;
// Namespace-scope so Result::path stays valid after the call returns.
constexpr char drop_path[] = MOVIAN_DOWNLOAD0 "/etahen_jailbreak";

// Sysmodule ids this launch preloaded before the drop. The sandbox lift
// breaks later sceSysmoduleLoadModule calls, so hwdec (207) and the
// keyboard (0x0096) skip their own loads for the ids remembered here —
// even when the drop itself is never acknowledged.
unsigned kept_modules[2] = {0, 0};
int kept_count = 0;

void remember_module(unsigned id) noexcept {
    for (int i = 0; i < kept_count; ++i)
        if (kept_modules[i] == id) return;
    if (kept_count < 2) kept_modules[kept_count++] = id;
}

bool exact_request(const char *path) noexcept {
    constexpr char expected[] = "PPSA99456\n";
    const int file = open(path, O_RDONLY);
    if (file < 0) return false;
    char contents[sizeof(expected)]{};
    const auto count = read(file, contents, sizeof(contents));
    const int closed = close(file);
    return count == sizeof(expected) - 1 && closed == 0 &&
        std::memcmp(contents, expected, sizeof(expected) - 1) == 0;
}

bool data_open() noexcept {
    // A jailed module's remapped root reports /data as ENOENT; the resident
    // daemon's fd_rdir/fd_jdir bump makes it resolve. Same probe as
    // EVO-PLAYER-PS5 evo_jailbreak_is_open().
    const int file = open("/data", O_RDONLY | O_DIRECTORY);
    if (file < 0) return false;
    close(file);
    return true;
}

void settle(int &acknowledged, const char *drop) noexcept {
    // The daemon polls the sandbox download0 directory about every 250 ms and
    // unlinks the request as its completion signal. Bound the wait at 10 s.
    for (int attempt = 0; attempt < 40 && !acknowledged; ++attempt) {
        struct timespec pause{};
        pause.tv_nsec = 250000000;
        nanosleep(&pause, nullptr);
        if (access(drop, F_OK) != 0) acknowledged = true;
    }
    if (!acknowledged) {
        // Remove a stale request so a later daemon never acts on a dead PID.
        (void)unlink(drop);
    }
}
}

Result request_for_test() noexcept {
#if !defined(MOVIAN_HOST_PREVIEW)
    // The app0 request is uploaded separately; it is never packaged. The
    // private consumed marker prevents the remaining app0 file from enabling
    // another launch. The operator removes that marker for an explicit retry.
    constexpr char source[] = MOVIAN_APP0 "/etahen-jailbreak-test.request";
    constexpr char consumed[] = MOVIAN_DOWNLOAD0 "/etahen-jailbreak-test.consumed";
    constexpr char expected[] = "PPSA99456\n";
    const char *const drop = drop_path;
    if (!exact_request(source))
        return {false, false, false, false, 0, "disabled"};
    const int claim = open(consumed, O_WRONLY | O_CREAT | O_EXCL, 0600);
    if (claim < 0) {
        diagnostics::record("eta-jailbreak", "request consumption failed errno=%d", errno);
        return {false, false, false, false, 1, "consumed"};
    }
    const bool claimed = write(claim, expected, sizeof(expected) - 1) == sizeof(expected) - 1;
    const int closed_claim = close(claim);
    if (!claimed || closed_claim != 0) {
        diagnostics::record("eta-jailbreak", "request consumption incomplete errno=%d", errno);
        return {false, false, false, false, 1, "consumed"};
    }
    diagnostics::record("eta-jailbreak", "test request consumed");
    const bool open_before = data_open();
    diagnostics::record("eta-jailbreak", "data probe before drop open=%d", open_before);

    // Preload what the sandbox lift would otherwise block: the IME dialog
    // (0x0096) and libSceVideodec2 (207). Once the drop opens the sandbox,
    // sceSysmoduleLoadModule fails, so hwdec and the keyboard skip their own
    // loads for the ids that succeeded here — even if the drop is never
    // acknowledged. Either failure aborts before the drop is written.
    constexpr unsigned ime_dialog_module = 0x0096;
    constexpr unsigned videodec_module = 207;
    const int rc_ime = sceSysmoduleLoadModule(ime_dialog_module);
    const int rc_videodec = sceSysmoduleLoadModule(videodec_module);
    diagnostics::record("eta-jailbreak", "module preload ime rc=%d videodec rc=%d",
                        rc_ime, rc_videodec);
    if (rc_ime == 0) remember_module(ime_dialog_module);
    if (rc_videodec == 0) remember_module(videodec_module);
    if (rc_ime != 0 || rc_videodec != 0)
        return {true, false, false, data_open(), 6, "preload"};
    const int uid_rc = seteuid(geteuid());
    if (uid_rc != 0)
        diagnostics::record("eta-jailbreak", "seteuid failed errno=%d", errno);

    char payload[64];
    const int size = std::snprintf(payload, sizeof payload, "{\"PID\":\"%d\"}",
                                   static_cast<int>(getpid()));
    if (size <= 0 || static_cast<unsigned>(size) >= sizeof payload)
        return {true, false, false, open_before, 2, drop_path};
    // A stale request could be acted on before the overwrite; clear it first,
    // then claim the exact bytes with O_EXCL.
    (void)unlink(drop);
    const int file = open(drop, O_WRONLY | O_CREAT | O_EXCL, 0600);
    if (file < 0) {
        diagnostics::record("eta-jailbreak", "drop open failed errno=%d", errno);
        return {true, false, false, open_before, 2, drop_path};
    }
    const bool written = write(file, payload, static_cast<std::size_t>(size)) ==
        static_cast<ssize_t>(size);
    const int closed = close(file);
    if (!written || closed != 0) {
        diagnostics::record("eta-jailbreak", "drop write failed errno=%d", errno);
        (void)unlink(drop);
        return {true, false, false, open_before, 2, drop_path};
    }
    diagnostics::record("eta-jailbreak", "drop written pid=%d", static_cast<int>(getpid()));

    int acknowledged = 0;
    settle(acknowledged, drop);
    const bool open_after = data_open();
    diagnostics::record("eta-jailbreak", "drop acknowledged=%d data open after=%d",
                        acknowledged, open_after);
    lift_active = acknowledged != 0 && open_after;
    if (!acknowledged) return {true, true, false, open_after, 3, drop_path};
    if (!open_after) return {true, true, true, false, 4, drop_path};
    return {true, true, true, true, 5, drop_path};
#else
    return {false, false, false, false, 0, "disabled"};
#endif
}

bool active() noexcept { return lift_active; }

bool module_kept(unsigned id) noexcept {
    for (int i = 0; i < kept_count; ++i)
        if (kept_modules[i] == id) return true;
    return false;
}
}

// C entry point for hwdec.c, which cannot include the C++ header: 1 when
// this launch preloaded the sysmodule before the jailbreak drop.
extern "C" int movian_eta_module_kept(unsigned id)
{
    return movian::eta_jailbreak::module_kept(id) ? 1 : 0;
}