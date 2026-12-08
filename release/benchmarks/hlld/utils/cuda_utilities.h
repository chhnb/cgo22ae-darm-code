#pragma once
#include <hip/hip_runtime.h>
namespace cuda_utilities {
__device__ __host__ __forceinline__ int compute1DIndex(int x, int y, int z, int nx, int ny) {
  return x + y * nx + z * nx * ny;
}
}
