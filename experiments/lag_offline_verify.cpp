#define DARM_STAGE1_STANDALONE
#include "LagrangianFlowMatcher.h"
#include <chrono>
#include <cstdio>
#include <fstream>
#include <iostream>

int main(int argc, char **argv) {
  if (argc < 2) {
    std::cerr << "Usage: lag_offline_verify <inst.txt> [max_iters]\n";
    return 2;
  }
  std::ifstream In(argv[1]);
  if (!In) {
    std::cerr << "Cannot open " << argv[1] << "\n";
    return 2;
  }
  unsigned MaxIters = (argc >= 3) ? static_cast<unsigned>(std::atoi(argv[2])) : 50;
  const char *DumpCandsPath = (argc >= 4 && argv[3][0] != '\0') ? argv[3] : nullptr;

  darm_stage1::Stage1Instance Inst;
  unsigned NumEL, NumER, NumC, NumS;
  if (!(In >> Inst.NL >> Inst.NR >> NumEL >> NumER >> NumC >> NumS))
    return 3;
  Inst.EdgesL.resize(NumEL);
  for (unsigned I = 0; I < NumEL; ++I)
    In >> Inst.EdgesL[I].first >> Inst.EdgesL[I].second;
  Inst.EdgesR.resize(NumER);
  for (unsigned I = 0; I < NumER; ++I)
    In >> Inst.EdgesR[I].first >> Inst.EdgesR[I].second;
  Inst.Cands.resize(NumC);
  for (unsigned I = 0; I < NumC; ++I) {
    unsigned K;
    In >> Inst.Cands[I].U >> Inst.Cands[I].V >> Inst.Cands[I].O >>
        Inst.Cands[I].B >> K;
    Inst.Cands[I].Reqs.resize(K);
    for (unsigned R = 0; R < K; ++R)
      In >> Inst.Cands[I].Reqs[R];
  }
  Inst.Selects.resize(NumS);
  for (unsigned I = 0; I < NumS; ++I) {
    int IsE;
    In >> Inst.Selects[I].Sigma >> Inst.Selects[I].ProdU >>
        Inst.Selects[I].ProdV >> IsE;
    Inst.Selects[I].IsExit = (IsE != 0);
  }
  // Optional trailing NonSpecL / NonSpecR masks (full symmetry with opt)
  int Flag = 0;
  if (In >> Flag) {
    Inst.NonSpecL.resize(Inst.NL, 0);
    Inst.NonSpecL[0] = static_cast<uint8_t>(Flag != 0 ? 1 : 0);
    for (unsigned U = 1; U < Inst.NL && (In >> Flag); ++U)
      Inst.NonSpecL[U] = static_cast<uint8_t>(Flag != 0 ? 1 : 0);
    Inst.NonSpecR.resize(Inst.NR, 0);
    for (unsigned V = 0; V < Inst.NR && (In >> Flag); ++V)
      Inst.NonSpecR[V] = static_cast<uint8_t>(Flag != 0 ? 1 : 0);
  }

  darm_stage1::Stage1LagConfig Cfg;
  Cfg.MaxIters = MaxIters;
  auto T0 = std::chrono::steady_clock::now();
  auto Res = darm_stage1::solveStage1Lagrangian(Inst, Cfg);
  double Ms = std::chrono::duration<double, std::milli>(
                  std::chrono::steady_clock::now() - T0)
                  .count();

  // Re-verify exact objective & (C1) feasibility independently
  std::vector<int> DL(Inst.NL, 0), DR(Inst.NR, 0);
  bool C1Ok = true;
  for (unsigned CIdx : Res.ChosenCands) {
    if (++DL[Inst.Cands[CIdx].U] > 1) C1Ok = false;
    if (++DR[Inst.Cands[CIdx].V] > 1) C1Ok = false;
  }
  double ReObj = darm_stage1::computeExactObjective(Inst, Res.ChosenCands);

  if (DumpCandsPath) {
    std::ofstream Out(DumpCandsPath);
    for (unsigned CIdx : Res.ChosenCands)
      Out << CIdx << "\n";
  }

  std::printf("%.6f %.6f %.6f %u %u %zu %d %d %.3f\n", Res.PrimalObj, Res.DualUB,
              ReObj, Res.Iters, Res.CycCuts, Res.Matching.size(), C1Ok ? 1 : 0,
              Res.Certified ? 1 : 0, Ms);
  return 0;
}
