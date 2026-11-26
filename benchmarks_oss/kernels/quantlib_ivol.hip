// Authentic open-source kernel from lballabio/QuantLib
// Source: https://github.com/lballabio/QuantLib/blob/master/ql/pricingengines/blackformula.cpp
// Stefanica & Radoicic (2017) closed-form Black-76 implied volatility approximation.
#ifndef __HIP_SHIM__
#include <hip/hip_runtime.h>
#include <math.h>
#endif

static constexpr double QL_M_PI_2 = 1.57079632679489661923;
static constexpr double QL_M_1_PI = 0.31830988618379067154;
static constexpr double QL_M_2_PI = 0.63661977236758134308;

__device__ __forceinline__ double ql_sq(double x) { return x * x; }
__device__ __forceinline__ double ql_Af(double x) {
  double sgn = (x > 0.0) ? 1.0 : ((x < 0.0) ? -1.0 : 0.0);
  return 0.5 * (1.0 + sgn * sqrt(fmax(0.0, 1.0 - exp(-QL_M_2_PI * x * x))));
}
__device__ __forceinline__ double ql_sqrtDiff(double g, double yy) {
  return isfinite(g) ? (sqrt(fmax(0.0, g + yy)) - sqrt(fmax(0.0, g - yy))) : 0.0;
}

extern "C" __global__ void quantlib_ivol_kernel(const double *__restrict__ inK,
                                                const double *__restrict__ inF,
                                                const double *__restrict__ inPrice,
                                                const double *__restrict__ inDf,
                                                const int *__restrict__ inIsCall,
                                                double *__restrict__ outIvol,
                                                int n) {
  int tid = blockIdx.x * blockDim.x + threadIdx.x;
  if (tid >= n) return;

  double K = inK[tid];
  double F = inF[tid];
  double marketValue = inPrice[tid];
  double df = inDf[tid];
  int isCall = inIsCall[tid];

  double ey = F / K;
  double ey2 = ey * ey;
  double y = log(ey);
  double alpha = marketValue / (K * df);
  double R = 2.0 * alpha + (isCall ? (-ey + 1.0) : (ey - 1.0));
  double R2 = R * R;

  double a = exp((1.0 - QL_M_2_PI) * y);
  double A = ql_sq(a - 1.0 / a);
  double B = 2.0 * K / F * (a + 1.0 / a) * R2 - 8.0 * sinh(y) * sinh((1.0 - QL_M_2_PI) * y);
  double C = fmax(0.0, (R2 - ql_sq(ey - 1.0)) * (ql_sq(ey + 1.0) - R2) / ey2);

  double D = sqrt(fmax(0.0, B * B + 4.0 * A * C));
  double beta = 2.0 * C / (B + D);
  double gamma;
  if (beta < 0.5) {
    gamma = -QL_M_PI_2 * log(fmax(beta, 1e-300));
  } else {
    double s = sinh(QL_M_1_PI * y);
    double E = ql_sq(K / F * R2 - 4.0 * sinh((1.0 - QL_M_1_PI) * y) * s) + 16.0 * s * s;
    double num = (B >= 2.0 * C) ? (B - 2.0 * C + D) : (4.0 * C * E / (D + 2.0 * C - B));
    gamma = -QL_M_PI_2 * log1p(-num / (B + D));
  }

  double res;
  if (y >= 0.0) {
    double M0 = K * df * (isCall ? (ey * ql_Af(sqrt(2.0 * y)) - 0.5)
                                 : (0.5 - ey * ql_Af(-sqrt(2.0 * y))));
    if (marketValue <= M0)
      res = ql_sqrtDiff(gamma, y);
    else
      res = sqrt(fmax(0.0, gamma + y)) + sqrt(fmax(0.0, gamma - y));
  } else {
    double M0 = K * df * (isCall ? (0.5 * ey - ql_Af(-sqrt(-2.0 * y)))
                                 : (ql_Af(sqrt(-2.0 * y)) - 0.5 * ey));
    if (marketValue <= M0)
      res = ql_sqrtDiff(gamma, -y);
    else
      res = sqrt(fmax(0.0, gamma + y)) + sqrt(fmax(0.0, gamma - y));
  }
  outIvol[tid] = res;
}
