#define _GNU_SOURCE
#include <dlfcn.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef int (*hipMemcpy_fn)(void *, const void *, size_t, int);
typedef int (*hipDeviceSynchronize_fn)(void);

int hipMemcpy(void *dst, const void *src, size_t sizeBytes, int kind) {
    static hipMemcpy_fn real_hipMemcpy = NULL;
    static hipDeviceSynchronize_fn real_sync = NULL;
    static int call_idx = 0;
    if (!real_hipMemcpy) {
        real_hipMemcpy = (hipMemcpy_fn)dlsym(RTLD_NEXT, "hipMemcpy");
    }
    if (!real_sync) {
        real_sync = (hipDeviceSynchronize_fn)dlsym(RTLD_NEXT, "hipDeviceSynchronize");
    }
    int ret = real_hipMemcpy(dst, src, sizeBytes, kind);
    /* hipMemcpyDeviceToHost == 2 in ROCm HIP */
    if (ret == 0 && kind == 2 && dst != NULL && sizeBytes > 0) {
        if (real_sync) real_sync();
        const char *dump_prefix = getenv("DARM_VERIFY_PREFIX");
        if (dump_prefix && dump_prefix[0] != '\0') {
            char path[1024];
            snprintf(path, sizeof(path), "%s.d2h_%03d.bin", dump_prefix, call_idx++);
            FILE *fp = fopen(path, "wb");
            if (fp) {
                fwrite(dst, 1, sizeBytes, fp);
                fclose(fp);
            }
        }
    }
    return ret;
}
