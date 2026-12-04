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
// Formulation matches experiments/ilp_stage1_oracle.py (solve_instance_with_guard_2way):
//   - Variables: x_m (matching), y_s (select), g_L/g_R (guard membership),
//     h_L/h_R (layer index), H (layer count), lambda_{w,k}, aL_k, aR_k, b_k.
//   - Exact accelerations A1 (Old-ILP split-cost cutoff), A2 (strict lower
//     bound C_min_2way), A3 (zero-cand forced guard propagation), A4 (clique-
//     aggregated select cuts, symmetry breaking, LP bound cutoff, lazy minimal
//     cycle cuts with continuous TOPO fallback for NL+NR <= 120).
//   - Reproducibility: single-threaded (threads=1, random_seed=0), primary
//     deterministic node limit (MaxNodes), wall-clock TimeLimitSec safety net.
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
};

struct FullILPResult {
  bool Valid = false;        // True iff a direct (u,v,o,g,h) plan is populated
  bool Certified = false;    // True iff proven globally optimal (within 1e-6)
  bool FallbackLag = false;  // True iff LagFlow solution was used as fallback
  std::string Status;        // e.g. Optimal(lag+bound), Optimal(bound), Optimal(cutoff), Optimal, Optimal+TOPO, Limit(lp_iters), FallbackLag
  std::string LimitHit = "none"; // none | lp_iters | node_limit | time_limit | max_cands | fn_budget | no_highs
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

} // namespace darm_stage1

#endif // LLVM_TRANSFORMS_CFMELDER_FULLILPSOLVER_H
