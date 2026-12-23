/**
 ******************************************************************************
 * Xenia : Xbox 360 Emulator Research Project                                 *
 ******************************************************************************
 * Copyright 2013 Ben Vanik. All rights reserved.                             *
 * Released under the BSD license - see LICENSE in the root for more details. *
 ******************************************************************************
 */

#ifndef XWK_CPU_COMPILER_PASSES_CONSTANT_PROPAGATION_PASS_H_
#define XWK_CPU_COMPILER_PASSES_CONSTANT_PROPAGATION_PASS_H_

#include "xwk/cpu/compiler/passes/conditional_group_subpass.h"

namespace xe {
namespace cpu {
namespace compiler {
namespace passes {

class ConstantPropagationPass : public ConditionalGroupSubpass {
 public:
  ConstantPropagationPass();
  ~ConstantPropagationPass() override;

  bool Run(hir::HIRBuilder* builder, bool& result) override;

 private:
};

}  // namespace passes
}  // namespace compiler
}  // namespace cpu
}  // namespace xe

#endif  // XWK_CPU_COMPILER_PASSES_CONSTANT_PROPAGATION_PASS_H_
