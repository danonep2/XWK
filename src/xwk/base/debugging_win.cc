/**
 ******************************************************************************
 * Xenia : Xbox 360 Emulator Research Project                                 *
 ******************************************************************************
 * Copyright 2014 Ben Vanik. All rights reserved.                             *
 * Released under the BSD license - see LICENSE in the root for more details. *
 ******************************************************************************
 */

#include "xwk/base/debugging.h"

#include "xwk/base/platform_win.h"
#include "xwk/base/string_buffer.h"

namespace xe {
namespace debugging {

bool IsDebuggerAttached() { return ::IsDebuggerPresent() != 0; }

void Break() { __debugbreak(); }

namespace internal {
void DebugPrint(const char* s) { OutputDebugStringA(s); }
}  // namespace internal

}  // namespace debugging
}  // namespace xe
