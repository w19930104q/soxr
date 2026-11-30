#ifdef NDEBUG
#undef NDEBUG
#endif
#include <stdio.h>
#include <string.h>
#include <assert.h>
#include <stdint.h>
#include <soxr.h>

#define N 128

int main(void) {
  soxr_error_t error;
  soxr_io_spec_t io = soxr_io_spec(SOXR_INT16, SOXR_INT16);
  soxr_quality_spec_t q = soxr_quality_spec(SOXR_HQ, 0);

  int16_t in[N*2] = {0};
  int16_t out1[N*2], out2[N*2];
  size_t idone, odone;

  /* Two oneshot calls should produce identical dither (both start from seed=1) */
  error = soxr_oneshot(48000, 48000, 2,
      in, N, &idone, out1, N, &odone, &io, &q, NULL);
  assert(!error && idone == N && odone == N);

  error = soxr_oneshot(48000, 48000, 2,
      in, N, &idone, out2, N, &odone, &io, &q, NULL);
  assert(!error && idone == N && odone == N);

  printf("out1 == out2: %s\n", memcmp(out1, out2, N*4) ? "NO" : "YES");

  /* Left != Right within each run */
  int16_t L[N], R[N];
  for (int i = 0; i < N; i++) { L[i] = out1[i*2]; R[i] = out1[i*2+1]; }
  printf("L==R (oneshot): %s\n", memcmp(L, R, N*2) ? "NO" : "YES");

  /* Verify oneshot output matches soxr_create + process */
  soxr_t s = soxr_create(48000, 48000, 2, &error, &io, &q, NULL);
  assert(s && !error);
  int16_t out3[N*2];
  error = soxr_process(s, in, N, &idone, out3, N, &odone);
  assert(!error && idone == N && odone == N);
  printf("oneshot == create+process: %s\n", memcmp(out1, out3, N*4) ? "NO" : "YES");
  soxr_delete(s);

  return 0;
}
