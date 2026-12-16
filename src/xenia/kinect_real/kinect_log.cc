/**
 ******************************************************************************
 * XWK : Xbox 360 emulator for Kinect games (based on Xenia Canary)           *
 ******************************************************************************
 * Released under the BSD license - see LICENSE in the root for more details. *
 ******************************************************************************
 */

#include "xenia/kinect_real/kinect_log.h"

#include <cstdarg>
#include <cstdio>

#include "xenia/base/logging.h"

namespace xe::kinect_real {

void LogF(const char* format, ...) {
  char text[1024];
  va_list args;
  va_start(args, format);
  std::vsnprintf(text, sizeof(text), format, args);
  va_end(args);
  XELOGI("Kinect sensor: {}", text);
}

}  // namespace xe::kinect_real
