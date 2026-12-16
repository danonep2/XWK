/**
 ******************************************************************************
 * XWK : Xbox 360 emulator for Kinect games (based on Xenia Canary)           *
 ******************************************************************************
 * Released under the BSD license - see LICENSE in the root for more details. *
 ******************************************************************************
 */

#ifndef XENIA_KINECT_REAL_KINECT_LOG_H_
#define XENIA_KINECT_REAL_KINECT_LOG_H_

// printf-style logging for the Kinect tracker, forwarded to the emulator log.
// Kept free of Xenia headers so the tracker can include <windows.h> freely.

namespace xe::kinect_real {
void LogF(const char* format, ...);
}  // namespace xe::kinect_real

#define JD_LOG(...) ::xe::kinect_real::LogF(__VA_ARGS__)

#endif  // XENIA_KINECT_REAL_KINECT_LOG_H_
