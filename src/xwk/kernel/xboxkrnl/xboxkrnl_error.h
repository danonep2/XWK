/**
 ******************************************************************************
 * Xenia : Xbox 360 Emulator Research Project                                 *
 ******************************************************************************
 * Copyright 2015 Ben Vanik. All rights reserved.                             *
 * Released under the BSD license - see LICENSE in the root for more details. *
 ******************************************************************************
 */

#ifndef XWK_KERNEL_XBOXKRNL_XBOXKRNL_ERROR_H_
#define XWK_KERNEL_XBOXKRNL_XBOXKRNL_ERROR_H_

#include <cstdint>

namespace xe {
namespace kernel {
namespace xboxkrnl {

uint32_t xeRtlNtStatusToDosError(uint32_t source_status);

}  // namespace xboxkrnl
}  // namespace kernel
}  // namespace xe

#endif  // XWK_KERNEL_XBOXKRNL_XBOXKRNL_ERROR_H_
