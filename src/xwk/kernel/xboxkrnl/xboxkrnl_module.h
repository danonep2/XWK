/**
 ******************************************************************************
 * Xenia : Xbox 360 Emulator Research Project                                 *
 ******************************************************************************
 * Copyright 2013 Ben Vanik. All rights reserved.                             *
 * Released under the BSD license - see LICENSE in the root for more details. *
 ******************************************************************************
 */

#ifndef XWK_KERNEL_XBOXKRNL_XBOXKRNL_MODULE_H_
#define XWK_KERNEL_XBOXKRNL_XBOXKRNL_MODULE_H_

#include "xwk/cpu/export_resolver.h"
#include "xwk/kernel/kernel_module.h"
#include "xwk/kernel/kernel_state.h"
#include "xwk/kernel/xboxkrnl/xboxkrnl_ordinals.h"

// All of the exported functions:
#include "xwk/kernel/xboxkrnl/xboxkrnl_rtl.h"

namespace xe {
namespace kernel {
namespace xboxkrnl {

class XboxkrnlModule : public KernelModule {
 public:
  static constexpr size_t kExLoadedImageNameSize = 255 + 1;
  static constexpr size_t kExLoadedCommandLineSize =
      1024;  // Based on max size provided for XamLoaderGetLaunchData

  XboxkrnlModule(Emulator* emulator, KernelState* kernel_state);
  virtual ~XboxkrnlModule();

  static void RegisterExportTable(xe::cpu::ExportResolver* export_resolver);

  bool SendPIXCommand(const char* cmd);

  void set_pix_function(uint32_t addr) { pix_function_ = addr; }

 protected:
  uint32_t pix_function_ = 0;
};

}  // namespace xboxkrnl
}  // namespace kernel
}  // namespace xe

#endif  // XWK_KERNEL_XBOXKRNL_XBOXKRNL_MODULE_H_
