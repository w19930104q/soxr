#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <assert.h>
#include "../src/soxr.h"

static const float *g_inbuf;
static size_t g_inpos, g_inlen;

static size_t input_fn(void *state, void const **data, size_t req) {
    size_t avail = g_inlen - g_inpos;
    size_t n = avail < req ? avail : req;
    *data = g_inbuf + g_inpos;
    g_inpos += n;
    if (n == 0) *data = NULL;
    return n;
}

int main() {
    double irate = 48000, orate = 44100;
    unsigned ch = 1;
    size_t total_in = 4800;

    soxr_error_t err;
    soxr_io_spec_t io = soxr_io_spec(SOXR_FLOAT32_I, SOXR_FLOAT32_I);
    soxr_quality_spec_t q = soxr_quality_spec(SOXR_HQ, 0);

    float *inbuf = malloc(total_in * sizeof(float));
    for (size_t i = 0; i < total_in; i++)
        inbuf[i] = sinf(2.0f * 3.14159265f * 440.0f * i / irate) * 0.5f;

    g_inbuf = inbuf;
    g_inpos = 0;
    g_inlen = total_in;

    soxr_t s = soxr_create(irate, orate, ch, &err, &io, &q, NULL);
    assert(s && !err);
    soxr_set_input_fn(s, input_fn, NULL, 0);

    /* Reference oneshot */
    size_t idone, ref_odone;
    float *ref = malloc(48000 * sizeof(float));
    soxr_t sref = soxr_create(irate, orate, ch, &err, &io, &q, NULL);
    assert(sref && !err);
    err = soxr_process(sref, inbuf, total_in, NULL, ref, 48000, &ref_odone);
    /* flush reference */
    size_t ref_odone2;
    err = soxr_process(sref, NULL, 0, NULL, ref + ref_odone, 48000 - ref_odone, &ref_odone2);
    ref_odone += ref_odone2;
    /* second flush */
    err = soxr_process(sref, NULL, 0, NULL, ref + ref_odone, 48000 - ref_odone, &ref_odone2);
    ref_odone += ref_odone2;
    printf("Reference (process): %zu output samples total\n", ref_odone);

    /* Now pull-based: repeatedly call soxr_output */
    float *allout = malloc(48000 * sizeof(float));
    size_t allout_len = 0;
    float *tmp = malloc(48000 * sizeof(float));

    int pulls = 0;
    while (1) {
        size_t odone;
        odone = soxr_output(s, tmp, 200);
        pulls++;
        if (odone == 0 && soxr_error(s)) {
            printf("Error after %d pulls: %s\n", pulls, soxr_error(s));
            break;
        }
        if (odone == 0) break;
        memcpy(allout + allout_len, tmp, odone * sizeof(float));
        allout_len += odone;
    }

    printf("Pull-based: %zu output samples, %d pulls\n", allout_len, pulls);

    /* Compare */
    size_t compare_len = allout_len < ref_odone ? allout_len : ref_odone;
    double max_diff = 0;
    size_t first_diff = 0;
    for (size_t i = 0; i < compare_len; i++) {
        double d = fabs((double)allout[i] - (double)ref[i]);
        if (d > max_diff) { max_diff = d; first_diff = i; }
    }
    printf("Max diff vs ref: %g at sample %zu\n", max_diff, first_diff);

    if (allout_len < ref_odone)
        printf("MISSING %zu samples from pull-based\n", ref_odone - allout_len);
    if (allout_len > ref_odone)
        printf("EXTRA %zu samples in pull-based\n", allout_len - ref_odone);

    /* Show tail comparison */
    if (allout_len > 20 && ref_odone > 20) {
        printf("\nLast 20 pull-based:\n");
        for (size_t i = allout_len - 20; i < allout_len; i++)
            printf("  [%3zu] %12.8f\n", i, allout[i]);
        printf("Last 20 reference:\n");
        size_t rstart = ref_odone > 20 ? ref_odone - 20 : 0;
        for (size_t i = rstart; i < ref_odone; i++)
            printf("  [%3zu] %12.8f\n", i, ref[i]);
    }

    free(inbuf);
    free(ref);
    free(allout);
    free(tmp);
    soxr_delete(s);
    soxr_delete(sref);
    return 0;
}
