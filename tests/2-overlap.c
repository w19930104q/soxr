/* SoX Resampler Library      Copyright (c) 2007-16 robs@users.sourceforge.net
 * Licence for this file: LGPL v2.1                  See LICENCE for details. */

/* Test 2: verify that overlapping input/output buffers give the same result
 * as independent buffers for both constant-rate and variable-rate paths.
 * Uses a 64-point float-mono ramp with output pointer 8 elements behind
 * input pointer. */

#ifdef NDEBUG
#undef NDEBUG
#endif

#include <soxr.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <assert.h>

#define N       64
#define OVERLAP 8
#define MAX_OUT (N * 10)

static void test_one(char const * label, double irate, double orate,
    unsigned long quality, unsigned long flags)
{
  float * ibuf = malloc(N * sizeof(float));
  float * obuf_indep = malloc(MAX_OUT * sizeof(float));
  float * obuf_overlap = malloc((MAX_OUT + OVERLAP) * sizeof(float));
  soxr_error_t err;
  size_t i, odone_indep, odone_overlap;
  soxr_quality_spec_t const q_spec = soxr_quality_spec(quality, flags);
  soxr_t soxr;

  for (i = 0; i < N; ++i)
    ibuf[i] = (float)i;

  /* Reference: independent buffers, one-shot with flush. */
  soxr = soxr_create(irate, orate, 1, &err, NULL, &q_spec, NULL);
  assert(soxr && !err);
  {
    size_t id1, od1, od2;
    err = soxr_process(soxr, ibuf, N, &id1, obuf_indep, MAX_OUT, &od1);
    assert(!err);
    err = soxr_process(soxr, NULL, 0, NULL,
        obuf_indep + od1, MAX_OUT - od1, &od2);
    assert(!err);
    odone_indep = od1 + od2;
  }
  soxr_delete(soxr);

  /* Overlap: output pointer 8 elements behind input pointer.
   * Feed iteratively with small output chunks to force partial input
   * consumption, which is the scenario that can trigger overwrites. */
  soxr = soxr_create(irate, orate, 1, &err, NULL, &q_spec, NULL);
  assert(soxr && !err);
  {
    size_t remaining_in = N, total_out = 0;
    float * in_ptr = obuf_overlap;
    float * out_ptr = obuf_overlap + OVERLAP;

    memset(obuf_overlap, 0, (MAX_OUT + OVERLAP) * sizeof(float));
    for (i = 0; i < N; ++i)
      obuf_overlap[i] = (float)i;

    while (remaining_in > 0 && total_out < MAX_OUT) {
      size_t idone, odone;
      err = soxr_process(soxr, in_ptr, remaining_in, &idone, out_ptr,
          (size_t)4, &odone);           /* olen=4 forces many feed calls. */
      assert(!err);
      if (!idone && !odone)
        break;
      if (idone) { in_ptr += idone; remaining_in -= idone; }
      if (odone) { out_ptr += odone; total_out += odone; }
    }
    /* Flush remaining. */
    {
      size_t odone;
      err = soxr_process(soxr, NULL, 0, NULL, out_ptr,
          MAX_OUT - total_out, &odone);
      assert(!err);
      total_out += odone;
    }
    odone_overlap = total_out;
  }
  soxr_delete(soxr);

  /* Compare. */
  {
    size_t n = odone_indep < odone_overlap ? odone_indep : odone_overlap;
    size_t mismatches = 0;
    for (i = 0; i < n; ++i) {
      if (fabsf(obuf_indep[i] - obuf_overlap[OVERLAP + i]) > 1e-5f) {
        if (mismatches < 3)
          fprintf(stderr, "%s [%2zu] indep=%.6f overlap=%.6f\n",
              label, i, obuf_indep[i], obuf_overlap[OVERLAP + i]);
        ++mismatches;
      }
    }
    if (mismatches)
      fprintf(stderr, "%s: %zu/%zu MISMATCHES\n", label, mismatches, n);
    assert(mismatches == 0);
  }

  free(ibuf);
  free(obuf_indep);
  free(obuf_overlap);
}

int main(void)
{
  /* Constant-rate paths at various quality levels. */
  test_one("CR 48k->44.1k HQ ", 48000, 44100, SOXR_HQ, 0);
  test_one("CR 44.1k->48k HQ ", 44100, 48000, SOXR_HQ, 0);
  test_one("CR 96k->44.1k HQ ", 96000, 44100, SOXR_HQ, 0);
  test_one("CR 44.1k->96k HQ ", 44100, 96000, SOXR_HQ, 0);
  test_one("CR 8k->44.1k HQ  ",  8000, 44100, SOXR_HQ, 0);
  test_one("CR 44.1k->8k HQ  ", 44100,  8000, SOXR_HQ, 0);
  test_one("CR 48k->44.1k VHQ", 48000, 44100, SOXR_VHQ, 0);
  test_one("CR 48k->44.1k MQ ", 48000, 44100, SOXR_MQ, 0);
  test_one("CR 48k->44.1k LQ ", 48000, 44100, SOXR_LQ, 0);
  test_one("CR 48k->44.1k QQ ", 48000, 44100, SOXR_QQ, 0);

  /* Variable-rate path. */
  test_one("VR 48k->44.1k HQ ", 48000, 44100, SOXR_HQ, SOXR_VR);
  test_one("VR 44.1k->48k HQ ", 44100, 48000, SOXR_HQ, SOXR_VR);

  puts("PASS");
  return 0;
}
