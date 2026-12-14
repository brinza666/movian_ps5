// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <cstddef>
#include <cstring>

namespace movian::plugins {
// One bounded credential record per plugin, mirroring the Showtime keyring
// (~/.hts/showtime/settings/keyring stores plugin-<id> username/password in
// clear text). Stored 0600 beside the per-plugin cookie jar and used to
// restore a login automatically after restarts or expired sessions.
struct Keyring {
    char username[128];
    char password[192];

    // Credentials travel form-encoded; control characters could break the
    // request line or the stored record, so refuse them at the boundary.
    static bool text(const char *value, std::size_t capacity) {
        const auto length = std::strlen(value);
        if (!length || length >= capacity) return false;
        for (const unsigned char *ch = reinterpret_cast<const unsigned char *>(value); *ch; ++ch)
            if (*ch < 0x20) return false;
        return true;
    }

    bool valid() const {
        return text(username, sizeof username) && text(password, sizeof password);
    }
};
}