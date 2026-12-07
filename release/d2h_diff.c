#include <math.h>
#include <stdio.h>
#include <stdlib.h>

int main(int argc, char **argv) {
  if (argc != 3) return 2;
  FILE *fa = fopen(argv[1], "rb");
  FILE *fb = fopen(argv[2], "rb");
  if (!fa || !fb) return 2;
  fseek(fa, 0, SEEK_END); long sa = ftell(fa); rewind(fa);
  fseek(fb, 0, SEEK_END); long sb = ftell(fb); rewind(fb);
  if (sa != sb) { fclose(fa); fclose(fb); return 1; }
  float buf_a[4096], buf_b[4096];
  size_t na;
  while ((na = fread(buf_a, sizeof(float), 4096, fa)) > 0) {
    size_t nb = fread(buf_b, sizeof(float), na, fb);
    if (nb != na) { fclose(fa); fclose(fb); return 1; }
    for (size_t i = 0; i < na; ++i) {
      float a = buf_a[i], b = buf_b[i];
      if (a == b) continue;
      if (!isfinite(a) || !isfinite(b)) { fclose(fa); fclose(fb); return 1; }
      double d = fabs((double)a - (double)b);
      double r = d / fmax(fabs((double)a), 1e-12);
      if (d > 1e-4 && r > 1e-4) { fclose(fa); fclose(fb); return 1; }
    }
  }
  fclose(fa);
  fclose(fb);
  return 0;
}
