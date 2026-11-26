// Authentic open-source kernel from cholla-hydro/cholla
// Source: https://github.com/cholla-hydro/cholla/blob/main/src/riemann_solvers/hlld_cuda.cu
// Miyoshi & Kusano (2005) 6-wave HLLD MHD Riemann solver.
#ifndef __HIP_SHIM__
#include <hip/hip_runtime.h>
#include <math.h>
#endif

using Real = double;
static constexpr Real TINY_NUMBER = 1e-20;
static constexpr Real HLLD_SMALL  = 1e-8;

struct MhdState {
  Real density, velocityX, velocityY, velocityZ, energy, magneticY, magneticZ;
  Real gasPressure, totalPressure;
};
struct MhdSpeeds { Real L, R, M, LStar, RStar; };
struct MhdFlux { Real density, momentumX, momentumY, momentumZ, energy, magneticY, magneticZ; };
struct MhdStarState { Real density, velocityY, velocityZ, energy, magneticY, magneticZ; };
struct MhdDoubleStarState { Real velocityY, velocityZ, energyL, energyR, magneticY, magneticZ; };

__device__ __forceinline__ Real dot3(Real a1, Real a2, Real a3, Real b1, Real b2, Real b3) {
  return a1 * b1 + a2 * b2 + a3 * b3;
}
__device__ __forceinline__ Real fastMagnetosonic(Real d, Real p, Real bx, Real by, Real bz, Real gamma) {
  Real b2 = bx * bx + by * by + bz * bz;
  Real gp = gamma * p;
  Real t1 = gp + b2;
  Real disc = fmax(t1 * t1 - 4.0 * gp * bx * bx, 0.0);
  return sqrt(0.5 * (t1 + sqrt(disc)) / d);
}
__device__ __forceinline__ MhdFlux nonStarFluxes(const MhdState &s, Real bx) {
  MhdFlux f;
  f.density   = s.density * s.velocityX;
  f.momentumX = s.density * s.velocityX * s.velocityX + s.totalPressure - bx * bx;
  f.momentumY = s.density * s.velocityX * s.velocityY - bx * s.magneticY;
  f.momentumZ = s.density * s.velocityX * s.velocityZ - bx * s.magneticZ;
  f.energy    = (s.energy + s.totalPressure) * s.velocityX - bx * dot3(s.velocityX, s.velocityY, s.velocityZ, bx, s.magneticY, s.magneticZ);
  f.magneticY = s.magneticY * s.velocityX - bx * s.velocityY;
  f.magneticZ = s.magneticZ * s.velocityX - bx * s.velocityZ;
  return f;
}
__device__ __forceinline__ MhdStarState computeStarState(const MhdState &s, const MhdSpeeds &sp, Real sSide, Real bx, Real ptStar) {
  MhdStarState st;
  st.density = s.density * (sSide - s.velocityX) / (sSide - sp.M);
  Real denom = s.density * (sSide - s.velocityX) * (sSide - sp.M) - bx * bx;
  if (fabs(denom) < HLLD_SMALL * ptStar) {
    st.velocityY = s.velocityY;
    st.velocityZ = s.velocityZ;
    st.magneticY = s.magneticY;
    st.magneticZ = s.magneticZ;
  } else {
    Real coef = bx * (sp.M - s.velocityX) / denom;
    st.velocityY = s.velocityY - s.magneticY * coef;
    st.velocityZ = s.velocityZ - s.magneticZ * coef;
    Real tp = (sSide - s.velocityX);
    Real coefB = (s.density * tp * tp - bx * bx) / denom;
    st.magneticY = s.magneticY * coefB;
    st.magneticZ = s.magneticZ * coefB;
  }
  st.energy = (s.energy * (sSide - s.velocityX) - s.totalPressure * s.velocityX + ptStar * sp.M +
               bx * (dot3(s.velocityX, s.velocityY, s.velocityZ, bx, s.magneticY, s.magneticZ) -
                     dot3(sp.M, st.velocityY, st.velocityZ, bx, st.magneticY, st.magneticZ))) / (sSide - sp.M);
  return st;
}
__device__ __forceinline__ MhdFlux starFluxes(const MhdStarState &st, const MhdState &s, const MhdFlux &fl, const MhdSpeeds &sp, Real sSide) {
  MhdFlux sf;
  sf.density   = fl.density   + sSide * (st.density - s.density);
  sf.momentumX = fl.momentumX + sSide * (st.density * sp.M - s.density * s.velocityX);
  sf.momentumY = fl.momentumY + sSide * (st.density * st.velocityY - s.density * s.velocityY);
  sf.momentumZ = fl.momentumZ + sSide * (st.density * st.velocityZ - s.density * s.velocityZ);
  sf.energy    = fl.energy    + sSide * (st.energy - s.energy);
  sf.magneticY = fl.magneticY + sSide * (st.magneticY - s.magneticY);
  sf.magneticZ = fl.magneticZ + sSide * (st.magneticZ - s.magneticZ);
  return sf;
}
__device__ __forceinline__ MhdDoubleStarState computeDoubleStarState(const MhdStarState &stL, const MhdStarState &stR, Real bx, Real ptStar, const MhdSpeeds &sp) {
  MhdDoubleStarState dst;
  if (0.5 * bx * bx < HLLD_SMALL * ptStar) {
    if (sp.M >= 0.0) {
      dst.velocityY = stL.velocityY; dst.velocityZ = stL.velocityZ;
      dst.magneticY = stL.magneticY; dst.magneticZ = stL.magneticZ;
      dst.energyL = stL.energy; dst.energyR = stR.energy;
    } else {
      dst.velocityY = stR.velocityY; dst.velocityZ = stR.velocityZ;
      dst.magneticY = stR.magneticY; dst.magneticZ = stR.magneticZ;
      dst.energyL = stL.energy; dst.energyR = stR.energy;
    }
  } else {
    Real sqrtDL = sqrt(stL.density);
    Real sqrtDR = sqrt(stR.density);
    Real invD = 1.0 / (sqrtDL + sqrtDR);
    Real sgnB = copysign(1.0, bx);
    dst.velocityY = invD * (sqrtDL * stL.velocityY + sqrtDR * stR.velocityY + sgnB * (stR.magneticY - stL.magneticY));
    dst.velocityZ = invD * (sqrtDL * stL.velocityZ + sqrtDR * stR.velocityZ + sgnB * (stR.magneticZ - stL.magneticZ));
    dst.magneticY = invD * (sqrtDL * stR.magneticY + sqrtDR * stL.magneticY + sgnB * (sqrtDL * sqrtDR) * (stR.velocityY - stL.velocityY));
    dst.magneticZ = invD * (sqrtDL * stR.magneticZ + sqrtDR * stL.magneticZ + sgnB * (sqrtDL * sqrtDR) * (stR.velocityZ - stL.velocityZ));
    Real vdotB = dot3(sp.M, dst.velocityY, dst.velocityZ, bx, dst.magneticY, dst.magneticZ);
    dst.energyL = stL.energy - sqrtDL * sgnB * (dot3(sp.M, stL.velocityY, stL.velocityZ, bx, stL.magneticY, stL.magneticZ) - vdotB);
    dst.energyR = stR.energy + sqrtDR * sgnB * (dot3(sp.M, stR.velocityY, stR.velocityZ, bx, stR.magneticY, stR.magneticZ) - vdotB);
  }
  return dst;
}
__device__ __forceinline__ MhdFlux doubleStarFluxes(const MhdDoubleStarState &dst, Real dstE, const MhdStarState &st, const MhdState &s, const MhdFlux &fl, const MhdSpeeds &sp, Real sSide, Real sSideStar) {
  MhdFlux df;
  Real sd = sSideStar - sSide;
  df.density   = fl.density   - sSide * s.density - sd * st.density + sSideStar * st.density;
  df.momentumX = fl.momentumX - sSide * (s.density * s.velocityX) - sd * (st.density * sp.M) + sSideStar * (st.density * sp.M);
  df.momentumY = fl.momentumY - sSide * (s.density * s.velocityY) - sd * (st.density * st.velocityY) + sSideStar * (st.density * dst.velocityY);
  df.momentumZ = fl.momentumZ - sSide * (s.density * s.velocityZ) - sd * (st.density * st.velocityZ) + sSideStar * (st.density * dst.velocityZ);
  df.energy    = fl.energy    - sSide * s.energy - sd * st.energy + sSideStar * dstE;
  df.magneticY = fl.magneticY - sSide * s.magneticY - sd * st.magneticY + sSideStar * dst.magneticY;
  df.magneticZ = fl.magneticZ - sSide * s.magneticZ - sd * st.magneticZ + sSideStar * dst.magneticZ;
  return df;
}
__device__ __forceinline__ void storeFlux(int tid, int n, Real *out, const MhdFlux &f) {
  out[tid + 0 * n] = f.density;
  out[tid + 1 * n] = f.momentumX;
  out[tid + 2 * n] = f.momentumY;
  out[tid + 3 * n] = f.momentumZ;
  out[tid + 4 * n] = f.energy;
  out[tid + 5 * n] = f.magneticY;
  out[tid + 6 * n] = f.magneticZ;
}

extern "C" __global__ void cholla_hlld_kernel(const Real *__restrict__ inL,
                                              const Real *__restrict__ inR,
                                              const Real *__restrict__ inBx,
                                              Real *__restrict__ outFlux,
                                              int n_cells, Real gamma) {
  int tid = blockIdx.x * blockDim.x + threadIdx.x;
  if (tid >= n_cells) return;
  Real bx = inBx[tid];
  auto loadS = [&](const Real *arr) -> MhdState {
    MhdState s;
    s.density   = fmax(arr[tid + 0 * n_cells], TINY_NUMBER);
    s.velocityX = arr[tid + 1 * n_cells];
    s.velocityY = arr[tid + 2 * n_cells];
    s.velocityZ = arr[tid + 3 * n_cells];
    s.gasPressure = fmax(arr[tid + 4 * n_cells], TINY_NUMBER);
    s.magneticY = arr[tid + 5 * n_cells];
    s.magneticZ = arr[tid + 6 * n_cells];
    Real b2 = bx * bx + s.magneticY * s.magneticY + s.magneticZ * s.magneticZ;
    Real v2 = s.velocityX * s.velocityX + s.velocityY * s.velocityY + s.velocityZ * s.velocityZ;
    s.energy = s.gasPressure / (gamma - 1.0) + 0.5 * s.density * v2 + 0.5 * b2;
    s.totalPressure = s.gasPressure + 0.5 * b2;
    return s;
  };
  MhdState stateL = loadS(inL);
  MhdState stateR = loadS(inR);

  Real cfL = fastMagnetosonic(stateL.density, stateL.gasPressure, bx, stateL.magneticY, stateL.magneticZ, gamma);
  Real cfR = fastMagnetosonic(stateR.density, stateR.gasPressure, bx, stateR.magneticY, stateR.magneticZ, gamma);
  Real cfMax = fmax(cfL, cfR);
  MhdSpeeds sp;
  sp.L = fmin(stateL.velocityX, stateR.velocityX) - cfMax;
  sp.R = fmax(stateL.velocityX, stateR.velocityX) + cfMax;

  MhdFlux fluxL = nonStarFluxes(stateL, bx);
  if (sp.L > 0.0) { storeFlux(tid, n_cells, outFlux, fluxL); return; }
  MhdFlux fluxR = nonStarFluxes(stateR, bx);
  if (sp.R < 0.0) { storeFlux(tid, n_cells, outFlux, fluxR); return; }

  Real sRd = sp.R - stateR.velocityX;
  Real sLd = sp.L - stateL.velocityX;
  sp.M = (sRd * stateR.density * stateR.velocityX - sLd * stateL.density * stateL.velocityX - stateR.totalPressure + stateL.totalPressure) /
         (sRd * stateR.density - sLd * stateL.density);
  Real ptStar = (sRd * stateR.density * stateL.totalPressure - sLd * stateL.density * stateR.totalPressure +
                 stateL.density * stateR.density * sRd * sLd * (stateR.velocityX - stateL.velocityX)) /
                (sRd * stateR.density - sLd * stateL.density);

  MhdStarState stL = computeStarState(stateL, sp, sp.L, bx, ptStar);
  sp.LStar = sp.M - fabs(bx) / sqrt(stL.density);
  if (sp.LStar > 0.0 && sp.L <= 0.0) {
    storeFlux(tid, n_cells, outFlux, starFluxes(stL, stateL, fluxL, sp, sp.L));
    return;
  }

  MhdStarState stR = computeStarState(stateR, sp, sp.R, bx, ptStar);
  sp.RStar = sp.M + fabs(bx) / sqrt(stR.density);
  if (sp.RStar <= 0.0 && sp.R >= 0.0) {
    storeFlux(tid, n_cells, outFlux, starFluxes(stR, stateR, fluxR, sp, sp.R));
    return;
  }

  MhdDoubleStarState dst = computeDoubleStarState(stL, stR, bx, ptStar, sp);
  if (sp.M > 0.0 && sp.LStar <= 0.0) {
    storeFlux(tid, n_cells, outFlux, doubleStarFluxes(dst, dst.energyL, stL, stateL, fluxL, sp, sp.L, sp.LStar));
    return;
  }
  if (sp.RStar > 0.0 && sp.M <= 0.0) {
    storeFlux(tid, n_cells, outFlux, doubleStarFluxes(dst, dst.energyR, stR, stateR, fluxR, sp, sp.R, sp.RStar));
    return;
  }
}
