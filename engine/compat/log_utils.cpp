// SPDX-License-Identifier: GPL-3.0-or-later
//
// Replaces LatinIME's utils/log_utils.cpp, which logs through Java's
// android.util.Log. Here the messages go to stderr when DRIFTWOOD_DEBUG is
// set in the environment, and nowhere otherwise.

#include "utils/log_utils.h"

#include <cstdarg>
#include <cstdio>
#include <cstdlib>

namespace latinime {

void LogUtils::logToJava(JNIEnv *const, const char *const format, ...)
{
    if (!std::getenv("DRIFTWOOD_DEBUG")) {
        return;
    }
    va_list args;
    va_start(args, format);
    std::fputs("LatinIME: ", stderr);
    std::vfprintf(stderr, format, args);
    std::fputc('\n', stderr);
    va_end(args);
}

} // namespace latinime
