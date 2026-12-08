// Authentic open-source kernel from cholla-hydro/cholla (Exact Godunov Riemann solver)
// Source: https://github.com/cholla-hydro/cholla/blob/main/src/riemann_solvers/exact_cuda.cu
// Toro (2009) Exact Hydrodynamic Riemann Solver (4-regime shock/rarefaction sampling).
#ifndef __HIP_SHIM__
#include <hip/hip_runtime.h>
#include <math.h>
#endif

__device__ __forceinline__ void guessP_cholla(double dL, double uL, double pL, double cL,
                                              double dR, double uR, double pR, double cR,
                                              double gamma, double &pStar) {
  double g1 = (gamma - 1.0) / (2.0 * gamma);
  double g3 = 2.0 * gamma / (gamma - 1.0);
  double g5 = 2.0 / (gamma + 1.0);
  double g6 = (gamma - 1.0) / (gamma + 1.0);
  double pMin = fmin(pL, pR), pMax = fmax(pL, pR);
  double qMax = pMax / pMin;
  double pPV = fmax(1e-6, 0.5 * (pL + pR) - 0.125 * (uR - uL) * (dL + dR) * (cL + cR));
  if (qMax <= 2.0 && pMin <= pPV && pPV <= pMax) {
    pStar = pPV;
  } else if (pPV < pMin) {
    double pq = pow(pL / pR, g1);
    double uM = (pq * uL / cL + uR / cR + 2.0 / (gamma - 1.0) * (pq - 1.0)) / (pq / cL + 1.0 / cR);
    double ptL = 1.0 + 0.5 * (gamma - 1.0) * (uL - uM) / cL;
    double ptR = 1.0 + 0.5 * (gamma - 1.0) * (uM - uR) / cR;
    pStar = 0.5 * (pL * pow(ptL, g3) + pR * pow(ptR, g3));
  } else {
    double gL = sqrt((g5 / dL) / (g6 * pL + pPV));
    double gR = sqrt((g5 / dR) / (g6 * pR + pPV));
    pStar = fmax(1e-6, (gL * pL + gR * pR - (uR - uL)) / (gL + gR));
  }
}

extern "C" __global__ void cholla_exact_kernel(const double *__restrict__ inL,
                                               const double *__restrict__ inR,
                                               double *__restrict__ outFlux,
                                               int n, double gamma) {
  int tid = blockIdx.x * blockDim.x + threadIdx.x;
  if (tid >= n) return;

  double dL = fmax(inL[tid + 0 * n], 1e-12), uL = inL[tid + 1 * n], vL = inL[tid + 2 * n], wL = inL[tid + 3 * n], pL = fmax(inL[tid + 4 * n], 1e-12);
  double dR = fmax(inR[tid + 0 * n], 1e-12), uR = inR[tid + 1 * n], vR = inR[tid + 2 * n], wR = inR[tid + 3 * n], pR = fmax(inR[tid + 4 * n], 1e-12);
  double cL = sqrt(gamma * pL / dL), cR = sqrt(gamma * pR / dR);
  double g1 = (gamma - 1.0) / (2.0 * gamma);
  double g2 = (gamma + 1.0) / (2.0 * gamma);
  double g4 = 2.0 / (gamma - 1.0);
  double g5 = 2.0 / (gamma + 1.0);
  double g6 = (gamma - 1.0) / (gamma + 1.0);
  double g7 = 0.5 * (gamma - 1.0);

  double pM = 0.0;
  guessP_cholla(dL, uL, pL, cL, dR, uR, pR, cR, gamma, pM);

  double fL = 0.0, fLd = 0.0, fR = 0.0, fRd = 0.0;
  for (int it = 0; it < 6; ++it) {
    if (pM <= pL) {
      double pr = pM / pL;
      fL = g4 * cL * (pow(pr, g1) - 1.0);
      fLd = (1.0 / (dL * cL)) * pow(pr, -g2);
    } else {
      double A = g5 / dL, B = g6 * pL;
      double qrt = sqrt(A / (B + pM));
      fL = (pM - pL) * qrt;
      fLd = (1.0 - 0.5 * (pM - pL) / (B + pM)) * qrt;
    }
    if (pM <= pR) {
      double pr = pM / pR;
      fR = g4 * cR * (pow(pr, g1) - 1.0);
      fRd = (1.0 / (dR * cR)) * pow(pr, -g2);
    } else {
      double A = g5 / dR, B = g6 * pR;
      double qrt = sqrt(A / (B + pM));
      fR = (pM - pR) * qrt;
      fRd = (1.0 - 0.5 * (pM - pR) / (B + pM)) * qrt;
    }
    pM = fmax(1e-6, pM - (fL + fR + uR - uL) / (fLd + fRd));
  }
  double uM = 0.5 * (uL + uR + fR - fL);

  double dS, uS, pS, vS, wS;
  if (0.0 <= uM) {
    vS = vL; wS = wL;
    if (pM <= pL) {
      double shL = uL - cL;
      if (0.0 <= shL) {
        dS = dL; uS = uL; pS = pL;
      } else {
        double cmL = cL * pow(pM / pL, g1);
        double stL = uM - cmL;
        if (0.0 > stL) {
          dS = dL * pow(pM / pL, 1.0 / gamma); uS = uM; pS = pM;
        } else {
          uS = g5 * (cL + g7 * uL);
          double c = g5 * (cL + g7 * uL);
          dS = dL * pow(c / cL, g4);
          pS = pL * pow(c / cL, 2.0 * gamma / (gamma - 1.0));
        }
      }
    } else {
      double pml = pM / pL;
      double sL = uL - cL * sqrt(g2 * pml + g1);
      if (0.0 <= sL) { dS = dL; uS = uL; pS = pL; }
      else { dS = dL * (pml + g6) / (pml * g6 + 1.0); uS = uM; pS = pM; }
    }
  } else {
    vS = vR; wS = wR;
    if (pM > pR) {
      double pmr = pM / pR;
      double sR = uR + cR * sqrt(g2 * pmr + g1);
      if (0.0 >= sR) { dS = dR; uS = uR; pS = pR; }
      else { dS = dR * (pmr + g6) / (pmr * g6 + 1.0); uS = uM; pS = pM; }
    } else {
      double shR = uR + cR;
      if (0.0 >= shR) {
        dS = dR; uS = uR; pS = pR;
      } else {
        double cmR = cR * pow(pM / pR, g1);
        double stR = uM + cmR;
        if (0.0 <= stR) {
          dS = dR * pow(pM / pR, 1.0 / gamma); uS = uM; pS = pM;
        } else {
          uS = g5 * (-cR + g7 * uR);
          double c = g5 * (cR - g7 * uR);
          dS = dR * pow(c / cR, g4);
          pS = pR * pow(c / cR, 2.0 * gamma / (gamma - 1.0));
        }
      }
    }
  }

  double E = pS / (gamma - 1.0) + 0.5 * dS * (uS * uS + vS * vS + wS * wS);
  outFlux[tid + 0 * n] = dS * uS;
  outFlux[tid + 1 * n] = dS * uS * uS + pS;
  outFlux[tid + 2 * n] = dS * uS * vS;
  outFlux[tid + 3 * n] = dS * uS * wS;
  outFlux[tid + 4 * n] = (E + pS) * uS;
}
