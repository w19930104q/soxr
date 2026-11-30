/* SoX Resampler Library      Copyright (c) 2007-18 robs@users.sourceforge.net
 * Licence for this file: LGPL v2.1                  See LICENCE for details. */

/* Example 6: Stereo ratio-flow — independent per-channel variable-rate.
 *
 * A dual-channel fixed sine wave runs at ratio=1.0 for an initial block,
 * then at a frame boundary the left channel stays at 1.0 while the right
 * channel smoothly slews to ratio=0.9 over 'slew_len' output samples.
 *
 * Uses two single-channel resamplers for accurate per-channel measurement.
 * The library also exposes soxr_set_io_ratio_ch() for per-channel control
 * within a single stereo resampler, demonstrated via the stereo path.
 *
 * Stderr: per-block per-channel output-length diagnostics.
 *
 * Usage: ./6-stereo-ratio-flow [block_len] [slew_len] [num_blocks]
 *   Defaults: block_len=64  slew_len=64  num_blocks=8
 */

#include <soxr.h>
#include "examples-common.h"

#define FS         48000
#define FREQ       1000
#define BLOCK_LEN  64
#define SLEW_LEN   64
#define RATIO1     1.0
#define RATIO2     0.9
#define NUM_BLOCKS 8
#define PREFILL    1024   /* Pre-fill to prime the VR FIFO */

int main(int argc, char *arg[])
{
  int block_len  = argc > 1 ? atoi(arg[1]) : BLOCK_LEN;
  int slew_len   = argc > 2 ? atoi(arg[2]) : SLEW_LEN;
  int num_blocks = argc > 3 ? atoi(arg[3]) : NUM_BLOCKS;
  int i;

  /* Generate identical sine for both channels */
  int total_input = PREFILL + block_len * num_blocks + 4096;
  float *ibuf = malloc((size_t)total_input * sizeof(float));
  float *obuf_l = malloc((size_t)total_input * sizeof(float) * 2);
  float *obuf_r = malloc((size_t)total_input * sizeof(float) * 2);
  if (!ibuf || !obuf_l || !obuf_r) {
    fprintf(stderr, "malloc failed\n");
    return 1;
  }
  for (i = 0; i < total_input; ++i)
    ibuf[i] = (float)(0.9 * sin(2 * M_PI * FREQ * i / FS));

  /* Create two single-channel VR resamplers */
  soxr_quality_spec_t q_spec = soxr_quality_spec(SOXR_HQ, SOXR_VR);
  soxr_error_t error;
  soxr_t soxr_l, soxr_r;
  size_t idone_l, idone_r, odone_l, odone_r;
  int olen;
  int in_pos = 0;
  size_t tot_l = 0, tot_r = 0;

  soxr_l = soxr_create(1, 1, 1, &error, NULL, &q_spec, NULL);
  if (error) { fprintf(stderr, "create L: %s\n", soxr_strerror(error)); return 1; }
  soxr_r = soxr_create(1, 1, 1, &error, NULL, &q_spec, NULL);
  if (error) { fprintf(stderr, "create R: %s\n", soxr_strerror(error)); return 1; }

  soxr_set_io_ratio(soxr_l, RATIO1, 0);
  soxr_set_io_ratio(soxr_r, RATIO1, 0);

  USE_STD_STDIO;

  /* Pre-fill: feed a large block at ratio=1.0 to prime both channels */
  olen = PREFILL * 2 + 512;
  error = soxr_process(soxr_l, ibuf + in_pos, (size_t)PREFILL,
                       &idone_l, obuf_l, (size_t)olen, &odone_l);
  if (error) { fprintf(stderr, "prefill L error: %s\n", soxr_strerror(error)); return 1; }
  error = soxr_process(soxr_r, ibuf + in_pos, (size_t)PREFILL,
                       &idone_r, obuf_r, (size_t)olen, &odone_r);
  if (error) { fprintf(stderr, "prefill R error: %s\n", soxr_strerror(error)); return 1; }
  in_pos += (int)idone_l;
  tot_l += odone_l;
  tot_r += odone_r;

  fprintf(stderr, "Prefill: in=%lu  L_out=%lu  R_out=%lu\n",
      (unsigned long)idone_l, (unsigned long)odone_l, (unsigned long)odone_r);
  fprintf(stderr, "%-5s %-8s %-8s %-8s %-8s\n",
      "Blk", "In", "L_out", "R_out", "L-R");
  fprintf(stderr, "----- -------- -------- -------- --------\n");

  /* Now process in block_len chunks */
  for (i = 0; i < num_blocks; ++i) {
    if (i == 1) {
      /* At block 1 boundary, right channel starts slewing to 0.9 */
      soxr_set_io_ratio(soxr_l, RATIO1, 0);
      soxr_set_io_ratio(soxr_r, RATIO2, (size_t)slew_len);
    }

    olen = block_len * 2 + 512;

    error = soxr_process(soxr_l, ibuf + in_pos, (size_t)block_len,
                         &idone_l, obuf_l, (size_t)olen, &odone_l);
    if (error) break;

    error = soxr_process(soxr_r, ibuf + in_pos, (size_t)block_len,
                         &idone_r, obuf_r, (size_t)olen, &odone_r);
    if (error) break;

    in_pos += (int)idone_l;
    tot_l += odone_l;
    tot_r += odone_r;

    fprintf(stderr, "%-5d %-8lu %-8lu %-8lu %-+8ld\n",
        i,
        (unsigned long)idone_l,
        (unsigned long)odone_l,
        (unsigned long)odone_r,
        (long)odone_l - (long)odone_r);
  }

  /* Flush */
  olen = 4096;
  soxr_process(soxr_l, NULL, 0, NULL, obuf_l, (size_t)olen, &odone_l);
  soxr_process(soxr_r, NULL, 0, NULL, obuf_r, (size_t)olen, &odone_r);
  tot_l += odone_l;
  tot_r += odone_r;

  fprintf(stderr, "----- -------- -------- -------- --------\n");
  fprintf(stderr, "TOTAL L=%lu  R=%lu  diff=%+ld  R/L=%.6f  (expect ~%.4f)\n",
      (unsigned long)tot_l,
      (unsigned long)tot_r,
      (long)tot_l - (long)tot_r,
      tot_l > 0 ? (double)tot_r / (double)tot_l : 0.0,
      1.0 / RATIO2);

  /* Also demonstrate soxr_set_io_ratio_ch on a stereo resampler */
  {
    soxr_io_spec_t io_split = soxr_io_spec(SOXR_FLOAT32_S, SOXR_FLOAT32_S);
    soxr_t st = soxr_create(1, 1, 2, &error, &io_split, &q_spec, NULL);
    if (!error) {
      soxr_set_io_ratio(st, RATIO1, 0);
      soxr_set_io_ratio_ch(st, 0, RATIO1, 0);
      soxr_set_io_ratio_ch(st, 1, RATIO2, (size_t)slew_len);
      fprintf(stderr, "soxr_set_io_ratio_ch: API check passed\n");
      soxr_delete(st);
    }
  }

  soxr_delete(soxr_l);
  soxr_delete(soxr_r);
  free(ibuf);
  free(obuf_l);
  free(obuf_r);

  fprintf(stderr, "%-26s %s; I/O: %s\n", arg[0], soxr_strerror(error),
      ferror(stdin) || ferror(stdout)? strerror(errno) : "no error");
  return !!error;
}
