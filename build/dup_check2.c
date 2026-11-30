#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <assert.h>
#include "../src/soxr.h"

int main() {
    double irate = 48000, orate = 44100;
    size_t total_in = 4800;
    
    soxr_error_t err;
    soxr_io_spec_t io = soxr_io_spec(SOXR_FLOAT32_I, SOXR_FLOAT32_I);
    soxr_quality_spec_t q = soxr_quality_spec(SOXR_HQ, 0);
    
    float *inbuf = malloc(total_in * sizeof(float));
    for (size_t i = 0; i < total_in; i++)
        inbuf[i] = sinf(2.0f * 3.14159265f * 440.0f * i / irate) * 0.5f;
    
    /* Reference */
    size_t ref_idone, ref_odone;
    float *ref = malloc(48000 * sizeof(float));
    soxr_t sref = soxr_create(irate, orate, 1, &err, &io, &q, NULL);
    err = soxr_process(sref, inbuf, total_in, &ref_idone, ref, 48000, &ref_odone);
    size_t f1, f2;
    err = soxr_process(sref, NULL, 0, NULL, ref+ref_odone, 48000-ref_odone, &f1);
    err = soxr_process(sref, NULL, 0, NULL, ref+ref_odone+f1, 48000-ref_odone-f1, &f2);
    size_t ref_total = ref_odone + f1 + f2;
    soxr_delete(sref);
    
    /* Test: feed all input in 700,700,3400, then 2 flushes with LARGE buf */
    /* But use small output buf for INPUT processing to simulate "read block small" */
    soxr_t s = soxr_create(irate, orate, 1, &err, &io, &q, NULL);
    
    float *allout = calloc(48000, sizeof(float));
    float *tmp = malloc(48000 * sizeof(float));
    size_t allout_len = 0;
    size_t offset = 0;
    
    size_t chunks[] = {700, 700, 3400};
    for (int c = 0; c < 3; c++) {
        size_t remaining = chunks[c];
        while (remaining > 0) {
            size_t ilen = remaining < 200 ? remaining : 200;
            size_t idone, odone;
            err = soxr_process(s, inbuf + offset, ilen, &idone, tmp, 200, &odone);
            assert(!err);
            memcpy(allout + allout_len, tmp, odone * sizeof(float));
            allout_len += odone;
            remaining -= idone;
            offset += idone;
        }
    }
    
    /* Two flushes with LARGE buffers */
    for (int flush = 0; flush < 2; flush++) {
        size_t idone, odone;
        err = soxr_process(s, NULL, 0, &idone, tmp, 4096, &odone);
        printf("Flush %d: odone=%zu\n", flush+1, odone);
        memcpy(allout + allout_len, tmp, odone * sizeof(float));
        allout_len += odone;
        if (odone == 0) break;
    }
    
    printf("Stream total: %zu, Ref total: %zu\n", allout_len, ref_total);
    
    /* Compare */
    size_t cmp = allout_len < ref_total ? allout_len : ref_total;
    double maxd = 0;
    size_t maxd_pos = 0;
    for (size_t i = 0; i < cmp; i++) {
        double d = fabs((double)allout[i] - (double)ref[i]);
        if (d > maxd) { maxd = d; maxd_pos = i; }
    }
    printf("Max diff: %g at %zu\n", maxd, maxd_pos);
    
    /* Look for duplicated segments in the tail region */
    size_t tail_start = allout_len > 1000 ? allout_len - 1000 : 0;
    printf("\nChecking for duplication in last 1000 samples...\n");
    
    /* Sliding window duplicate detection */
    for (size_t len = 10; len < 300; len++) {
        for (size_t i = tail_start; i + 2*len <= allout_len; i++) {
            int match = 1;
            for (size_t k = 0; k < len; k++) {
                if (fabsf(allout[i+k] - allout[i+len+k]) > 1e-7f) {
                    match = 0;
                    break;
                }
            }
            if (match && fabsf(allout[i]) > 1e-4f) {
                printf("DUPLICATE SEGMENT: [%zu..%zu] == [%zu..%zu] (len=%zu)\n",
                       i, i+len-1, i+len, i+2*len-1, len);
                /* Show first few values */
                for (size_t k = 0; k < 5 && k < len; k++)
                    printf("  A[%zu]=%f  B[%zu]=%f\n", i+k, allout[i+k], i+len+k, allout[i+len+k]);
                goto done;
            }
        }
    }
    printf("No duplicated segments found\n");
done:
    
    /* Also: check if allout[allout_len-tail_len..] repeats earlier */
    /* This would indicate the tail is a copy of part of the normal output */
    
    free(inbuf);
    free(ref);
    free(allout);
    free(tmp);
    soxr_delete(s);
    return 0;
}
