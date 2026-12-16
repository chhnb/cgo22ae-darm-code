//===- CFMelder.h - Greedy control-flow melding (LLVM 22 New PM) -*- C++ -*-===//
#ifndef LLVM_TRANSFORMS_CFMELDER_CFMELDER_H
#define LLVM_TRANSFORMS_CFMELDER_CFMELDER_H

#include "llvm/IR/PassManager.h"

namespace llvm {

class Function;

struct CFMelderPass : public PassInfoMixin<CFMelderPass> {
  PreservedAnalyses run(Function &F, FunctionAnalysisManager &AM);
  static bool isRequired() { return true; }
};

} // namespace llvm

#endif // LLVM_TRANSFORMS_CFMELDER_CFMELDER_H
