/**
 ******************************************************************************
 * Xenia : Xbox 360 Emulator Research Project                                 *
 ******************************************************************************
 * Copyright 2020 Ben Vanik. All rights reserved.                             *
 * Released under the BSD license - see LICENSE in the root for more details. *
 ******************************************************************************
 */

#include <ostream>
#include <string>

#include "third_party/fmt/include/fmt/format.h"
#include "xwk/base/math.h"
#include "xwk/base/platform.h"
#include "xwk/base/string_util.h"
#include "xwk/base/vec128.h"

namespace xe {

std::string to_string(const vec128_t& value) {
  return fmt::format("({}, {}, {}, {})", value.x, value.y, value.z, value.w);
}

std::ostream& operator<<(std::ostream& os, const vec128_t& value) {
  os << string_util::to_hex_string(value);
  return os;
}

}  // namespace xe
