// Authentic open-source kernel from zjin-lcf/HeCBench (ANL ECP RSBench)
// Source: https://github.com/zjin-lcf/HeCBench/blob/master/src/rsbench-hip/simulation.cu
// Nuclear reactor multipole cross-section Faddeeva function fast_nuclear_W(Z).
#ifndef __HIP_SHIM__
#include <hip/hip_runtime.h>
#include <math.h>
#endif

struct RSComplex { double r, i; };
__device__ __forceinline__ RSComplex c_add(RSComplex A, RSComplex B) { return {A.r + B.r, A.i + B.i}; }
__device__ __forceinline__ RSComplex c_sub(RSComplex A, RSComplex B) { return {A.r - B.r, A.i - B.i}; }
__device__ __forceinline__ RSComplex c_mul(RSComplex A, RSComplex B) { return {A.r * B.r - A.i * B.i, A.r * B.i + A.i * B.r}; }
__device__ __forceinline__ RSComplex c_div(RSComplex A, RSComplex B) {
  double d = B.r * B.r + B.i * B.i;
  return {(A.r * B.r + A.i * B.i) / d, (A.i * B.r - A.r * B.i) / d};
}
__device__ __forceinline__ double c_abs(RSComplex A) { return sqrt(A.r * A.r + A.i * A.i); }
__device__ __forceinline__ RSComplex fast_cexp(RSComplex z) {
  double x = z.r, y = z.i;
  double t1 = 1.0 + x / 1024.0;
  t1 *= t1; t1 *= t1; t1 *= t1; t1 *= t1; t1 *= t1;
  t1 *= t1; t1 *= t1; t1 *= t1; t1 *= t1; t1 *= t1;
  return {t1 * cos(y), t1 * sin(y)};
}

extern "C" __global__ __attribute__((amdgpu_flat_work_group_size(1, 256))) void rsbench_faddeeva_kernel(const double *__restrict__ inR,
                                                   const double *__restrict__ inI,
                                                   double *__restrict__ outR,
                                                   double *__restrict__ outI,
                                                   int n) {
  int tid = blockIdx.x * blockDim.x + threadIdx.x;
  if (tid >= n) return;

  RSComplex Z = {inR[tid], inI[tid]};
  RSComplex W;
  if (c_abs(Z) < 6.0) {
    RSComplex prefactor = {0.0, 8.124330e+01};
    const double an[10] = {
      2.758402e-01, 2.245740e-01, 1.594149e-01, 9.866577e-02, 5.324414e-02,
      2.505215e-02, 1.027747e-02, 3.676164e-03, 1.146494e-03, 3.117570e-04
    };
    const double neg_1n[10] = {-1.0, 1.0, -1.0, 1.0, -1.0, 1.0, -1.0, 1.0, -1.0, 1.0};
    const double den[10] = {
      9.869604e+00, 3.947842e+01, 8.882644e+01, 1.579137e+02, 2.467401e+02,
      3.553058e+02, 4.836106e+02, 6.316547e+02, 7.994380e+02, 9.869604e+02
    };
    RSComplex t1 = {0.0, 12.0}, t2 = {12.0, 0.0}, ic = {0.0, 1.0}, one = {1.0, 0.0};
    RSComplex ez = fast_cexp(c_mul(t1, Z));
    W = c_div(c_mul(ic, c_sub(one, ez)), c_mul(t2, Z));
    RSComplex sum = {0.0, 0.0};
    RSComplex Z2 = c_mul(Z, Z);
    RSComplex t5 = {144.0, 0.0};
    RSComplex z2_144 = c_mul(t5, Z2);
    #pragma unroll
    for (int k = 0; k < 10; ++k) {
      RSComplex t3 = {neg_1n[k], 0.0};
      RSComplex top = c_sub(c_mul(t3, ez), one);
      RSComplex t4 = {den[k], 0.0};
      RSComplex bot = c_sub(t4, z2_144);
      RSComplex t6 = {an[k], 0.0};
      sum = c_add(sum, c_mul(t6, c_div(top, bot)));
    }
    W = c_add(W, c_mul(prefactor, c_mul(Z, sum)));
  } else {
    RSComplex a = {0.51242422475476846298, 0.0};
    RSComplex b = {0.27525512860841095090, 0.0};
    RSComplex c = {0.05176535879298782397, 0.0};
    RSComplex d = {2.72474487139158904910, 0.0};
    RSComplex ic = {0.0, 1.0};
    RSComplex Z2 = c_mul(Z, Z);
    W = c_mul(c_mul(Z, ic), c_add(c_div(a, c_sub(Z2, b)), c_div(c, c_sub(Z2, d))));
  }
  outR[tid] = W.r;
  outI[tid] = W.i;
}
