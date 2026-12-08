// SPDX-License-Identifier: Apache-2.0
// NVFP4 (4/6 scale search) KV-cache quantization kernel
// adapted from vllm-project/vllm csrc/nvfp4_kv_cache_kernels.cu for gfx906 HIP.
#ifndef __HIP_SHIM__
#include <hip/hip_runtime.h>
#include <stdint.h>
#endif

static __device__ __forceinline__ float fabsf_dev(float x) { return __builtin_fabsf(x); }
static __device__ __forceinline__ float fmaxf_dev(float a, float b) { return __builtin_fmaxf(a, b); }
static __device__ __forceinline__ float copysignf_dev(float a, float b) { return __builtin_copysignf(a, b); }
static __device__ __forceinline__ float ldexpf_dev(float x, int e) { return __builtin_amdgcn_ldexpf(x, e); }
static __device__ __forceinline__ float uint_as_float_dev(uint32_t u) {
  union { uint32_t i; float f; } v; v.i = u; return v.f;
}
static __device__ __forceinline__ uint32_t float_as_uint_dev(float f) {
  union { uint32_t i; float f; } v; v.f = f; return v.i;
}

static __device__ __forceinline__ float dec8(int code) {
  int e = (code >> 3) & 15;
  int m = code & 7;
  return (e != 0) ? ldexpf_dev(1.0f + (float)m * 0.125f, e - 7) : ((float)m * (1.0f / 512.0f));
}

static __device__ __forceinline__ uint8_t enc8(float x) {
  if (!(x < 448.0f)) return 126u;
  int lo = 0, hi = 126;
  #pragma unroll
  for (int it = 0; it < 7; ++it) {
    int mid = (lo + hi) >> 1;
    if (dec8(mid) < x) lo = mid + 1;
    else hi = mid;
  }
  if (lo == 0) return 0u;
  float v0 = dec8(lo - 1);
  float v1 = dec8(lo);
  float d0 = x - v0;
  float d1 = v1 - x;
  if (d0 < d1) return (uint8_t)(lo - 1);
  if (d1 < d0) return (uint8_t)lo;
  return (uint8_t)(((lo - 1) & 1) ? lo : (lo - 1));
}

static __device__ __forceinline__ float quant4(float x) {
  float ax = fabsf_dev(x);
  if (ax <= 0.25f) return copysignf_dev(0.0f, x);
  if (ax < 0.75f) return copysignf_dev(0.5f, x);
  if (ax <= 1.25f) return copysignf_dev(1.0f, x);
  if (ax < 1.75f) return copysignf_dev(1.5f, x);
  if (ax <= 2.5f) return copysignf_dev(2.0f, x);
  if (ax < 3.5f) return copysignf_dev(3.0f, x);
  if (ax <= 5.0f) return copysignf_dev(4.0f, x);
  return copysignf_dev(6.0f, x);
}

static __device__ __forceinline__ uint32_t pack4(float x) {
  float ax = fabsf_dev(x);
  uint32_t mag = (ax <= 0.25f) ? 0u :
                 (ax < 0.75f)  ? 1u :
                 (ax <= 1.25f) ? 2u :
                 (ax < 1.75f)  ? 3u :
                 (ax <= 2.5f)  ? 4u :
                 (ax < 3.5f)   ? 5u :
                 (ax <= 5.0f)  ? 6u : 7u;
  uint32_t sign = (float_as_uint_dev(x) >> 28) & 8u;
  return mag | sign;
}

extern "C" __global__ __attribute__((amdgpu_flat_work_group_size(1, 256)))
void cache_eval(
    const uint16_t* __restrict__ key,
    const uint16_t* __restrict__ value,
    const int64_t* __restrict__ slots,
    uint8_t* __restrict__ kd,
    uint8_t* __restrict__ vd,
    uint8_t* __restrict__ ks,
    uint8_t* __restrict__ vs,
    int heads, int dim, int page, int stride,
    float kg, float vg) {
  int64_t tok = (int64_t)blockIdx.x;
  int64_t slot = slots[tok];
  if (slot < 0) return;

  int64_t blk = slot / page;
  int boff = (int)(slot % page);
  int gph = dim / 16;
  int total_g = heads * gph;
  int data_dim = dim / 2;

  for (int kv = 0; kv < 2; ++kv) {
    const uint16_t* src = (kv == 0) ? key : value;
    uint8_t* dcache = (kv == 0) ? kd : vd;
    uint8_t* scache = (kv == 0) ? ks : vs;
    float gscale = (kv == 0) ? kg : vg;
    float inv_gscale = 1.0f / gscale;

    const uint16_t* tsrc = src + tok * (int64_t)stride;
    for (int g = (int)threadIdx.x; g < total_g; g += (int)blockDim.x) {
      int h = g / gph;
      int gi = g % gph;
      const uint16_t* ptr = tsrc + h * dim + gi * 16;

      float vals[16];
      float vmax = 0.0f;
      #pragma unroll
      for (int i = 0; i < 16; ++i) {
        float v = uint_as_float_dev(((uint32_t)ptr[i]) << 16);
        vals[i] = v;
        vmax = fmaxf_dev(vmax, fabsf_dev(v));
      }

      uint8_t code[2];
      float os[2];
      float err[2];
      const float inv_den[2] = {1.0f / 6.0f, 1.0f / 4.0f};
      #pragma unroll
      for (int c = 0; c < 2; ++c) {
        float raw = gscale * (vmax * inv_den[c]);
        code[c] = enc8(raw);
        float sv = dec8((int)code[c]);
        os[c] = (sv != 0.0f) ? (1.0f / (inv_gscale * sv)) : 0.0f;
        float ds = (os[c] != 0.0f) ? (1.0f / os[c]) : 0.0f;
        float e = 0.0f;
        if (os[c] == 0.0f) {
          #pragma unroll
          for (int i = 0; i < 8; ++i) {
            e += vals[2 * i] * vals[2 * i] + vals[2 * i + 1] * vals[2 * i + 1];
          }
        } else {
          #pragma unroll
          for (int i = 0; i < 8; ++i) {
            float q0 = quant4(vals[2 * i] * os[c]);
            float q1 = quant4(vals[2 * i + 1] * os[c]);
            float d0 = ds * q0 - vals[2 * i];
            float d1 = ds * q1 - vals[2 * i + 1];
            e += d0 * d0 + d1 * d1;
          }
        }
        err[c] = e;
      }

      int best = (err[1] < err[0]) ? 1 : 0;
      float best_os = os[best];
      uint8_t best_sf = code[best];

      uint8_t* ddst = dcache + ((blk * heads + h) * page + boff) * data_dim + gi * 8;
      #pragma unroll
      for (int i = 0; i < 8; ++i) {
        uint32_t lo = pack4(vals[2 * i] * best_os);
        uint32_t hi = pack4(vals[2 * i + 1] * best_os);
        ddst[i] = (uint8_t)(lo | (hi << 4));
      }

      uint8_t* sbase = scache + (blk * heads + h) * page * gph;
      if (kv == 0) {
        sbase[boff * gph + gi] = best_sf;
      } else {
        int sg = gph / 4;
        int st = (boff / 4) * 4 + (gi / sg);
        int ss = (gi % sg) * 4 + (boff % 4);
        sbase[st * gph + ss] = best_sf;
      }
    }
  }
}
