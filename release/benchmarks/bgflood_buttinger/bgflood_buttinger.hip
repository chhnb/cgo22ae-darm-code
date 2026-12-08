// SPDX-License-Identifier: GPL-3.0-only
// Self-contained HIP extraction of UpdateButtingerXGPU, UpdateButtingerYGPU,
// and HLLC solver from CyprienBosserelle/BG_Flood (GPL-3.0).
// Original author: Cyprien Bosserelle et al. (Block-Adaptive Shallow Water).
// Minimal POD parameter structs replace host-only std::vector/NetCDF fields
// while keeping kernel arithmetic and control flow verbatim.
// Third-party benchmark source kept under GPL-3.0; separate from compiler core.

#include <hip/hip_runtime.h>
#include <cmath>

static constexpr double BG_PI = 3.14159265358979323846;

struct BGParam {
  unsigned int halowidth;
  int spherical;
  double eps;
  double delta;
  double g;
  double CFL;
  double yo;
  double Radius;
};

template <class T>
struct BGBlockP {
  int* active;
  int* level;
  int* LeftBot;
  int* RightBot;
  int* TopLeft;
  int* BotLeft;
  T* yo;
};

template <class T>
struct BGEvolvingP {
  T* zs;
  T* h;
  T* u;
  T* v;
};

template <class T>
struct BGGradientsP {
  T* dhdx;
  T* dhdy;
  T* dzsdx;
  T* dzsdy;
  T* dudx;
  T* dudy;
  T* dvdx;
  T* dvdy;
};

template <class T>
struct BGFluxP {
  T* Fhu;
  T* Fqux;
  T* Su;
  T* Fqvx;
  T* Fhv;
  T* Fqvy;
  T* Sv;
  T* Fquy;
};

static __host__ __device__ __forceinline__ int memloc(
    int halowidth, int blkmemwidth, int i, int j, int ib) {
  return (i + halowidth) + (j + halowidth) * blkmemwidth + ib * (blkmemwidth * blkmemwidth);
}

template <class T>
static __host__ __device__ __forceinline__ T calcres(T dx, int level) {
  return level < 0 ? dx * (1 << (level < 0 ? -level : level)) : dx / (1 << level);
}

template <class T>
static __host__ __device__ __forceinline__ T calcCM(T Radius, T delta, T yo, int iy) {
  T y = yo + (iy + 0.5) * delta / Radius * T(180.0 / BG_PI);
  T phi = y * T(BG_PI / 180.0);
  T dphi = delta / (T(2.0 * Radius));
  T cm = (sin(phi + dphi) - sin(phi - dphi)) / (2.0 * dphi);
  return cm;
}

template <class T>
static __host__ __device__ __forceinline__ T calcFM(T Radius, T delta, T yo, T iy) {
  T dy = delta / Radius * T(180.0 / BG_PI);
  T y = yo + iy * dy;
  T phi = y * T(BG_PI / 180.0);
  T fmu = cos(phi);
  return fmu;
}

template <class T>
static __host__ __device__ T hllc(
    T g, T delta, T epsi, T CFL, T cm, T fm, T hm, T hp, T um, T up, T& fh, T& fq) {
  T cp, cmo, dt, ustar, cstar, SL, SR, fhm, fum, fhp, fup, dlt;
  cmo = sqrt(g * hm);
  cp = sqrt(g * hp);
  ustar = (um + up) / T(2.) + cmo - cp;
  cstar = (cmo + cp) / T(2.) + (um - up) / T(4.);
  SL = hm == T(0.) ? up - T(2.) * cp : fmin(um - cmo, ustar - cstar);
  SR = hp == T(0.) ? um + T(2.) * cmo : fmax(up + cp, ustar + cstar);

  if (T(0.) <= SL) {
    fh = um * hm;
    fq = hm * (um * um + g * hm / T(2.));
  } else if (T(0.) >= SR) {
    fh = up * hp;
    fq = hp * (up * up + g * hp / T(2.));
  } else {
    fhm = um * hm;
    fum = hm * (um * um + g * hm / T(2.));
    fhp = up * hp;
    fup = hp * (up * up + g * hp / T(2.));
    fh = (SR * fhm - SL * fhp + SL * SR * (hp - hm)) / (SR - SL);
    fq = (SR * fum - SL * fup + SL * SR * (hp * up - hm * um)) / (SR - SL);
  }

  double a = fmax(fabs((double)SL), fabs((double)SR));
  if (a > epsi) {
    dlt = delta * cm / fm;
    dt = CFL * dlt / T(a);
  } else {
    dt = T(1.0) / epsi;
  }
  return dt;
}

template <class T>
static __device__ __forceinline__ void UpdateButtingerXImpl(
    BGParam XParam, BGBlockP<T> XBlock, BGEvolvingP<T> XEv,
    BGGradientsP<T> XGrad, BGFluxP<T> XFlux, T* dtmax, T* zb) {
  unsigned int halowidth = XParam.halowidth;
  unsigned int blkmemwidth = blockDim.y + halowidth * 2;
  int ix = threadIdx.x;
  int iy = threadIdx.y;
  unsigned int ibl = blockIdx.x;
  unsigned int ib = XBlock.active[ibl];

  int lev = XBlock.level[ib];
  int RB = XBlock.RightBot[ib];
  int levRB = XBlock.level[RB];
  int LBRB = XBlock.LeftBot[RB];

  int LB = XBlock.LeftBot[ib];
  int levLB = XBlock.level[LB];
  int RBLB = XBlock.RightBot[LB];

  T epsi = nextafter(T(1.0), T(2.0)) - T(1.0);
  T eps = T(XParam.eps) + epsi;
  T delta = calcres(T(XParam.delta), lev);
  T g = T(XParam.g);
  T CFL = T(XParam.CFL);

  int i = memloc(halowidth, blkmemwidth, ix, iy, ib);
  int ileft = memloc(halowidth, blkmemwidth, ix - 1, iy, ib);

  T ybo = T(XParam.yo + XBlock.yo[ib]);
  T cm = XParam.spherical ? calcCM(T(XParam.Radius), delta, ybo, iy) : T(1.0);
  T fmu = T(1.0);

  T hi = XEv.h[i];
  T hn = XEv.h[ileft];

  if (hi > eps || hn > eps) {
    T dx, zi, zn, hr, hl, etar, etal, zr, zl, zA, zCN, hCNr, hCNl;
    T ui, vi, uli, vli, dhdxi, dhdxil, dudxi, dudxil, dvdxi, dvdxil;

    T ga = g * T(0.5);
    dx = delta * T(0.5);
    zi = zb[i];
    zn = zb[ileft];

    ui = XEv.u[i];
    vi = XEv.v[i];
    uli = XEv.u[ileft];
    vli = XEv.v[ileft];

    dhdxi = XGrad.dhdx[i];
    dhdxil = XGrad.dhdx[ileft];
    dudxi = XGrad.dudx[i];
    dudxil = XGrad.dudx[ileft];
    dvdxi = XGrad.dvdx[i];
    dvdxil = XGrad.dvdx[ileft];

    hr = hi - dx * dhdxi;
    hl = hn + dx * dhdxil;
    etar = XEv.zs[i] - dx * XGrad.dzsdx[i];
    etal = XEv.zs[ileft] + dx * XGrad.dzsdx[ileft];

    zr = etar - hr;
    zl = etal - hl;
    zA = fmax(zr, zl);
    zCN = fmin(zA, fmin(etal, etar));
    hCNr = fmax(T(0.0), fmin(etar - zCN, hr));
    hCNl = fmax(T(0.0), fmin(etal - zCN, hl));

    T ul, ur, vl, vr, sl, sr;
    if (hi > eps) {
      ur = ui - (1. + dx * dhdxi / hi) * dx * dudxi;
      vr = vi - (1. + dx * dhdxi / hi) * dx * dvdxi;
    } else {
      ur = ui - dx * dudxi;
      vr = vi - dx * dvdxi;
    }
    if (hn > eps) {
      ul = uli + (1. - dx * dhdxil / hn) * dx * dudxil;
      vl = vli + (1. - dx * dhdxil / hn) * dx * dvdxil;
    } else {
      ul = uli + dx * dudxil;
      vl = vli + dx * dvdxil;
    }

    T fh, fu, fv, dt;
    dt = hllc(g, delta, epsi, CFL, cm, fmu, hCNl, hCNr, ul, ur, fh, fu);
    if (dt < dtmax[i]) {
      dtmax[i] = dt;
    }
    fv = (fh > 0. ? vl : vr) * fh;

    if ((ix == (int)blockDim.y) && levRB < lev) {
      int jj = LBRB == (int)ib ? (int)floor(iy * (T)0.5) : (int)floor(iy * (T)0.5) + blockDim.y / 2;
      int iright = memloc(halowidth, blkmemwidth, 0, jj, RB);
      hi = XEv.h[iright];
      zi = zb[iright];
    }
    if ((ix == 0) && levLB < lev) {
      int jj = RBLB == (int)ib ? (int)floor(iy * (T)0.5) : (int)floor(iy * (T)0.5) + blockDim.y / 2;
      int ilc = memloc(halowidth, blkmemwidth, blockDim.y - 1, jj, LB);
      hn = XEv.h[ilc];
      zn = zb[ilc];
    }

    sl = ga * (hi + hCNr) * (zi - zCN);
    sr = ga * (hCNl + hn) * (zn - zCN);

    XFlux.Fhu[i] = fmu * fh;
    XFlux.Fqux[i] = fmu * (fu - sl);
    XFlux.Su[i] = fmu * (fu - sr);
    XFlux.Fqvx[i] = fmu * fv;
  } else {
    dtmax[i] = T(1.0) / epsi;
    XFlux.Fhu[i] = T(0.0);
    XFlux.Fqux[i] = T(0.0);
    XFlux.Su[i] = T(0.0);
    XFlux.Fqvx[i] = T(0.0);
  }
}

template <class T>
static __device__ __forceinline__ void UpdateButtingerYImpl(
    BGParam XParam, BGBlockP<T> XBlock, BGEvolvingP<T> XEv,
    BGGradientsP<T> XGrad, BGFluxP<T> XFlux, T* dtmax, T* zb) {
  unsigned int halowidth = XParam.halowidth;
  unsigned int blkmemwidth = blockDim.x + halowidth * 2;
  int ix = threadIdx.x;
  int iy = threadIdx.y;
  unsigned int ibl = blockIdx.x;
  unsigned int ib = XBlock.active[ibl];

  int lev = XBlock.level[ib];
  int TL = XBlock.TopLeft[ib];
  int levTL = XBlock.level[TL];
  int BLTL = XBlock.BotLeft[TL];

  int BL = XBlock.BotLeft[ib];
  int levBL = XBlock.level[BL];
  int TLBL = XBlock.TopLeft[BL];

  T epsi = nextafter(T(1.0), T(2.0)) - T(1.0);
  T eps = T(XParam.eps) + epsi;
  T delta = calcres(T(XParam.delta), lev);
  T g = T(XParam.g);
  T CFL = T(XParam.CFL);

  int i = memloc(halowidth, blkmemwidth, ix, iy, ib);
  int ibot = memloc(halowidth, blkmemwidth, ix, iy - 1, ib);

  T ybo = T(XParam.yo + XBlock.yo[ib]);
  T cm = XParam.spherical ? calcCM(T(XParam.Radius), delta, ybo, iy) : T(1.0);
  T fmv = XParam.spherical ? calcFM(T(XParam.Radius), delta, ybo, T(iy)) : T(1.0);

  T hi = XEv.h[i];
  T hn = XEv.h[ibot];

  if (hi > eps || hn > eps) {
    T dx, zi, zn, hr, hl, etar, etal, zr, zl, zA, zCN, hCNr, hCNl;
    T ui, vi, uli, vli, dhdyi, dhdyil, dudyi, dudyil, dvdyi, dvdyil;

    T ga = g * T(0.5);
    dx = delta * T(0.5);
    zi = zb[i];
    zn = zb[ibot];

    ui = XEv.u[i];
    vi = XEv.v[i];
    uli = XEv.u[ibot];
    vli = XEv.v[ibot];

    dhdyi = XGrad.dhdy[i];
    dhdyil = XGrad.dhdy[ibot];
    dudyi = XGrad.dudy[i];
    dudyil = XGrad.dudy[ibot];
    dvdyi = XGrad.dvdy[i];
    dvdyil = XGrad.dvdy[ibot];

    hr = hi - dx * dhdyi;
    hl = hn + dx * dhdyil;
    etar = XEv.zs[i] - dx * XGrad.dzsdy[i];
    etal = XEv.zs[ibot] + dx * XGrad.dzsdy[ibot];

    zr = etar - hr;
    zl = etal - hl;
    zA = fmax(zr, zl);
    zCN = fmin(zA, fmin(etal, etar));
    hCNr = fmax(T(0.0), fmin(etar - zCN, hr));
    hCNl = fmax(T(0.0), fmin(etal - zCN, hl));

    T ul, ur, vl, vr, sl, sr;
    if (hi > eps) {
      ur = ui - (1. + dx * dhdyi / hi) * dx * dudyi;
      vr = vi - (1. + dx * dhdyi / hi) * dx * dvdyi;
    } else {
      ur = ui - dx * dudyi;
      vr = vi - dx * dvdyi;
    }
    if (hn > eps) {
      ul = uli + (1. - dx * dhdyil / hn) * dx * dudyil;
      vl = vli + (1. - dx * dhdyil / hn) * dx * dvdyil;
    } else {
      ul = uli + dx * dudyil;
      vl = vli + dx * dvdyil;
    }

    T fh, fu, fv, dt;
    dt = hllc(g, delta, epsi, CFL, cm, fmv, hCNl, hCNr, vl, vr, fh, fu);
    if (dt < dtmax[i]) {
      dtmax[i] = dt;
    }
    fv = (fh > 0. ? ul : ur) * fh;

    if ((iy == (int)blockDim.x) && levTL < lev) {
      int jj = BLTL == (int)ib ? (int)floor(ix * (T)0.5) : (int)floor(ix * (T)0.5) + blockDim.x / 2;
      int itop = memloc(halowidth, blkmemwidth, jj, 0, TL);
      hi = XEv.h[itop];
      zi = zb[itop];
    }
    if ((iy == 0) && levBL < lev) {
      int jj = TLBL == (int)ib ? (int)floor(ix * (T)0.5) : (int)floor(ix * (T)0.5) + blockDim.x / 2;
      int ibc = memloc(halowidth, blkmemwidth, jj, blockDim.x - 1, BL);
      hn = XEv.h[ibc];
      zn = zb[ibc];
    }

    sl = ga * (hi + hCNr) * (zi - zCN);
    sr = ga * (hCNl + hn) * (zn - zCN);

    XFlux.Fhv[i] = fmv * fh;
    XFlux.Fqvy[i] = fmv * (fu - sl);
    XFlux.Sv[i] = fmv * (fu - sr);
    XFlux.Fquy[i] = fmv * fv;
  } else {
    dtmax[i] = T(1.0) / epsi;
    XFlux.Fhv[i] = T(0.0);
    XFlux.Fqvy[i] = T(0.0);
    XFlux.Sv[i] = T(0.0);
    XFlux.Fquy[i] = T(0.0);
  }
}

extern "C" __global__ void bgflood_buttinger_y_f32(
    BGParam XParam, BGBlockP<float> XBlock, BGEvolvingP<float> XEv,
    BGGradientsP<float> XGrad, BGFluxP<float> XFlux, float* dtmax, float* zb) {
  UpdateButtingerYImpl<float>(XParam, XBlock, XEv, XGrad, XFlux, dtmax, zb);
}

extern "C" __global__ void bgflood_buttinger_x_f64(
    BGParam XParam, BGBlockP<double> XBlock, BGEvolvingP<double> XEv,
    BGGradientsP<double> XGrad, BGFluxP<double> XFlux, double* dtmax, double* zb) {
  UpdateButtingerXImpl<double>(XParam, XBlock, XEv, XGrad, XFlux, dtmax, zb);
}
