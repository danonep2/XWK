/**
 ******************************************************************************
 * Xenia : Xbox 360 Emulator Research Project                                 *
 ******************************************************************************
 * Copyright 2013 Ben Vanik. All rights reserved.                             *
 * Released under the BSD license - see LICENSE in the root for more details. *
 ******************************************************************************
 */

#ifndef XWK_KERNEL_KERNEL_XBOXKRNL_CERT_MONITOR_H_
#define XWK_KERNEL_KERNEL_XBOXKRNL_CERT_MONITOR_H_

#include "xwk/cpu/export_resolver.h"
#include "xwk/kernel/kernel_state.h"

namespace xe {
namespace kernel {
namespace xboxkrnl {

struct X_KECERTMONITORDATA {
  xe::be<uint32_t> callback_fn;
};

void KeCertMonitorCallback(cpu::ppc::PPCContext* ppc_context,
                           kernel::KernelState* kernel_state);

}  // namespace xboxkrnl
}  // namespace kernel
}  // namespace xe

#endif  // XWK_KERNEL_KERNEL_XBOXKRNL_CERT_MONITOR_H_
