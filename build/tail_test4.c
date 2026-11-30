#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <assert.h>
#include "../src/soxr.h"

int main() {
    double irate = 48000, orate = 44100;
    unsigned ch = 1;
    size_t total_in = 4800;

    soxr_error_t err;
    soxr_io_spec_t io = soxr_io_spec(SOXR_FLOAT32_I, SOXR_FLOAT32_I);
    soxr_quality_spec_t q = soxr_quality_spec(SOXR_HQ, 0);
    soxr_t s = soxr_create(irate, orate, ch, &err, &io, &q, NULL);
    assert(s && !err);

    float *inbuf = malloc(total_in * sizeof(float));
    for (size_t i = 0; i < total_in; i++)
        inbuf[i] = sinf(2.0f * 3.14159265f * 440.0f * i / irate) * 0.5f;

    float *outbuf = malloc(48000 * sizeof(float));
    float *allout = malloc(48000 * sizeof(float));
    size_t allout_len = 0;

    /* Feed all input at once */
    size_t idone, odone;
    err = soxr_process(s, inbuf, total_in, &idone, outbuf, 4096, &odone);
    printf("After input: idone=%zu odone=%zu\n", idone, odone);
    memcpy(allout + allout_len, outbuf, odone * sizeof(float));
    allout_len += odone;

    /* Flush with small output buf */
    for (int flush_num = 1; ; flush_num++) {
        err = soxr_process(s, NULL, 0, &idone, outbuf, 200, &odone);
        printf("Flush %d: odone=%zu\n", flush_num, odone);
        if (odone == 0) break;
        if (flush_num > 100) { printf("Too many flushes!\n"); break; }
        memcpy(allout + allout_len, outbuf, odone * sizeof(float));
        allout_len += odone;
    }
    printf("Total: %zu\n", allout_len);

    /* Reference */
    soxr_t sref = soxr_create(irate, orate, ch, &err, &io, &q, NULL);
    float *ref = malloc(48000 * sizeof(float));
    size_t ref_odone, ref_idone;
    err = soxr_process(sref, inbuf, total_in, &ref_idone, ref, 48000, &ref_odone);
    /* flush */
    size_t f1, f2;
    err = soxr_process(sref, NULL, 0, NULL, ref+ref_odone, 48000-ref_odone, &f1);
    err = soxr_process(sref, NULL, 0, NULL, ref+ref_odone+f1, 48000-ref_odone-f1, &f2);
    printf("Ref: %zu + %zu + %zu = %zu\n", ref_odone, f1, f2, ref_odone+f1+f2);

    /* Check for REPETITION in allout */
    /* The repetition pattern: tail samples repeat. Check if samples 
       near the end repeat from earlier in the stream */
    if (allout_len > 200) {
        /* Check if the last N samples match some earlier segment */
        for (int N = 10; N < 200; N++) {
            /* Check if allout[allout_len-N .. allout_len-1] matches 
               allout[allout_len-2*N .. allout_len-N-1] */
            int match = 1;
            for (int i = 0; i < N; i++) {
                if (fabsf(allout[allout_len-N+i] - allout[allout_len-2*N+i]) > 1e-6f) {
                    match = 0;
                    break;
                }
            }
            if (match) {
                printf("REPETITION: last %d samples repeat previous %d samples\n", N, N);
                /* Show the repeated segment */
                printf("  Previous segment:\n");
                for (int i = allout_len-2*N; i < allout_len-N && i < allout_len-2*N+10; i++)
                    printf("    [%3d] %12.8f\n", i, allout[i]);
                printf("  Repeating segment:\n");
                for (int i = allout_len-N; i < allout_len && i < allout_len-N+10; i++)
                    printf("    [%3d] %12.8f\n", i, allout[i]);
                break;
            }
        }
    }

    /* Show last 30 vs ref */
    printf("\nLast 30 stream:\n");
    for (size_t i = (allout_len>30 ? allout_len-30 : 0); i < allout_len; i++)
        printf("  [%3zu] %12.8f\n", i, allout[i]);
    printf("Last 30 ref:\n");
    size_t rtot = ref_odone+f1+f2;
    for (size_t i = (rtot>30 ? rtot-30 : 0); i < rtot; i++)
        printf("  [%3zu] %12.8f\n", i, ref[i]);

    /* Compare */
    size_t cmp = allout_len < rtot ? allout_len : rtot;
    double maxd = 0;
    for (size_t i = 0; i < cmp; i++) {
        double d = fabs((double)allout[i] - ref[i]);
        if (d > maxd) maxd = d;
    }
    printf("Max diff: %g\n", maxd);

    free(inbuf);
    free(outbuf);
    free(ref);
    free(allout);
    soxr_delete(s);
    soxr_delete(sref);
    return 0;
}
