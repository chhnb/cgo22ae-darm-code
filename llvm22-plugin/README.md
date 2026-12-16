# CFMelder LLVM 22 (ROCm 7.2.4) Out-of-Tree Pass Plugin

Standalone New Pass Manager (`PassPlugin`) port of `CFMelder` targeting
`ROCm/llvm-project@rocm-7.2.4` (`AMD clang 22.0.0git`, commit `f58b06dce1f9c15707c5f808fd002e18c2accf7e`).

## Key LLVM 12 -> LLVM 22 Migrations
- Legacy `FunctionPass` / `INITIALIZE_PASS` -> New PM `PassInfoMixin<CFMelderPass>` + `llvmGetPassPluginInfo()`
- `GPUDivergenceAnalysis` -> `UniformityInfo` + `CycleInfo` (`computeUniformityInfo`)
- Opaque pointer hardening:
  - `InstructionMatch::matchGetElementPtrInsts`: explicit `getSourceElementType()` equality check
  - `InstructionMatch::matchAllocaInsts`: explicit `getAllocatedType()` equality check
  - `RegionReplicator`: explicit value type passed to `IRBuilder::CreateLoad`
- Updated LLVM 22 APIs (`starts_with`/`ends_with`, `arg_size`, `getAlign`, `isDebugOrPseudoInst`, `AliasResult::NoAlias`, `std::optional`, `TargetParser/Triple.h`, `moveBefore(BasicBlock::iterator)`, `getFirstNonPHIIt`)

## Usage
```bash
opt -load-pass-plugin=/path/to/libCFMelder.so \
    -passes='cfmelder,verify' \
    -darm-pre-canonicalize=false \
    -S input.ll -o output.ll
```
