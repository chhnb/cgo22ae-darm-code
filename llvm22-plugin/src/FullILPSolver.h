//===- FullILPSolver.h - Built-in HiGHS 2-Way Guard-Segment ILP -*- C++ -*-===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// In-compiler exact 2-way guard-segment MILP solver for Stage-1 B2B melding
// using the HiGHS C++ API (when compiled with DARM_WITH_HIGHS=ON).
//
// Formulation (Decoupled Two-Stage Exact Matching + Polynomial Guard Layering):
//   - Step 0: Lagrangian min-cut relaxation (fast exact certification + warm start).
//   - Step 1: Compact acyclic matching MILP (x_m, y_s) with lazy cycle cuts,
//             order-preserving symmetry breaking, and on-demand 2-cycle cliques.
//   - Post-solve: Exact polynomial-time guard-segment layering (deriveFullSolution).
//   - Deterministic execution: single-threaded (threads=1, random_seed=0),
//     LP simplex iteration limit & MIP node limit, hard wall-clock safety cap.
//   - Fallback: whenever HiGHS is unavailable, |P| > MaxCands, or the solver
//     hits a limit without beating LagFlow, falls back to the built-in
//     LagrangianFlowMatcher solution.
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_TRANSFORMS_CFMELDER_FULLILPSOLVER_H
#define LLVM_TRANSFORMS_CFMELDER_FULLILPSOLVER_H

#include "LagrangianFlowMatcher.h"
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace darm_stage1 {

struct FullILPConfig {
  bool IsCanonicalDiamond = true;
  double CostSplit1Way = 4.0;
  double CostSplit2Way = 7.0;
  double RetainedExtra1Way = 0.0;
  double RetainedExtra2Way = 0.0;
  /// Optional normalized eliminated outer-branch credit (>= 0 overrides
  /// IsCanonicalDiamond ? CostSplit2Way : 0.0) in per-merged-wavefront units.
  double OuterBranchCredit = -1.0;
  unsigned MaxBranchSplits = 16;
  unsigned LagMaxIters = 50;
  /// Deterministic per-block LP simplex iteration limit (0 = unlimited).
  int64_t MaxLpIters = 120000;
  /// Deterministic MIP node limit per block (0 = unlimited).
  int64_t MaxMipNodes = 2000;
  /// Hard wall-clock safety cap in seconds (aborts via report_fatal_error).
  double SafetyTimeoutSec = 600.0;
  unsigned MaxCompatPairs = 25000;
  bool AuditLagCert = false;
  bool SkipStep0 = false;
  bool AuditStats = false;
  bool CaptureAuditOnly = false;
};

struct FullILPResult {
  bool Valid = false;        // True iff a direct (u,v,o,g,h) plan is populated
  bool Certified = false;    // True iff proven globally optimal (within 1e-6)
  bool FallbackLag = false;  // True iff LagFlow solution was used as fallback
  std::string Status;        // e.g. Optimal(lag+bound), Optimal(bound), Optimal(cutoff), Optimal, Optimal+TOPO, Limit(lp_iters), FallbackLag
  std::string LimitHit = "none";
  std::string AuditLine; // none | lp_iters | node_limit | time_limit | max_cands | fn_budget | no_highs
  double ObjFull = 0.0;      // Exact 2-way full objective
  double DualBound = 0.0;    // Global upper bound
  double GapPct = 0.0;       // Optimality gap (%)
  int64_t MipNodes = 0;      // Total HiGHS MIP nodes explored
  int64_t LpIters = 0;       // Cumulative HiGHS LP simplex iterations
  double SolveMs = 0.0;      // Wall-clock solve time (ms)

  std::vector<unsigned> ChosenCands;
  std::vector<std::pair<unsigned, unsigned>> Pairs;
  std::vector<uint8_t> PairSwap;
  std::vector<uint8_t> GL, GR;
  std::vector<unsigned> HL, HR;
  unsigned PlanH = 0;
  unsigned Num1Way = 0;
  unsigned Num2Way = 0;
  std::vector<std::string> SegKinds;
};

/// Returns true iff opt was compiled with HiGHS C++ API support.
bool isBuiltinHiGHSAvailable();

/// Solve the full 2-way guard-segment B2B problem on a pre-built Stage1Instance.
/// If HiGHS is disabled or a limit is hit without improving over LagFlow,
/// cleanly falls back to LagFlow (setting FallbackLag = true).
FullILPResult solveFullILP2Way(const Stage1Instance &Inst,
                               unsigned CompatPairCount,
                               const FullILPConfig &Cfg);

/// Unified Stage-1 solver interface: takes a canonical Stage1Instance and
/// returns a Stage-1 matching (and optional direct 2-way guard/layer schedule).
class Stage1Solver {
public:
  virtual ~Stage1Solver() = default;
  virtual FullILPResult solve(const Stage1Instance &Inst,
                              unsigned CompatPairCount,
                              const FullILPConfig &Cfg) const = 0;
};

/// Exact 2-way guard-segment MILP solver (HiGHS) with centralized LagFlow
/// fallback when HiGHS is unavailable, |P| > MaxCompatPairs, or deterministic
/// budget is exhausted.
class FullILPStage1Solver final : public Stage1Solver {
public:
  FullILPResult solve(const Stage1Instance &Inst, unsigned CompatPairCount,
                      const FullILPConfig &Cfg) const override;
};

/// Lagrangian relaxation + s-t MinCut + dependency-aware NW solver.
class LagFlowStage1Solver final : public Stage1Solver {
public:
  FullILPResult solve(const Stage1Instance &Inst, unsigned CompatPairCount,
                      const FullILPConfig &Cfg) const override;
};


struct DARMPhaseProfile {
  double RecognizeMs = 0.0;
  double PrepareMs = 0.0;
  double RegAnalyzerMs = 0.0;
  double EvalB2BMs = 0.0;
  double EvalR2RMs = 0.0;
  double EvalB2RMs = 0.0;
  double BuildInstMs = 0.0;
  double Stage1SolveMs = 0.0;
  double Stage1CacheHitMs = 0.0;
  double Stage2SchedMs = 0.0;
  double CommitMs = 0.0;
  double RecomputeMs = 0.0;
  double CacheSnapMs = 0.0;
  uint64_t EvalCalls = 0;
  uint64_t PrepareCalls = 0;
  uint64_t Stage1SolveCalls = 0;
  uint64_t Stage1CacheHits = 0;
  uint64_t CacheErased = 0;
  uint64_t CacheKept = 0;
  void reset() { *this = DARMPhaseProfile{}; }
};
extern DARMPhaseProfile gDARMProf;

} // namespace darm_stage1

#endif // LLVM_TRANSFORMS_CFMELDER_FULLILPSOLVER_H
