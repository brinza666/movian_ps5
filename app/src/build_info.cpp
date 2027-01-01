// SPDX-License-Identifier: GPL-3.0-or-later
#include "build_info.hpp"

// Keep the build timestamp out of the large UI translation unit.
#if __has_include("build_id.h")
#include "build_id.h"
#else
#define MOVIAN_BUILD_ID "unknown-build"
#define MOVIAN_VERSION "unknown-version"
#endif

namespace movian::ui {
const char kVersion[] = MOVIAN_VERSION;
const char kBuildId[] = MOVIAN_VERSION " " MOVIAN_BUILD_ID;
}
