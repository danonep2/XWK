/**
 ******************************************************************************
 * Xenia : Xbox 360 Emulator Research Project                                 *
 ******************************************************************************
 * Copyright 2013 Ben Vanik. All rights reserved.                             *
 * Released under the BSD license - see LICENSE in the root for more details. *
 ******************************************************************************
 */

#ifndef XWK_CPU_PPC_PPC_EMIT_PRIVATE_H_
#define XWK_CPU_PPC_PPC_EMIT_PRIVATE_H_

#include "xwk/base/logging.h"
#include "xwk/cpu/ppc/ppc_decode_data.h"
#include "xwk/cpu/ppc/ppc_emit.h"
#include "xwk/cpu/ppc/ppc_opcode_info.h"

namespace xe {
namespace cpu {
namespace ppc {

#define XEREGISTERINSTR(name) \
  RegisterOpcodeEmitter(PPCOpcode::name, InstrEmit_##name);

#define XEINSTRNOTIMPLEMENTED()                      \
  XELOGE("Unimplemented instruction: {}", __func__); \
  assert_always("Instruction not implemented");

}  // namespace ppc
}  // namespace cpu
}  // namespace xe

#endif  // XWK_CPU_PPC_PPC_EMIT_PRIVATE_H_
