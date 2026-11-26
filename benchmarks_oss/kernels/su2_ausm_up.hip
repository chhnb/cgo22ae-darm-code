// Authentic open-source kernel from su2code/SU2
// Source: https://github.com/su2code/SU2/blob/master/SU2_CFD/src/numerics/flow/convection/ausm_slau.cpp
// Liou (2006) AUSM+-up all-speed aerospace compressible CFD convective flux solver.
#ifndef __HIP_SHIM__
#include <hip/hip_runtime.h>
#include <math.h>
#endif

extern "C" __global__ void su2_ausm_up_kernel(const double *__restrict__ inL,
                                              const double *__restrict__ inR,
                                              const double *__restrict__ inNormal,
                                              double *__restrict__ outFlux,
                                              int n_faces, double gamma, double Minf) {
  int tid = blockIdx.x * blockDim.x + threadIdx.x;
  if (tid >= n_faces) return;

  double nx = inNormal[tid + 0 * n_faces];
  double ny = inNormal[tid + 1 * n_faces];
  double nz = inNormal[tid + 2 * n_faces];
  double area = sqrt(nx * nx + ny * ny + nz * nz);
  double unx = nx / area, uny = ny / area, unz = nz / area;

  double rhoL = inL[tid + 0 * n_faces], uL = inL[tid + 1 * n_faces], vL = inL[tid + 2 * n_faces], wL = inL[tid + 3 * n_faces], pL = inL[tid + 4 * n_faces];
  double rhoR = inR[tid + 0 * n_faces], uR = inR[tid + 1 * n_faces], vR = inR[tid + 2 * n_faces], wR = inR[tid + 3 * n_faces], pR = inR[tid + 4 * n_faces];

  double VnL = uL * unx + vL * uny + wL * unz;
  double VnR = uR * unx + vR * uny + wR * unz;
  double HL = (gamma / (gamma - 1.0)) * (pL / rhoL) + 0.5 * (uL * uL + vL * vL + wL * wL);
  double HR = (gamma / (gamma - 1.0)) * (pR / rhoR) + 0.5 * (uR * uR + vR * vR + wR * wR);

  double astarL = sqrt(2.0 * (gamma - 1.0) / (gamma + 1.0) * HL);
  double astarR = sqrt(2.0 * (gamma - 1.0) / (gamma + 1.0) * HR);
  double ahatL = astarL * astarL / fmax(astarL, VnL);
  double ahatR = astarR * astarR / fmax(astarR, -VnR);
  double aF = fmin(ahatL, ahatR);

  double mL = VnL / aF;
  double mR = VnR / aF;
  double MFsq = 0.5 * (mL * mL + mR * mR);
  double Mrefsq = fmin(1.0, fmax(MFsq, Minf * Minf));
  double fa = 2.0 * sqrt(Mrefsq) - Mrefsq;
  double alpha = (3.0 / 16.0) * (-4.0 + 5.0 * fa * fa);
  double beta = 0.125;

  double mLP, pLP, mRM, pRM;
  if (fabs(mL) <= 1.0) {
    double p1 = 0.25 * (mL + 1.0) * (mL + 1.0);
    double p2 = (mL * mL - 1.0) * (mL * mL - 1.0);
    mLP = p1 + beta * p2;
    pLP = p1 * (2.0 - mL) + alpha * mL * p2;
  } else {
    mLP = 0.5 * (mL + fabs(mL));
    pLP = mLP / mL;
  }

  if (fabs(mR) <= 1.0) {
    double p1 = 0.25 * (mR - 1.0) * (mR - 1.0);
    double p2 = (mR * mR - 1.0) * (mR * mR - 1.0);
    mRM = -p1 - beta * p2;
    pRM = p1 * (2.0 + mR) - alpha * mR * p2;
  } else {
    mRM = 0.5 * (mR - fabs(mR));
    pRM = mRM / mR;
  }

  double Kp = 0.25, Ku = 0.75, sigma = 1.0;
  double rhoF = 0.5 * (rhoL + rhoR);
  double mF = mLP + mRM - (Kp / fa) * fmax(1.0 - sigma * MFsq, 0.0) * (pR - pL) / (rhoF * aF * aF);
  double pF = pLP * pL + pRM * pR - Ku * pLP * pRM * (rhoL + rhoR) * fa * aF * (VnR - VnL);

  double massFlux = (mF > 0.0) ? (aF * mF * rhoL) : (aF * mF * rhoR);
  double f0, f1, f2, f3, f4;
  if (massFlux > 0.0) {
    f0 = massFlux * area;
    f1 = (massFlux * uL + pF * unx) * area;
    f2 = (massFlux * vL + pF * uny) * area;
    f3 = (massFlux * wL + pF * unz) * area;
    f4 = (massFlux * HL) * area;
  } else {
    f0 = massFlux * area;
    f1 = (massFlux * uR + pF * unx) * area;
    f2 = (massFlux * vR + pF * uny) * area;
    f3 = (massFlux * wR + pF * unz) * area;
    f4 = (massFlux * HR) * area;
  }
  outFlux[tid + 0 * n_faces] = f0;
  outFlux[tid + 1 * n_faces] = f1;
  outFlux[tid + 2 * n_faces] = f2;
  outFlux[tid + 3 * n_faces] = f3;
  outFlux[tid + 4 * n_faces] = f4;
}
