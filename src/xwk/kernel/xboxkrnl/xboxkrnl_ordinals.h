/**
 ******************************************************************************
 * Xenia : Xbox 360 Emulator Research Project                                 *
 ******************************************************************************
 * Copyright 2013 Ben Vanik. All rights reserved.                             *
 * Released under the BSD license - see LICENSE in the root for more details. *
 ******************************************************************************
 */

#ifndef XWK_KERNEL_XBOXKRNL_XBOXKRNL_ORDINALS_H_
#define XWK_KERNEL_XBOXKRNL_XBOXKRNL_ORDINALS_H_

#include "xwk/cpu/export_resolver.h"

// Build an ordinal enum to make it easy to lookup ordinals.
#include "xwk/kernel/util/ordinal_table_pre.inc"
namespace ordinals {
enum {
#include "xwk/kernel/xboxkrnl/xboxkrnl_table.inc"
};
}  // namespace ordinals
#include "xwk/kernel/util/ordinal_table_post.inc"

#endif  // XWK_KERNEL_XBOXKRNL_XBOXKRNL_ORDINALS_H_
