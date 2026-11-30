/* Dither reproducibility and channel-independence verification.
 *
 * Flow: stereo-int16; run128; same-context-again; recreate-context; compare-sequences
 *
 * Verifies:
 *   1. Left/right channels have independent dither sequences (not sharing state)
 *   2. Recreating the same conversion context yields reproducible sequences
 *   3. Consecutive runs on the same context produce different continuations
 *   4. soxr_clear resets seed for restart reproducibility
 */
#ifdef NDEBUG
#undef NDEBUG
#endif
#include <stdio.h>
#include <string.h>
#include <assert.h>
#include <stdint.h>
#include <soxr.h>

#define N 128

static int count_nonzero(int16_t *buf, int n) {
  int c = 0;
  for (int i = 0; i < n; i++) if (buf[i]) c++;
  return c;
}

int main(void) {
  soxr_error_t error;
  soxr_io_spec_t io = soxr_io_spec(SOXR_INT16, SOXR_INT16);

  /* === Round 1: create context, process silent stereo -> L1, R1 === */
  soxr_t s1 = soxr_create(48000, 48000, 2, &error, &io, NULL, NULL);
  assert(s1 && !error);

  int16_t in[N*2] = {0};
  int16_t out[N*2];
  size_t idone, odone;
  error = soxr_process(s1, in, N, &idone, out, N, &odone);
  assert(!error && idone == N && odone == N);

  int16_t L1[N], R1[N];
  for (int i = 0; i < N; i++) { L1[i] = out[i*2]; R1[i] = out[i*2+1]; }

  /* === Round 2: same context again -> L2, R2 === */
  error = soxr_process(s1, in, N, &idone, out, N, &odone);
  assert(!error && idone == N && odone == N);

  int16_t L2[N], R2[N];
  for (int i = 0; i < N; i++) { L2[i] = out[i*2]; R2[i] = out[i*2+1]; }

  /* === Round 3: new context (same params) -> L3, R3 === */
  soxr_t s2 = soxr_create(48000, 48000, 2, &error, &io, NULL, NULL);
  assert(s2 && !error);

  error = soxr_process(s2, in, N, &idone, out, N, &odone);
  assert(!error && idone == N && odone == N);

  int16_t L3[N], R3[N];
  for (int i = 0; i < N; i++) { L3[i] = out[i*2]; R3[i] = out[i*2+1]; }

  soxr_delete(s2);

  /* === Round 4: soxr_clear + reprocess on s1 -> should restart === */
  error = soxr_clear(s1);
  assert(!error);

  error = soxr_process(s1, in, N, &idone, out, N, &odone);
  assert(!error && idone == N && odone == N);

  int16_t L4[N], R4[N];
  for (int i = 0; i < N; i++) { L4[i] = out[i*2]; R4[i] = out[i*2+1]; }

  soxr_delete(s1);

  /* === Verification === */
  int failures = 0;

  /* 1. Channels must be independent: L != R within each round */
  if (!memcmp(L1, R1, N*2)) {
    printf("FAIL: L1 == R1 (channels should be independent)\n"); failures++;
  }
  if (!memcmp(L2, R2, N*2)) {
    printf("FAIL: L2 == R2 (channels should be independent)\n"); failures++;
  }
  if (!memcmp(L3, R3, N*2)) {
    printf("FAIL: L3 == R3 (channels should be independent)\n"); failures++;
  }
  if (!memcmp(L4, R4, N*2)) {
    printf("FAIL: L4 == R4 (channels should be independent)\n"); failures++;
  }

  /* 2. Recreating context must give same sequences */
  if (memcmp(L1, L3, N*2)) {
    printf("FAIL: L1 != L3 (recreate should reproduce)\n"); failures++;
  }
  if (memcmp(R1, R3, N*2)) {
    printf("FAIL: R1 != R3 (recreate should reproduce)\n"); failures++;
  }

  /* 3. soxr_clear must restart sequence (match round 1) */
  if (memcmp(L1, L4, N*2)) {
    printf("FAIL: L1 != L4 (clear should restart)\n"); failures++;
  }
  if (memcmp(R1, R4, N*2)) {
    printf("FAIL: R1 != R4 (clear should restart)\n"); failures++;
  }

  /* 4. Same-context consecutive runs must differ */
  if (!memcmp(L1, L2, N*2)) {
    printf("FAIL: L1 == L2 (consecutive runs should differ)\n"); failures++;
  }
  if (!memcmp(R1, R2, N*2)) {
    printf("FAIL: R1 == R2 (consecutive runs should differ)\n"); failures++;
  }

  /* 5. Dither is actually active (non-zero samples exist) */
  int nz = count_nonzero(L1, N) + count_nonzero(R1, N);
  if (nz == 0) {
    printf("FAIL: no dither activity detected\n"); failures++;
  }

  /* Print summary */
  printf("L1 first 16:"); for (int i=0;i<16;i++) printf(" %d",L1[i]); printf("\n");
  printf("R1 first 16:"); for (int i=0;i<16;i++) printf(" %d",R1[i]); printf("\n");
  printf("L2 first 16:"); for (int i=0;i<16;i++) printf(" %d",L2[i]); printf("\n");
  printf("R2 first 16:"); for (int i=0;i<16;i++) printf(" %d",R2[i]); printf("\n");
  printf("L3 first 16:"); for (int i=0;i<16;i++) printf(" %d",L3[i]); printf("\n");
  printf("R3 first 16:"); for (int i=0;i<16;i++) printf(" %d",R3[i]); printf("\n");
  printf("L4 first 16:"); for (int i=0;i<16;i++) printf(" %d",L4[i]); printf("\n");
  printf("R4 first 16:"); for (int i=0;i<16;i++) printf(" %d",R4[i]); printf("\n");

  if (failures) {
    printf("\n%d FAILURES\n", failures);
    return 1;
  }
  printf("\nAll checks passed.\n");
  return 0;
}
