//===- BaselineOccupancy.cpp - Baseline gfx906 Occupancy Probe ------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "BaselineOccupancy.h"
#include "DARMCostModel.h"
#include "llvm/ADT/Optional.h"
#include "llvm/ADT/SmallString.h"
#include "llvm/ADT/SmallVector.h"
#include "llvm/ADT/Triple.h"
#include "llvm/IR/Instructions.h"
#include "llvm/IR/Module.h"
#include "llvm/Support/CommandLine.h"
#include "llvm/Support/ErrorHandling.h"
#include "llvm/Support/FileSystem.h"
#include "llvm/Support/Format.h"
#include "llvm/Support/MemoryBuffer.h"
#include "llvm/Support/Path.h"
#include "llvm/Support/Program.h"
#include "llvm/Support/raw_ostream.h"
#include "llvm/Transforms/Utils/Cloning.h"
#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <string>

using namespace llvm;

static cl::opt<bool> AuditOccupancy(
    "darm-audit-occ", cl::init(false), cl::Hidden,
    cl::desc("Emit baseline occupancy probe audit line to stderr"));

static cl::opt<std::string> OccPipelineScript(
    "darm-occ-pipeline", cl::init(""), cl::Hidden,
    cl::desc("Path to shared ROCm lowering script (default: auto-detected "
             "scripts/rocm_compile_asm.sh relative to opt)"));

static cl::opt<std::string> OccTargetCPU(
    "darm-occ-mcpu", cl::init(""), cl::Hidden,
    cl::desc("Target GPU architecture for baseline occupancy probe "
             "(default: from function target-cpu attribute or gfx906)"));

static cl::opt<std::string> OptWGSize(
    "darm-wg-size", cl::init(""), cl::Hidden,
    cl::desc("Kernel launch workgroup size (blockDim) when IR lacks exact "
             "amdgpu-flat-work-group-size (min==max): either a single integer "
             "'N' or a comma-separated mapping 'kernel1=N1,kernel2=N2'"));

bool BaselineOccupancy::isAuditEnabledByFlag() { return AuditOccupancy; }

namespace {

struct LlcAsmMetrics {
  unsigned NumVGPRs = 0;
  unsigned NumSGPRs = 0;
  unsigned StaticLDSBytes = 0;
  uint64_t ScratchBytes = 0;
};

std::string findPipelineScript() {
  if (!OccPipelineScript.empty())
    return OccPipelineScript;
  if (const char *Env = std::getenv("DARM_ROCM_PIPELINE"))
    if (*Env)
      return Env;

  static int Anchor = 0;
  std::string Self = sys::fs::getMainExecutable("opt", (void *)&Anchor);
  if (!Self.empty()) {
    // Walk up from <repo>/build/bin/opt to <repo>/scripts/rocm_compile_asm.sh.
    SmallString<256> Dir(Self);
    sys::path::remove_filename(Dir); // bin
    for (unsigned Up = 0; Up < 4; ++Up) {
      SmallString<256> Cand(Dir);
      sys::path::append(Cand, "scripts", "rocm_compile_asm.sh");
      if (sys::fs::can_execute(Cand))
        return std::string(Cand.str());
      sys::path::remove_filename(Dir);
    }
  }
  return "";
}

/// Parse ONLY the target kernel's `.amdhsa_kernel <FnName>` descriptor block.
Optional<LlcAsmMetrics> parseKernelMetricsFromAsm(StringRef Asm,
                                                  StringRef FnName) {
  bool InTarget = false;
  bool FoundBlock = false;
  bool FoundVGPR = false;
  LlcAsmMetrics M;

  SmallVector<StringRef, 0> Lines;
  Asm.split(Lines, '\n');
  for (StringRef Line : Lines) {
    StringRef Trimmed = Line.trim();
    if (!InTarget) {
      if (Trimmed.consume_front(".amdhsa_kernel")) {
        if (Trimmed.trim() == FnName) {
          InTarget = true;
          FoundBlock = true;
        }
      }
      continue;
    }
    if (Trimmed.startswith(".end_amdhsa_kernel"))
      break;

    uint64_t Val = 0;
    if (Trimmed.consume_front(".amdhsa_next_free_vgpr")) {
      if (!Trimmed.trim().getAsInteger(10, Val)) {
        M.NumVGPRs = static_cast<unsigned>(Val);
        FoundVGPR = true;
      }
    } else if (Trimmed.consume_front(".amdhsa_next_free_sgpr")) {
      if (!Trimmed.trim().getAsInteger(10, Val))
        M.NumSGPRs = static_cast<unsigned>(Val);
    } else if (Trimmed.consume_front(".amdhsa_group_segment_fixed_size")) {
      if (!Trimmed.trim().getAsInteger(10, Val))
        M.StaticLDSBytes = static_cast<unsigned>(Val);
    } else if (Trimmed.consume_front(".amdhsa_private_segment_fixed_size")) {
      if (!Trimmed.trim().getAsInteger(10, Val))
        M.ScratchBytes = Val;
    }
  }
  if (!FoundBlock || !FoundVGPR)
    return None;
  return M;
}

unsigned resolveWorkgroupSize(const Function &F) {
  if (F.hasFnAttribute("amdgpu-flat-work-group-size")) {
    StringRef S =
        F.getFnAttribute("amdgpu-flat-work-group-size").getValueAsString();
    auto Pair = S.split(',');
    unsigned MinWG = 0, MaxWG = 0;
    bool HasMin = !Pair.first.trim().getAsInteger(10, MinWG);
    bool HasMax = !Pair.second.trim().getAsInteger(10, MaxWG);
    if (HasMin && HasMax && MinWG == MaxWG && MinWG > 0)
      return std::min(1024u, MinWG);
  }
  StringRef Spec = StringRef(OptWGSize).trim();
  if (!Spec.empty()) {
    unsigned UniformWG = 0;
    if (!Spec.getAsInteger(10, UniformWG)) {
      if (UniformWG == 0)
        report_fatal_error("BaselineOccupancy: -darm-wg-size must be > 0");
      return std::min(1024u, UniformWG);
    }
    SmallVector<StringRef, 8> Entries;
    Spec.split(Entries, ',', /*MaxSplit=*/-1, /*KeepEmpty=*/false);
    for (StringRef Entry : Entries) {
      auto KV = Entry.split('=');
      if (KV.second.empty())
        report_fatal_error(
            "BaselineOccupancy: invalid -darm-wg-size entry '" + Entry +
            "' (expected integer 'N' or 'kernel=N' pairs)");
      unsigned WG = 0;
      if (KV.second.trim().getAsInteger(10, WG) || WG == 0)
        report_fatal_error(
            "BaselineOccupancy: invalid workgroup size in -darm-wg-size "
            "entry '" +
            Entry + "'");
      if (KV.first.trim() == F.getName())
        return std::min(1024u, WG);
    }
    report_fatal_error(
        "BaselineOccupancy: function '" + F.getName() +
        "' not found in -darm-wg-size mapping '" + Spec + "'");
  }
  report_fatal_error(
      "BaselineOccupancy: workgroup size is unknown for function '" +
      F.getName() +
      "' (amdgpu-flat-work-group-size does not have min==max and "
      "-darm-wg-size was not specified)");
}

bool functionHasBarrier(const Function &F) {
  for (const BasicBlock &BB : F) {
    for (const Instruction &I : BB) {
      if (const auto *CI = dyn_cast<CallInst>(&I)) {
        if (const Function *Callee = CI->getCalledFunction()) {
          StringRef Name = Callee->getName();
          if (Name.contains("amdgcn.s.barrier") ||
              Name == "llvm.amdgcn.s.barrier")
            return true;
        }
      }
    }
  }
  return false;
}

} // namespace

double BaselineOccupancy::computeGFX906Occupancy(unsigned NumVGPRs,
                                                 unsigned NumSGPRs,
                                                 unsigned StaticLDSBytes,
                                                 unsigned WGSize,
                                                 bool HasBarrier) {
  // 1. VGPR occupancy limit (gfx906: 256 VGPRs/SIMD, alloc granularity 4)
  unsigned WV = 1;
  if (NumVGPRs <= 24)
    WV = 10;
  else if (NumVGPRs <= 28)
    WV = 9;
  else if (NumVGPRs <= 32)
    WV = 8;
  else if (NumVGPRs <= 36)
    WV = 7;
  else if (NumVGPRs <= 40)
    WV = 6;
  else if (NumVGPRs <= 48)
    WV = 5;
  else if (NumVGPRs <= 64)
    WV = 4;
  else if (NumVGPRs <= 84)
    WV = 3;
  else if (NumVGPRs <= 128)
    WV = 2;
  else
    WV = 1;

  // 2. SGPR occupancy limit (gfx906: 800 SGPRs/SIMD, alloc granularity 16)
  unsigned SGPRAlloc =
      std::max(16u, ((std::max(1u, NumSGPRs) + 15u) / 16u) * 16u);
  unsigned WS = std::min(10u, 800u / SGPRAlloc);

  // 3. Workgroup / LDS / Barrier slot limit (64 KB LDS/CU; 16 WGs/CU or 8 with
  //    barrier)
  unsigned WavesPerWG = std::max(1u, (WGSize + 63u) / 64u);
  unsigned MaxWGsHW = HasBarrier ? 8u : 16u;
  unsigned MaxWGsLDS = 40u;
  if (StaticLDSBytes > 0) {
    unsigned LDSAlloc = ((StaticLDSBytes + 255u) / 256u) * 256u;
    MaxWGsLDS = std::max(1u, 65536u / LDSAlloc);
  }
  unsigned MaxWGs = std::min(MaxWGsHW, MaxWGsLDS);
  double WL = std::min(10.0, static_cast<double>(MaxWGs * WavesPerWG) / 4.0);

  // 4. Verified gfx906 (60 CUs = 4 SEs x 15 CUs/SE) whole-GPU SE SPI wave cap:
  //    512 concurrent waves/SE = 2048 waves / 240 SIMDs = 8.5333 waves/SIMD.
  constexpr double GFX906WholeGPUCap = 2048.0 / 240.0;
  double Occ = std::min({static_cast<double>(WV), static_cast<double>(WS), WL,
                         GFX906WholeGPUCap});
  return std::max(1.0, Occ);
}

BaselineOccupancyInfo BaselineOccupancy::measureForFunction(Function &F) {
  const Module *M = F.getParent();
  if (F.isDeclaration() || !M || !Triple(M->getTargetTriple()).isAMDGPU())
    report_fatal_error(
        "BaselineOccupancy::measureForFunction requires a defined AMDGPU "
        "function");

  std::string TargetCPU;
  if (!OccTargetCPU.empty()) {
    TargetCPU = OccTargetCPU;
  } else if (F.hasFnAttribute("target-cpu")) {
    TargetCPU = std::string(F.getFnAttribute("target-cpu").getValueAsString());
  } else {
    TargetCPU = "gfx906";
  }

  if (getDARMCostModel().Mode == DARMCostMode::Cycles &&
      TargetCPU != "gfx906") {
    report_fatal_error(
        "BaselineOccupancy: cycle cost model (-darm-cost-mode=cycles) is only "
        "calibrated for gfx906, got target-cpu='" +
        TargetCPU + "' on function '" + F.getName() +
        "' (use -darm-cost-mode=insts for non-gfx906 targets)");
  }

  unsigned WGSize = resolveWorkgroupSize(F);

  std::string PipelineScript = findPipelineScript();
  if (PipelineScript.empty())
    report_fatal_error(
        "BaselineOccupancy: could not locate shared ROCm pipeline script "
        "scripts/rocm_compile_asm.sh (set -darm-occ-pipeline)");

  auto T0 = std::chrono::steady_clock::now();

  ValueToValueMapTy VMap;
  std::unique_ptr<Module> SingleMod = CloneModule(
      *M, VMap, [&](const GlobalValue *GV) {
        if (const auto *Fn = dyn_cast<Function>(GV)) {
          if (Fn == &F)
            return true;
          return !Fn->isDeclaration() &&
                 Fn->getCallingConv() != CallingConv::AMDGPU_KERNEL;
        }
        return true;
      });
  if (!SingleMod)
    report_fatal_error("BaselineOccupancy: CloneModule failed for " +
                       F.getName());

  std::string IRBuf;
  {
    raw_string_ostream OS(IRBuf);
    SingleMod->print(OS, nullptr);
  }

  SmallString<128> TmpDir;
  sys::path::system_temp_directory(/*erasedOnReboot=*/true, TmpDir);
  auto makeTempModel = [&](StringRef Pat) {
    SmallString<160> P(TmpDir);
    sys::path::append(P, Pat);
    return P;
  };
  SmallString<160> InPath, AsmPath, ErrPath;
  int InFD = -1;
  if (sys::fs::createTemporaryFile("darm_occ_in", "ll", InFD, InPath))
    report_fatal_error("BaselineOccupancy: failed to create temporary IR file");
  {
    raw_fd_ostream OS(InFD, /*shouldClose=*/true);
    OS << IRBuf;
  }
  sys::fs::createUniquePath(makeTempModel("darm_occ_asm-%%%%%%.s"), AsmPath,
                            false);
  sys::fs::createUniquePath(makeTempModel("darm_occ_err-%%%%%%.log"), ErrPath,
                            false);

  auto Cleanup = [&]() {
    sys::fs::remove(InPath);
    sys::fs::remove(AsmPath);
    sys::fs::remove(ErrPath);
  };

  Optional<StringRef> Redirects[3] = {None, StringRef(ErrPath),
                                      StringRef(ErrPath)};
  SmallVector<StringRef, 8> Args = {PipelineScript, InPath, AsmPath, "--mcpu",
                                    TargetCPU};
  int RC = sys::ExecuteAndWait(PipelineScript, Args, None, Redirects);
  auto T1 = std::chrono::steady_clock::now();
  double TotalMs =
      std::chrono::duration<double, std::milli>(T1 - T0).count();

  if (RC != 0) {
    std::string ErrDetail;
    if (auto ErrBuf = MemoryBuffer::getFile(ErrPath))
      ErrDetail = std::string((*ErrBuf)->getBuffer().take_back(512));
    Cleanup();
    report_fatal_error("BaselineOccupancy: ROCm pipeline failed for function '" +
                       F.getName() + "': " + ErrDetail);
  }

  std::string LlcVersion = "unknown";
  if (auto ErrBuf = MemoryBuffer::getFile(ErrPath)) {
    SmallVector<StringRef, 16> Lines;
    (*ErrBuf)->getBuffer().split(Lines, '\n');
    for (StringRef Line : Lines) {
      StringRef T = Line.trim();
      if (T.consume_front("ROCM_LLC_VERSION=")) {
        LlcVersion = std::string(T.trim());
        break;
      }
    }
  }

  auto BufOrErr = MemoryBuffer::getFile(AsmPath);
  Cleanup();
  if (!BufOrErr)
    report_fatal_error("BaselineOccupancy: failed to read assembly for " +
                       F.getName());

  auto Parsed = parseKernelMetricsFromAsm((*BufOrErr)->getBuffer(), F.getName());
  if (!Parsed.hasValue())
    report_fatal_error(
        "BaselineOccupancy: failed to parse .amdhsa_kernel block for '" +
        F.getName() + "'");

  BaselineOccupancyInfo Info;
  Info.NumVGPRs = Parsed->NumVGPRs;
  Info.NumSGPRs = Parsed->NumSGPRs;
  Info.StaticLDSBytes = Parsed->StaticLDSBytes;
  Info.ScratchBytes = Parsed->ScratchBytes;
  Info.WGSize = WGSize;
  Info.HasBarrier = functionHasBarrier(F);
  Info.Occupancy = computeGFX906Occupancy(
      Info.NumVGPRs, Info.NumSGPRs, Info.StaticLDSBytes, Info.WGSize,
      Info.HasBarrier);
  Info.TotalMs = TotalMs;

  if (AuditOccupancy) {
    errs() << "AUDIT_OCC fn=" << F.getName()
           << " vgpr=" << Info.NumVGPRs
           << " sgpr=" << Info.NumSGPRs
           << " scratch=" << Info.ScratchBytes
           << " lds=" << Info.StaticLDSBytes
           << " wg=" << Info.WGSize
           << " occ=" << format("%.2f", Info.Occupancy)
           << " calls=1"
           << " ms=" << format("%.2f", Info.TotalMs)
           << " llc_ver=\"" << LlcVersion << "\"\n";
  }

  return Info;
}
