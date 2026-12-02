#pragma once
#include <hip/hip_runtime.h>
#include <cstdio>
#include <cstdlib>
#include <cstdint>

extern "C" {
__device__ unsigned long long __darm_u2_prof_buf[4608];

void __real_srand(unsigned int seed);
void __wrap_srand(unsigned int seed) {
  const char *env_s = std::getenv("DARM_TRAIN_SRAND");
  if (env_s && *env_s) {
    seed = static_cast<unsigned int>(std::strtoul(env_s, nullptr, 10));
  }
  __real_srand(seed);
}

void __real___hipUnregisterFatBinary(void **handle);
void __wrap___hipUnregisterFatBinary(void **handle) {
  static bool dumped = false;
  if (!dumped) {
    dumped = true;
    const char *out_path = std::getenv("U2_PROF_OUT");
    if (out_path && *out_path) {
      hipError_t e0 = hipDeviceSynchronize();
      unsigned long long h_buf[4608] = {0};
      hipError_t e1 = hipMemcpyFromSymbol(h_buf, HIP_SYMBOL(__darm_u2_prof_buf),
                                          sizeof(h_buf), 0, hipMemcpyDeviceToHost);
      FILE *f = std::fopen(out_path, "w");
      if (f) {
        if (e0 != hipSuccess || e1 != hipSuccess) {
          std::fprintf(f, "ERROR e0=%d e1=%d msg=%s\n", (int)e0, (int)e1, hipGetErrorString(e1));
        } else {
          for (int i = 0; i < 4608; ++i) {
            if (h_buf[i]) {
              std::fprintf(f, "SLOT %d %llu\n", i, h_buf[i]);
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
