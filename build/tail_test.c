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

    /* generate a test signal: sine sweep */
    float *inbuf = malloc(total_in * sizeof(float));
    for (size_t i = 0; i < total_in; i++)
        inbuf[i] = sinf(2.0f * 3.14159265f * 440.0f * i / irate) * 0.5f;

    /* output buffer - large enough */
    float *outbuf = malloc(48000 * sizeof(float));
    float *allout = malloc(48000 * sizeof(float));
    size_t allout_len = 0;

    size_t chunks[] = {700, 700, 3400};
    size_t offset = 0;

    /* feed chunks */
    for (int c = 0; c < 3; c++) {
        size_t ilen = chunks[c];
        size_t idone, odone;
        err = soxr_process(s, inbuf + offset, ilen, &idone, outbuf, 4096, &odone);
        assert(!err);
        assert(idone == ilen);
        memcpy(allout + allout_len, outbuf, odone * sizeof(float));
        allout_len += odone;
        offset += ilen;
    }

    /* first flush */
    {
        size_t idone, odone;
        err = soxr_process(s, NULL, 0, &idone, outbuf, 4096, &odone);
        assert(!err);
        printf("Flush 1: %zu output samples\n", odone);
        memcpy(allout + allout_len, outbuf, odone * sizeof(float));
        allout_len += odone;
    }

    /* second flush */
    {
        size_t idone, odone;
        err = soxr_process(s, NULL, 0, &idone, outbuf, 4096, &odone);
        assert(!err);
        printf("Flush 2: %zu output samples\n", odone);
        memcpy(allout + allout_len, outbuf, odone * sizeof(float));
        allout_len += odone;
    }

    printf("Total output: %zu samples\n", allout_len);

    /* Expected output: 4800 * 44100 / 48000 = 4410 */
    printf("Expected: %.0f samples\n", 4800.0 * 44100.0 / 48000.0);

    /* Check the tail for repetition */
    /* Look at the last ~200 samples and check for repetition patterns */
    if (allout_len > 400) {
        int repeat_found = 0;
        for (size_t lag = 2; lag < 200; lag++) {
            int match = 1;
            for (size_t i = 0; i < lag && allout_len - lag - i > 0; i++) {
                if (fabsf(allout[allout_len - 1 - i] - allout[allout_len - 1 - lag - i]) > 1e-6f) {
                    match = 0;
                    break;
                }
            }
            if (match && lag > 2) {
                printf("REPETITION DETECTED at lag=%zu\n", lag);
                repeat_found = 1;
                break;
            }
        }
        if (!repeat_found)
            printf("No obvious repetition in tail\n");
    }

    /* Print last 50 samples */
    printf("\nLast 50 output samples:\n");
    for (size_t i = (allout_len > 50 ? allout_len - 50 : 0); i < allout_len; i++)
        printf("  [%3zu] %12.8f\n", i, allout[i]);

    /* Also do a reference: oneshot processing */
    {
        size_t idone, odone;
        float *ref = malloc(48000 * sizeof(float));
        err = soxr_oneshot(irate, orate, ch, inbuf, total_in, &idone, ref, 48000, &odone, &io, &q, NULL);
        assert(!err);
        printf("\nReference oneshot: %zu output samples\n", odone);

        /* Compare */
        printf("\nLast 50 reference samples:\n");
        for (size_t i = (odone > 50 ? odone - 50 : 0); i < odone; i++)
            printf("  [%3zu] %12.8f\n", i, ref[i]);

        /* Check if stream output matches reference */
        size_t compare_len = allout_len < odone ? allout_len : odone;
        double max_diff = 0;
        for (size_t i = 0; i < compare_len; i++) {
            double d = fabs((double)allout[i] - (double)ref[i]);
            if (d > max_diff) max_diff = d;
        }
        printf("Max diff vs oneshot (first %zu samples): %g\n", compare_len, max_diff);

        free(ref);
    }

    free(inbuf);
    free(outbuf);
    free(allout);
    soxr_delete(s);
    return 0;
}
