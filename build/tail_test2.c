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

    /* Reference oneshot */
    size_t idone, ref_odone;
    float *ref = malloc(48000 * sizeof(float));
    err = soxr_oneshot(irate, orate, ch, inbuf, total_in, &idone, ref, 48000, &ref_odone, &io, &q, NULL);
    assert(!err);
    printf("Reference oneshot: %zu output samples\n", ref_odone);

    /* Now test with small output buffers - simulate output-driven flow */
    /* Use soxr_output with input function */

    /* First, let's try the soxr_process path with small output buffers */
    soxr_t s2 = soxr_create(irate, orate, ch, &err, &io, &q, NULL);
    assert(s2 && !err);

    float *outbuf = malloc(48000 * sizeof(float));
    float *allout = malloc(48000 * sizeof(float));
    size_t allout_len = 0;

    size_t chunks[] = {700, 700, 3400};
    size_t offset = 0;

    /* Feed chunks with small output buf */
    for (int c = 0; c < 3; c++) {
        size_t remaining = chunks[c];
        while (remaining > 0) {
            size_t ilen = remaining < 300 ? remaining : 300;
            size_t idone, odone;
            err = soxr_process(s2, inbuf + offset, ilen, &idone, outbuf, 200, &odone);
            assert(!err);
            memcpy(allout + allout_len, outbuf, odone * sizeof(float));
            allout_len += odone;
            remaining -= idone;
            offset += idone;
        }
    }

    /* Flush with small output buffers */
    int flush_rounds = 0;
    while (1) {
        size_t idone, odone;
        err = soxr_process(s2, NULL, 0, &idone, outbuf, 200, &odone);
        assert(!err);
        flush_rounds++;
        if (odone == 0) break;
        memcpy(allout + allout_len, outbuf, odone * sizeof(float));
        allout_len += odone;
    }

    printf("Stream with small bufs: %zu output samples, flush rounds=%d\n", allout_len, flush_rounds);
    printf("Expected: %.0f\n", 4800.0 * 44100.0 / 48000.0);

    /* Compare with reference */
    size_t compare_len = allout_len < ref_odone ? allout_len : ref_odone;
    double max_diff = 0;
    for (size_t i = 0; i < compare_len; i++) {
        double d = fabs((double)allout[i] - (double)ref[i]);
        if (d > max_diff) max_diff = d;
    }
    printf("Max diff vs oneshot: %g\n", max_diff);

    /* Check if there are extra samples beyond reference */
    if (allout_len > ref_odone) {
        printf("EXTRA SAMPLES beyond reference: %zu\n", allout_len - ref_odone);
        printf("Extra samples:\n");
        for (size_t i = ref_odone; i < allout_len && i < ref_odone + 50; i++)
            printf("  [%3zu] %12.8f\n", i, allout[i]);
    }

    free(inbuf);
    free(outbuf);
    free(ref);
    free(allout);
    soxr_delete(s);
    soxr_delete(s2);
    return 0;
}
