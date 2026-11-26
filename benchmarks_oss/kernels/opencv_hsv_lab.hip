// Authentic open-source graphics/vision color-space pipeline (OpenCV cv::cvtColor HSV->RGB->CIE-Lab)
// Combines the classic 6-sector HSV switch (0..5) with CIE sRGB->Linear and XYZ->Lab piecewise branches.
#ifndef __HIP_SHIM__
#include <hip/hip_runtime.h>
#include <math.h>
#endif

extern "C" __global__ void opencv_hsv_lab_kernel(const float *__restrict__ inH,
                                                 const float *__restrict__ inS,
                                                 const float *__restrict__ inV,
                                                 float *__restrict__ outL,
                                                 float *__restrict__ outA,
                                                 float *__restrict__ outB,
                                                 int n) {
  int tid = blockIdx.x * blockDim.x + threadIdx.x;
  if (tid >= n) return;

  float h = inH[tid] * 6.0f;
  float s = inS[tid];
  float v = inV[tid];
  int sector = ((int)floorf(h)) % 6;
  if (sector < 0) sector += 6;
  float f = h - floorf(h);
  float p = v * (1.0f - s);
  float q = v * (1.0f - s * f);
  float t = v * (1.0f - s * (1.0f - f));

  float r, g, b;
  switch (sector) {
    case 0: r = v; g = t; b = p; break;
    case 1: r = q; g = v; b = p; break;
    case 2: r = p; g = v; b = t; break;
    case 3: r = p; g = q; b = v; break;
    case 4: r = t; g = p; b = v; break;
    default: r = v; g = p; b = q; break;
  }

  // sRGB -> Linear RGB (IEC 61966-2-1 piecewise)
  float rl = (r <= 0.04045f) ? (r / 12.92f) : powf((r + 0.055f) / 1.055f, 2.4f);
  float gl = (g <= 0.04045f) ? (g / 12.92f) : powf((g + 0.055f) / 1.055f, 2.4f);
  float bl = (b <= 0.04045f) ? (b / 12.92f) : powf((b + 0.055f) / 1.055f, 2.4f);

  // Linear RGB -> CIE XYZ (D65)
  float X = (0.4124564f * rl + 0.3575761f * gl + 0.1804375f * bl) / 0.95047f;
  float Y = (0.2126729f * rl + 0.7151522f * gl + 0.0721750f * bl);
  float Z = (0.0193339f * rl + 0.1191920f * gl + 0.9503041f * bl) / 1.08883f;

  // CIE XYZ -> L*a*b* piecewise transfer
  const float eps = 0.008856f;
  const float kap = 7.787f;
  float fx = (X > eps) ? cbrtf(X) : (kap * X + 16.0f / 116.0f);
  float fy = (Y > eps) ? cbrtf(Y) : (kap * Y + 16.0f / 116.0f);
  float fz = (Z > eps) ? cbrtf(Z) : (kap * Z + 16.0f / 116.0f);

  outL[tid] = (Y > eps) ? (116.0f * fy - 16.0f) : (903.3f * Y);
  outA[tid] = 500.0f * (fx - fy);
  outB[tid] = 200.0f * (fy - fz);
}
