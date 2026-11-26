// Authentic open-source kernel from PrincetonUniversity/athena (Athena++)
// Source: https://github.com/PrincetonUniversity/athena/blob/master/src/hydro/rsolvers/mhd/hlld.cpp
// 7-way HLLD MHD Riemann solver (Miyoshi & Kusano 2005, mirror-symmetric contact).
#ifndef __HIP_SHIM__
#include <hip/hip_runtime.h>
#include <math.h>
#endif

static constexpr double SMALL_NUMBER = 1e-8;

struct Cons1D { double d, mx, my, mz, e, by, bz; };

extern "C" __global__ void athena_hlld_kernel(const double *__restrict__ inL,
                                              const double *__restrict__ inR,
                                              const double *__restrict__ inBx,
                                              double *__restrict__ outFlux,
                                              int n_cells, double gamma) {
  int i = blockIdx.x * blockDim.x + threadIdx.x;
  if (i >= n_cells) return;

  double igm1 = 1.0 / (gamma - 1.0);
  double bxi = inBx[i];
  double bxsq = bxi * bxi;

  double dL = fmax(inL[i + 0 * n_cells], 1e-20), vxL = inL[i + 1 * n_cells], vyL = inL[i + 2 * n_cells], vzL = inL[i + 3 * n_cells];
  double pL = fmax(inL[i + 4 * n_cells], 1e-20), byL = inL[i + 5 * n_cells], bzL = inL[i + 6 * n_cells];
  double dR = fmax(inR[i + 0 * n_cells], 1e-20), vxR = inR[i + 1 * n_cells], vyR = inR[i + 2 * n_cells], vzR = inR[i + 3 * n_cells];
  double pR = fmax(inR[i + 4 * n_cells], 1e-20), byR = inR[i + 5 * n_cells], bzR = inR[i + 6 * n_cells];

  double pbl = 0.5 * (bxsq + byL * byL + bzL * bzL);
  double pbr = 0.5 * (bxsq + byR * byR + bzR * bzR);
  double gpl = gamma * pL, gpr = gamma * pR;
  double cfl = sqrt(0.5 * ((gpl + 2.0 * pbl) + sqrt(fmax((gpl + 2.0 * pbl) * (gpl + 2.0 * pbl) - 4.0 * gpl * bxsq, 0.0))) / dL);
  double cfr = sqrt(0.5 * ((gpr + 2.0 * pbr) + sqrt(fmax((gpr + 2.0 * pbr) * (gpr + 2.0 * pbr) - 4.0 * gpr * bxsq, 0.0))) / dR);

  double spd0 = fmin(vxL - cfl, vxR - cfr);
  double spd4 = fmax(vxL + cfl, vxR + cfr);

  Cons1D ul, ur, fl, fr;
  ul.d = dL; ul.mx = dL * vxL; ul.my = dL * vyL; ul.mz = dL * vzL;
  ul.e = pL * igm1 + 0.5 * dL * (vxL * vxL + vyL * vyL + vzL * vzL) + pbl;
  ul.by = byL; ul.bz = bzL;

  ur.d = dR; ur.mx = dR * vxR; ur.my = dR * vyR; ur.mz = dR * vzR;
  ur.e = pR * igm1 + 0.5 * dR * (vxR * vxR + vyR * vyR + vzR * vzR) + pbr;
  ur.by = byR; ur.bz = bzR;

  double ptl = pL + pbl, ptr = pR + pbr;
  fl.d = ul.mx; fl.mx = ul.mx * vxL + ptl - bxsq; fl.my = ul.my * vxL - bxi * byL; fl.mz = ul.mz * vxL - bxi * bzL;
  fl.e = vxL * (ul.e + ptl - bxsq) - bxi * (vyL * byL + vzL * bzL);
  fl.by = byL * vxL - bxi * vyL; fl.bz = bzL * vxL - bxi * vzL;

  fr.d = ur.mx; fr.mx = ur.mx * vxR + ptr - bxsq; fr.my = ur.my * vxR - bxi * byR; fr.mz = ur.mz * vxR - bxi * bzR;
  fr.e = vxR * (ur.e + ptr - bxsq) - bxi * (vyR * byR + vzR * bzR);
  fr.by = byR * vxR - bxi * vyR; fr.bz = bzR * vxR - bxi * vzR;

  double sdl = spd0 - vxL, sdr = spd4 - vxR;
  double spd2 = (sdr * ur.mx - sdl * ul.mx - ptr + ptl) / (sdr * ur.d - sdl * ul.d);
  double sdml = spd0 - spd2, sdmr = spd4 - spd2;
  double sdml_inv = 1.0 / sdml, sdmr_inv = 1.0 / sdmr;

  Cons1D ulst, urst;
  ulst.d = ul.d * sdl * sdml_inv;
  urst.d = ur.d * sdr * sdmr_inv;
  double sqrtdl = sqrt(ulst.d), sqrtdr = sqrt(urst.d);
  double spd1 = spd2 - fabs(bxi) / sqrtdl;
  double spd3 = spd2 + fabs(bxi) / sqrtdr;

  double ptst = ptl + ul.d * sdl * (sdl - sdml);
  ulst.mx = ulst.d * spd2;
  if (fabs(ul.d * sdl * sdml - bxsq) < SMALL_NUMBER * ptst) {
    ulst.my = ulst.d * vyL; ulst.mz = ulst.d * vzL; ulst.by = ul.by; ulst.bz = ul.bz;
  } else {
    double tmp = 1.0 / (ul.d * sdl * sdml - bxsq);
    double tv = bxi * (spd2 - vxL) * tmp;
    double tb = (ul.d * sdl * sdl - bxsq) * tmp;
    ulst.my = ulst.d * (vyL - ul.by * tv); ulst.mz = ulst.d * (vzL - ul.bz * tv);
    ulst.by = ul.by * tb; ulst.bz = ul.bz * tb;
  }
  double vbstl = (ulst.mx * bxi + ulst.my * ulst.by + ulst.mz * ulst.bz) / ulst.d;
  ulst.e = (sdl * ul.e - ptl * vxL + ptst * spd2 + bxi * (vxL * bxi + vyL * ul.by + vzL * ul.bz - vbstl)) * sdml_inv;

  urst.mx = urst.d * spd2;
  if (fabs(ur.d * sdr * sdmr - bxsq) < SMALL_NUMBER * ptst) {
    urst.my = urst.d * vyR; urst.mz = urst.d * vzR; urst.by = ur.by; urst.bz = ur.bz;
  } else {
    double tmp = 1.0 / (ur.d * sdr * sdmr - bxsq);
    double tv = bxi * (spd2 - vxR) * tmp;
    double tb = (ur.d * sdr * sdr - bxsq) * tmp;
    urst.my = urst.d * (vyR - ur.by * tv); urst.mz = urst.d * (vzR - ur.bz * tv);
    urst.by = ur.by * tb; urst.bz = ur.bz * tb;
  }
  double vbstr = (urst.mx * bxi + urst.my * urst.by + urst.mz * urst.bz) / urst.d;
  urst.e = (sdr * ur.e - ptr * vxR + ptst * spd2 + bxi * (vxR * bxi + vyR * ur.by + vzR * ur.bz - vbstr)) * sdmr_inv;

  Cons1D uldst, urdst;
  if (0.5 * bxsq < SMALL_NUMBER * ptst) {
    uldst = ulst; urdst = urst;
  } else {
    double invsumd = 1.0 / (sqrtdl + sqrtdr);
    double Bxsig = (bxi > 0.0) ? 1.0 : -1.0;
    uldst.d = ulst.d; urdst.d = urst.d;
    uldst.mx = ulst.mx; urdst.mx = urst.mx;
    double tmp = invsumd * (sqrtdl * (ulst.my / ulst.d) + sqrtdr * (urst.my / urst.d) + Bxsig * (urst.by - ulst.by));
    uldst.my = uldst.d * tmp; urdst.my = urdst.d * tmp;
    tmp = invsumd * (sqrtdl * (ulst.mz / ulst.d) + sqrtdr * (urst.mz / urst.d) + Bxsig * (urst.bz - ulst.bz));
    uldst.mz = uldst.d * tmp; urdst.mz = urdst.d * tmp;
    tmp = invsumd * (sqrtdl * urst.by + sqrtdr * ulst.by + Bxsig * sqrtdl * sqrtdr * ((urst.my / urst.d) - (ulst.my / ulst.d)));
    uldst.by = urdst.by = tmp;
    tmp = invsumd * (sqrtdl * urst.bz + sqrtdr * ulst.bz + Bxsig * sqrtdl * sqrtdr * ((urst.mz / urst.d) - (ulst.mz / ulst.d)));
    uldst.bz = urdst.bz = tmp;
    tmp = spd2 * bxi + (uldst.my * uldst.by + uldst.mz * uldst.bz) / uldst.d;
    uldst.e = ulst.e - sqrtdl * Bxsig * (vbstl - tmp);
    urdst.e = urst.e + sqrtdr * Bxsig * (vbstr - tmp);
  }

  uldst.d  = spd1 * (uldst.d  - ulst.d);  uldst.mx = spd1 * (uldst.mx - ulst.mx);
  uldst.my = spd1 * (uldst.my - ulst.my); uldst.mz = spd1 * (uldst.mz - ulst.mz);
  uldst.e  = spd1 * (uldst.e  - ulst.e);  uldst.by = spd1 * (uldst.by - ulst.by); uldst.bz = spd1 * (uldst.bz - ulst.bz);

  ulst.d  = spd0 * (ulst.d  - ul.d);  ulst.mx = spd0 * (ulst.mx - ul.mx);
  ulst.my = spd0 * (ulst.my - ul.my); ulst.mz = spd0 * (ulst.mz - ul.mz);
  ulst.e  = spd0 * (ulst.e  - ul.e);  ulst.by = spd0 * (ulst.by - ul.by); ulst.bz = spd0 * (ulst.bz - ul.bz);

  urdst.d  = spd3 * (urdst.d  - urst.d);  urdst.mx = spd3 * (urdst.mx - urst.mx);
  urdst.my = spd3 * (urdst.my - urst.my); urdst.mz = spd3 * (urdst.mz - urst.mz);
  urdst.e  = spd3 * (urdst.e  - urst.e);  urdst.by = spd3 * (urdst.by - urst.by); urdst.bz = spd3 * (urdst.bz - urst.bz);

  urst.d  = spd4 * (urst.d  - ur.d);  urst.mx = spd4 * (urst.mx - ur.mx);
  urst.my = spd4 * (urst.my - ur.my); urst.mz = spd4 * (urst.mz - ur.mz);
  urst.e  = spd4 * (urst.e  - ur.e);  urst.by = spd4 * (urst.by - ur.by); urst.bz = spd4 * (urst.bz - ur.bz);

  double fd, fmx, fmy, fmz, fe, fby, fbz;
  if (spd0 > 0.0) {
    fd = fl.d; fmx = fl.mx; fmy = fl.my; fmz = fl.mz; fe = fl.e; fby = fl.by; fbz = fl.bz;
  } else if (spd4 < 0.0) {
    fd = fr.d; fmx = fr.mx; fmy = fr.my; fmz = fr.mz; fe = fr.e; fby = fr.by; fbz = fr.bz;
  } else if (spd1 > 0.0) {
    fd = fl.d + ulst.d; fmx = fl.mx + ulst.mx; fmy = fl.my + ulst.my; fmz = fl.mz + ulst.mz;
    fe = fl.e + ulst.e; fby = fl.by + ulst.by; fbz = fl.bz + ulst.bz;
  } else if (spd3 < 0.0) {
    fd = fr.d + urst.d; fmx = fr.mx + urst.mx; fmy = fr.my + urst.my; fmz = fr.mz + urst.mz;
    fe = fr.e + urst.e; fby = fr.by + urst.by; fbz = fr.bz + urst.bz;
  } else if (spd2 > 0.0) {
    fd = fl.d + ulst.d + uldst.d; fmx = fl.mx + ulst.mx + uldst.mx; fmy = fl.my + ulst.my + uldst.my;
    fmz = fl.mz + ulst.mz + uldst.mz; fe = fl.e + ulst.e + uldst.e; fby = fl.by + ulst.by + uldst.by; fbz = fl.bz + ulst.bz + uldst.bz;
  } else if (spd2 < 0.0) {
    fd = fr.d + urst.d + urdst.d; fmx = fr.mx + urst.mx + urdst.mx; fmy = fr.my + urst.my + urdst.my;
    fmz = fr.mz + urst.mz + urdst.mz; fe = fr.e + urst.e + urdst.e; fby = fr.by + urst.by + urdst.by; fbz = fr.bz + urst.bz + urdst.bz;
  } else {
    fd  = 0.5 * ((fl.d  + ulst.d  + uldst.d)  + (fr.d  + urst.d  + urdst.d));
    fmx = 0.5 * ((fl.mx + ulst.mx + uldst.mx) + (fr.mx + urst.mx + urdst.mx));
    fmy = 0.5 * ((fl.my + ulst.my + uldst.my) + (fr.my + urst.my + urdst.my));
    fmz = 0.5 * ((fl.mz + ulst.mz + uldst.mz) + (fr.mz + urst.mz + urdst.mz));
    fe  = 0.5 * ((fl.e  + ulst.e  + uldst.e)  + (fr.e  + urst.e  + urdst.e));
    fby = 0.5 * ((fl.by + ulst.by + uldst.by) + (fr.by + urst.by + urdst.by));
    fbz = 0.5 * ((fl.bz + ulst.bz + uldst.bz) + (fr.bz + urst.bz + urdst.bz));
  }

  outFlux[i + 0 * n_cells] = fd;
  outFlux[i + 1 * n_cells] = fmx;
  outFlux[i + 2 * n_cells] = fmy;
  outFlux[i + 3 * n_cells] = fmz;
  outFlux[i + 4 * n_cells] = fe;
  outFlux[i + 5 * n_cells] = fby;
  outFlux[i + 6 * n_cells] = fbz;
}
