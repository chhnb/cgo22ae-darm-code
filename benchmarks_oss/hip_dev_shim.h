#pragma once
#define __HIP_SHIM__ 1
#define __global__ __attribute__((global))
#define __device__ __attribute__((device))
#define __host__ __attribute__((host))
#define __shared__ __attribute__((shared))
#define __constant__ __attribute__((constant))
#define __noinline__ __attribute__((noinline))
#define __forceinline__ __attribute__((always_inline)) inline

struct dim3 {
  unsigned int x, y, z;
  __device__ __host__ constexpr dim3(unsigned int x = 1, unsigned int y = 1, unsigned int z = 1)
      : x(x), y(y), z(z) {}
};

// ROCm 6.3.3 Code Object V5 implicitarg_ptr layout:
// offset 0,4,8 (u32): gridDim.x, y, z; offset 12,14,16 (u16): blockDim.x, y, z
static __device__ inline unsigned int __get_block_dim(int idx) {
  const __attribute__((address_space(4))) unsigned short *p =
      (const __attribute__((address_space(4))) unsigned short *)__builtin_amdgcn_implicitarg_ptr();
  return p[6 + idx];
}
static __device__ inline unsigned int __get_grid_dim(int idx) {
  const __attribute__((address_space(4))) unsigned int *p =
      (const __attribute__((address_space(4))) unsigned int *)__builtin_amdgcn_implicitarg_ptr();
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

static __device__ inline void __syncthreads() {
  __atomic_thread_fence(__ATOMIC_RELEASE);
  __builtin_amdgcn_s_barrier();
  __atomic_thread_fence(__ATOMIC_ACQUIRE);
}

// OCML device math declarations (linked via ROCm ocml.bc before AMDGPU codegen)
extern "C" {
__device__ double __ocml_sqrt_f64(double);
__device__ double __ocml_pow_f64(double, double);
__device__ double __ocml_exp_f64(double);
__device__ double __ocml_log_f64(double);
__device__ double __ocml_log1p_f64(double);
__device__ double __ocml_sinh_f64(double);
__device__ double __ocml_sin_f64(double);
__device__ double __ocml_cos_f64(double);
__device__ int    __ocml_isfinite_f64(double);
__device__ float  __ocml_pow_f32(float, float);
__device__ float  __ocml_cbrt_f32(float);
}

static __device__ __forceinline__ double sqrt(double x) { return __ocml_sqrt_f64(x); }
static __device__ __forceinline__ double pow(double x, double y) { return __ocml_pow_f64(x, y); }
static __device__ __forceinline__ double exp(double x) { return __ocml_exp_f64(x); }
static __device__ __forceinline__ double log(double x) { return __ocml_log_f64(x); }
static __device__ __forceinline__ double log1p(double x) { return __ocml_log1p_f64(x); }
static __device__ __forceinline__ double sinh(double x) { return __ocml_sinh_f64(x); }
static __device__ __forceinline__ double sin(double x) { return __ocml_sin_f64(x); }
static __device__ __forceinline__ double cos(double x) { return __ocml_cos_f64(x); }
static __device__ __forceinline__ double fabs(double x) { return __builtin_fabs(x); }
static __device__ __forceinline__ double fmax(double a, double b) { return __builtin_fmax(a, b); }
static __device__ __forceinline__ double fmin(double a, double b) { return __builtin_fmin(a, b); }
static __device__ __forceinline__ double copysign(double a, double b) { return __builtin_copysign(a, b); }
static __device__ __forceinline__ bool   isfinite(double x) { return __ocml_isfinite_f64(x) != 0; }
static __device__ __forceinline__ float  powf(float x, float y) { return __ocml_pow_f32(x, y); }
static __device__ __forceinline__ float  cbrtf(float x) { return __ocml_cbrt_f32(x); }
static __device__ __forceinline__ float  floorf(float x) { return __builtin_floorf(x); }
