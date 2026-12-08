#pragma once

#define __global__ __attribute__((global))
#define __device__ __attribute__((device))
#define __host__ __attribute__((host))
#define __shared__ __attribute__((shared))
#define __constant__ __attribute__((constant))
#define __noinline__ __attribute__((noinline))
#define __forceinline__ __attribute__((always_inline)) inline
#define __restrict__ __restrict
#define __launch_bounds__(...)

typedef signed char int8_t;
typedef unsigned char uint8_t;
typedef short int16_t;
typedef unsigned short uint16_t;
typedef int int32_t;
typedef unsigned int uint32_t;
typedef long int64_t;
typedef unsigned long uint64_t;
typedef unsigned long size_t;
typedef unsigned char uchar;
typedef unsigned short ushort;
typedef unsigned int uint;

struct dim3 {
  unsigned int x, y, z;
  __device__ __host__ constexpr dim3(unsigned int x = 1, unsigned int y = 1,
                                     unsigned int z = 1)
      : x(x), y(y), z(z) {}
};

// Standard CUDA/HIP vector types
struct __attribute__((aligned(8))) float2 { float x, y; };
struct float3 { float x, y, z; };
struct __attribute__((aligned(16))) float4 { float x, y, z, w; };
struct __attribute__((aligned(16))) double2 { double x, y; };
struct double3 { double x, y, z; };
struct __attribute__((aligned(16))) double4 { double x, y, z, w; };
struct __attribute__((aligned(8))) int2 { int x, y; };
struct int3 { int x, y, z; };
struct __attribute__((aligned(16))) int4 { int x, y, z, w; };
struct __attribute__((aligned(8))) uint2 { unsigned int x, y; };
struct uint3 { unsigned int x, y, z; };
struct __attribute__((aligned(16))) uint4 { unsigned int x, y, z, w; };
struct __attribute__((aligned(4))) uchar4 { unsigned char x, y, z, w; };

static __device__ inline float2 make_float2(float x, float y) { return {x, y}; }
static __device__ inline float3 make_float3(float x, float y, float z) { return {x, y, z}; }
static __device__ inline float4 make_float4(float x, float y, float z, float w) { return {x, y, z, w}; }
static __device__ inline double2 make_double2(double x, double y) { return {x, y}; }
static __device__ inline double3 make_double3(double x, double y, double z) { return {x, y, z}; }
static __device__ inline double4 make_double4(double x, double y, double z, double w) { return {x, y, z, w}; }
static __device__ inline int2 make_int2(int x, int y) { return {x, y}; }
static __device__ inline int3 make_int3(int x, int y, int z) { return {x, y, z}; }
static __device__ inline int4 make_int4(int x, int y, int z, int w) { return {x, y, z, w}; }
static __device__ inline uchar4 make_uchar4(unsigned char x, unsigned char y, unsigned char z, unsigned char w) { return {x, y, z, w}; }

// ROCm 6.3.3 Code Object V5 implicitarg_ptr layout:
// offset 0,4,8 (u32): gridDim.x, y, z
// offset 12,14,16 (u16): blockDim.x, y, z
static __device__ inline unsigned int __get_block_dim(int idx) {
  const __attribute__((address_space(4))) unsigned short *p =
      (const __attribute__((address_space(4))) unsigned short *)
          __builtin_amdgcn_implicitarg_ptr();
  return p[6 + idx];
}
static __device__ inline unsigned int __get_grid_dim(int idx) {
  const __attribute__((address_space(4))) unsigned int *p =
      (const __attribute__((address_space(4))) unsigned int *)
          __builtin_amdgcn_implicitarg_ptr();
  return p[idx];
}

struct __threadIdx_t {
  __device__ unsigned int get_x() const { return __builtin_amdgcn_workitem_id_x(); }
  __device__ unsigned int get_y() const { return __builtin_amdgcn_workitem_id_y(); }
  __device__ unsigned int get_z() const { return __builtin_amdgcn_workitem_id_z(); }
  __declspec(property(get = get_x)) unsigned int x;
  __declspec(property(get = get_y)) unsigned int y;
  __declspec(property(get = get_z)) unsigned int z;
};
struct __blockIdx_t {
  __device__ unsigned int get_x() const { return __builtin_amdgcn_workgroup_id_x(); }
  __device__ unsigned int get_y() const { return __builtin_amdgcn_workgroup_id_y(); }
  __device__ unsigned int get_z() const { return __builtin_amdgcn_workgroup_id_z(); }
  __declspec(property(get = get_x)) unsigned int x;
  __declspec(property(get = get_y)) unsigned int y;
  __declspec(property(get = get_z)) unsigned int z;
};
struct __blockDim_t {
  __device__ unsigned int get_x() const { return __get_block_dim(0); }
  __device__ unsigned int get_y() const { return __get_block_dim(1); }
  __device__ unsigned int get_z() const { return __get_block_dim(2); }
  __declspec(property(get = get_x)) unsigned int x;
  __declspec(property(get = get_y)) unsigned int y;
  __declspec(property(get = get_z)) unsigned int z;
};
struct __gridDim_t {
  __device__ unsigned int get_x() const { return __get_grid_dim(0); }
  __device__ unsigned int get_y() const { return __get_grid_dim(1); }
  __device__ unsigned int get_z() const { return __get_grid_dim(2); }
  __declspec(property(get = get_x)) unsigned int x;
  __declspec(property(get = get_y)) unsigned int y;
  __declspec(property(get = get_z)) unsigned int z;
};

static constexpr __threadIdx_t threadIdx{};
static constexpr __blockIdx_t blockIdx{};
static constexpr __blockDim_t blockDim{};
static constexpr __gridDim_t gridDim{};

#define hipThreadIdx_x (threadIdx.x)
#define hipThreadIdx_y (threadIdx.y)
#define hipThreadIdx_z (threadIdx.z)
#define hipBlockIdx_x (blockIdx.x)
#define hipBlockIdx_y (blockIdx.y)
#define hipBlockIdx_z (blockIdx.z)
#define hipBlockDim_x (blockDim.x)
#define hipBlockDim_y (blockDim.y)
#define hipBlockDim_z (blockDim.z)
#define hipGridDim_x (gridDim.x)
#define hipGridDim_y (gridDim.y)
#define hipGridDim_z (gridDim.z)

#define warpSize 64
#define assert(x) ((void)0)
#define memcpy __builtin_memcpy
#define memset __builtin_memset
#ifndef UINT32_C
#define UINT32_C(x) (x##u)
#endif
#ifndef INT32_C
#define INT32_C(x) (x)
#endif
#ifndef FLT_MIN
#define FLT_MIN 1.17549435e-38f
#endif
#ifndef FLT_MAX
#define FLT_MAX 3.40282347e+38f
#endif
#ifndef DBL_MIN
#define DBL_MIN 2.2250738585072014e-308
#endif
#ifndef DBL_MAX
#define DBL_MAX 1.7976931348623157e+308
#endif

static __device__ inline void __syncthreads() {
  __atomic_thread_fence(__ATOMIC_RELEASE);
  __builtin_amdgcn_s_barrier();
  __atomic_thread_fence(__ATOMIC_ACQUIRE);
}

// Common pure LLVM math intrinsics (safe, no external ocml dependency)
static __host__ __device__ inline float fabsf(float x) { return __builtin_fabsf(x); }
static __host__ __device__ inline double fabs(double x) { return __builtin_fabs(x); }
static __host__ __device__ inline float sqrtf(float x) { return __builtin_sqrtf(x); }
static __host__ __device__ inline double sqrt(double x) { return __builtin_sqrt(x); }
static __host__ __device__ inline float rsqrtf(float x) { return 1.0f / __builtin_sqrtf(x); }
static __host__ __device__ inline double rsqrt(double x) { return 1.0 / __builtin_sqrt(x); }
static __host__ __device__ inline float floorf(float x) { return __builtin_floorf(x); }
static __host__ __device__ inline double floor(double x) { return __builtin_floor(x); }
static __host__ __device__ inline float ceilf(float x) { return __builtin_ceilf(x); }
static __host__ __device__ inline double ceil(double x) { return __builtin_ceil(x); }
static __host__ __device__ inline float truncf(float x) { return __builtin_truncf(x); }
static __host__ __device__ inline double trunc(double x) { return __builtin_trunc(x); }
static __host__ __device__ inline float roundf(float x) { return __builtin_roundf(x); }
static __host__ __device__ inline double round(double x) { return __builtin_round(x); }
static __host__ __device__ inline float rintf(float x) { return __builtin_rintf(x); }
static __host__ __device__ inline float fminf(float a, float b) { return __builtin_fminf(a, b); }
static __host__ __device__ inline float fmaxf(float a, float b) { return __builtin_fmaxf(a, b); }
static __host__ __device__ inline double fmin(double a, double b) { return __builtin_fmin(a, b); }
static __host__ __device__ inline double fmax(double a, double b) { return __builtin_fmax(a, b); }
static __host__ __device__ inline float fmaf(float a, float b, float c) { return __builtin_fmaf(a, b, c); }
static __host__ __device__ inline double fma(double a, double b, double c) { return __builtin_fma(a, b, c); }
static __host__ __device__ inline float copysignf(float a, float b) { return __builtin_copysignf(a, b); }
static __device__ inline float exp2f(float x) { return __builtin_exp2f(x); }
static __device__ inline double exp2(double x) { return (double)__builtin_exp2f((float)x); }
static __device__ inline float expf(float x) { return __builtin_exp2f(x * 1.4426950408889634f); }
static __device__ inline double exp(double x) { return (double)__builtin_exp2f((float)(x * 1.4426950408889634074)); }
static __device__ inline float log2f(float x) { return __builtin_log2f(x); }
static __device__ inline double log2(double x) { return (double)__builtin_log2f((float)x); }
static __device__ inline float logf(float x) { return __builtin_log2f(x) * 0.6931471805599453f; }
static __device__ inline double log(double x) { return (double)(__builtin_log2f((float)x) * 0.6931471805599453f); }
static __device__ inline float sinf(float x) { return __builtin_amdgcn_sinf(x * 0.15915494309189535f); }
static __device__ inline float cosf(float x) { return __builtin_amdgcn_cosf(x * 0.15915494309189535f); }
static __device__ inline double sin(double x) { return (double)__builtin_amdgcn_sinf((float)(x * 0.15915494309189535)); }
static __device__ inline double cos(double x) { return (double)__builtin_amdgcn_cosf((float)(x * 0.15915494309189535)); }
static __device__ inline float tanf(float x) { return sinf(x) / cosf(x); }
static __device__ inline float atanf(float x) {
  // Fast minimax atan(x) approximation (for standalone device IR lowering)
  float ax = fabsf(x);
  float z = (ax > 1.0f) ? (1.0f / ax) : ax;
  float z2 = z * z;
  float r = z * (0.9998660f + z2 * (-0.3302995f + z2 * (0.1801410f - 0.0851330f * z2)));
  if (ax > 1.0f) r = 1.57079632679f - r;
  return (x < 0.0f) ? -r : r;
}
static __device__ inline float atan2f(float y, float x) {
  if (x > 0.0f) return atanf(y / x);
  if (x < 0.0f) return atanf(y / x) + (y >= 0.0f ? 3.14159265359f : -3.14159265359f);
  return (y > 0.0f) ? 1.57079632679f : ((y < 0.0f) ? -1.57079632679f : 0.0f);
}
static __device__ inline double atan(double x) { return (double)atanf((float)x); }
static __device__ inline double atan2(double y, double x) { return (double)atan2f((float)y, (float)x); }
static __device__ inline double tan(double x) { return sin(x) / cos(x); }
static __device__ inline float acosf(float x) {
  float ax = fminf(fabsf(x), 1.0f);
  float r = sqrtf(1.0f - ax) * (1.5707288f + ax * (-0.2121144f + ax * (0.0742610f - 0.0187293f * ax)));
  return (x < 0.0f) ? (3.14159265359f - r) : r;
}
static __device__ inline double acos(double x) { return (double)acosf((float)x); }
static __device__ inline float asinf(float x) { return 1.57079632679f - acosf(x); }
static __device__ inline double asin(double x) { return (double)asinf((float)x); }
static __device__ inline unsigned char convert_uchar_sat(float x) {
  float c = fminf(fmaxf(x, 0.0f), 255.0f);
  return (unsigned char)c;
}
static __device__ inline unsigned char convert_uchar_sat(int x) {
  return (unsigned char)(x < 0 ? 0 : (x > 255 ? 255 : x));
}
static __device__ inline float powf(float a, float b) { return __builtin_exp2f(b * __builtin_log2f(a)); }
static __device__ inline double pow(double a, double b) { return (double)__builtin_exp2f((float)(b * (double)__builtin_log2f((float)a))); }
static __device__ inline float __saturatef(float x) { return fminf(fmaxf(x, 0.0f), 1.0f); }
static __device__ inline float __int_as_float(int x) { union { int i; float f; } u; u.i = x; return u.f; }
static __device__ inline int __float_as_int(float x) { union { int i; float f; } u; u.f = x; return u.i; }
static __device__ inline float __uint_as_float(unsigned int x) { union { unsigned int i; float f; } u; u.i = x; return u.f; }
static __device__ inline unsigned int __float_as_uint(float x) { union { unsigned int i; float f; } u; u.f = x; return u.i; }
static __device__ inline int __clz(int x) { return x == 0 ? 32 : __builtin_clz((unsigned int)x); }
static __device__ inline int __popc(unsigned int x) { return __builtin_popcount(x); }
static __device__ inline int abs(int x) { return x < 0 ? -x : x; }
static __device__ inline int min(int a, int b) { return a < b ? a : b; }
static __device__ inline int max(int a, int b) { return a > b ? a : b; }
static __device__ inline unsigned int min(unsigned int a, unsigned int b) { return a < b ? a : b; }
static __device__ inline unsigned int max(unsigned int a, unsigned int b) { return a > b ? a : b; }
static __device__ inline float min(float a, float b) { return fminf(a, b); }
static __device__ inline float max(float a, float b) { return fmaxf(a, b); }

// Atomics
static __device__ inline int atomicAdd(int *addr, int val) {
  return __atomic_fetch_add(addr, val, __ATOMIC_RELAXED);
}
static __device__ inline unsigned int atomicAdd(unsigned int *addr, unsigned int val) {
  return __atomic_fetch_add(addr, val, __ATOMIC_RELAXED);
}
static __device__ inline unsigned int atomicCAS(unsigned int *addr, unsigned int cmp, unsigned int val) {
  __atomic_compare_exchange_n(addr, &cmp, val, false, __ATOMIC_RELAXED, __ATOMIC_RELAXED);
  return cmp;
}
static __device__ inline float atomicAdd(float *addr, float val) {
  unsigned int *uaddr = (unsigned int *)addr;
  unsigned int old = *uaddr, assumed;
  do {
    assumed = old;
    union { unsigned int u; float f; } c, n;
    c.u = assumed;
    n.f = c.f + val;
    old = atomicCAS(uaddr, assumed, n.u);
  } while (assumed != old);
  union { unsigned int u; float f; } res;
  res.u = old;
  return res.f;
}

static __device__ inline int atomicMax(int *addr, int val) {
  return __atomic_fetch_max(addr, val, __ATOMIC_RELAXED);
}
static __device__ inline int atomicMin(int *addr, int val) {
  return __atomic_fetch_min(addr, val, __ATOMIC_RELAXED);
}

// Warp-level primitives (convergent AMDGPU wave64)
static __device__ inline unsigned int __lane_id() {
  return __builtin_amdgcn_mbcnt_hi(~0u, __builtin_amdgcn_mbcnt_lo(~0u, 0u));
}
static __device__ inline int __shfl(int var, int srcLane, int width = 64) {
  unsigned int self = __lane_id();
  unsigned int idx = (self & ~(unsigned int)(width - 1)) | ((unsigned int)srcLane & (unsigned int)(width - 1));
  return __builtin_amdgcn_ds_bpermute(idx << 2, var);
}
static __device__ inline float __shfl(float var, int srcLane, int width = 64) {
  union { float f; int i; } u;
  u.f = var;
  u.i = __shfl(u.i, srcLane, width);
  return u.f;
}
static __device__ inline int __shfl_xor(int var, int laneMask, int width = 64) {
  unsigned int self = __lane_id();
  unsigned int idx = self ^ (unsigned int)laneMask;
  idx = (idx >= ((self + width) & ~(width - 1))) ? self : idx;
  return __builtin_amdgcn_ds_bpermute(idx << 2, var);
}
static __device__ inline float __shfl_xor(float var, int laneMask, int width = 64) {
  union { float f; int i; } u;
  u.f = var;
  u.i = __shfl_xor(u.i, laneMask, width);
  return u.f;
}
static __device__ inline int __shfl_down(int var, unsigned int delta, int width = 64) {
  unsigned int self = __lane_id();
  unsigned int idx = self + delta;
  idx = ((self & (width - 1)) + delta >= (unsigned int)width) ? self : idx;
  return __builtin_amdgcn_ds_bpermute(idx << 2, var);
}
static __device__ inline float __shfl_down(float var, unsigned int delta, int width = 64) {
  union { float f; int i; } u;
  u.f = var;
  u.i = __shfl_down(u.i, delta, width);
  return u.f;
}
static __device__ inline uint64_t __ballot(int pred) {
  return __builtin_amdgcn_uicmp(pred != 0, 0, 33);
}
