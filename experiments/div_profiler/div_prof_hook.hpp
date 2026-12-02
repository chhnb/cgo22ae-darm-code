#pragma once
#include <hip/hip_runtime.h>
#include <cstdio>
#include <cstdlib>
#include <cstdint>

extern "C" {
__device__ unsigned long long __darm_div_prof_buf[4096];

void __real___hipUnregisterFatBinary(void **handle);

void __wrap___hipUnregisterFatBinary(void **handle) {
  static bool dumped = false;
  if (!dumped) {
    dumped = true;
    const char *out_path = std::getenv("DIV_PROF_OUT");
    if (out_path && *out_path) {
      hipError_t e0 = hipDeviceSynchronize();
      unsigned long long h_buf[4096] = {0};
      hipError_t e1 = hipMemcpyFromSymbol(h_buf, HIP_SYMBOL(__darm_div_prof_buf),
                                          sizeof(h_buf), 0, hipMemcpyDeviceToHost);
      FILE *f = std::fopen(out_path, "w");
      if (f) {
        if (e0 != hipSuccess || e1 != hipSuccess) {
          std::fprintf(f, "ERROR e0=%d e1=%d msg=%s\n", (int)e0, (int)e1, hipGetErrorString(e1));
        } else {
          for (int i = 0; i < 4096 / 3; ++i) {
            unsigned long long a = h_buf[3 * i + 0];
            unsigned long long b = h_buf[3 * i + 1];
            unsigned long long c = h_buf[3 * i + 2];
            if (a || b || c) {
              std::fprintf(f, "PROF %d %llu %llu %llu\n", i, a, b, c);
            }
          }
        }
        std::fclose(f);
      }
    }
  }
  __real___hipUnregisterFatBinary(handle);
}
}
