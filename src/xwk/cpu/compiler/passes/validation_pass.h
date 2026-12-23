/**
 ******************************************************************************
 * Xenia : Xbox 360 Emulator Research Project                                 *
 ******************************************************************************
 * Copyright 2014 Ben Vanik. All rights reserved.                             *
 * Released under the BSD license - see LICENSE in the root for more details. *
 ******************************************************************************
 */

#ifndef XWK_CPU_COMPILER_PASSES_VALIDATION_PASS_H_
#define XWK_CPU_COMPILER_PASSES_VALIDATION_PASS_H_

#include "xwk/cpu/compiler/compiler_pass.h"

namespace xe {
namespace cpu {
namespace compiler {
namespace passes {

class ValidationPass : public CompilerPass {
 public:
  ValidationPass();
  ~ValidationPass() override;

  bool Run(hir::HIRBuilder* builder) override;

 private:
  bool ValidateInstruction(hir::Block* block, hir::Instr* instr);
  bool ValidateValue(hir::Block* block, hir::Instr* instr, hir::Value* value);
};

}  // namespace passes
}  // namespace compiler
}  // namespace cpu
}  // namespace xe

#endif  // XWK_CPU_COMPILER_PASSES_VALIDATION_PASS_H_
