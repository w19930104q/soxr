#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <assert.h>
#include "../src/soxr.h"

/* Test with various quality levels and check for tail duplication */
void test_tail(double irate, double orate, int quality, size_t total_in, 
               size_t *chunks, int nchunks, size_t olen_flush) {
    soxr_error_t err;
    soxr_io_spec_t io = soxr_io_spec(SOXR_FLOAT32_I, SOXR_FLOAT32_I);
    soxr_quality_spec_t q = soxr_quality_spec(quality, 0);
    
    /* Reference: oneshot */
    float *inbuf = malloc(total_in * sizeof(float));
    for (size_t i = 0; i < total_in; i++)
        inbuf[i] = sinf(2.0f * 3.14159265f * 440.0f * i / irate) * 0.5f;
    
    size_t ref_idone, ref_odone;
    float *ref = malloc(48000 * sizeof(float));
    soxr_t sref = soxr_create(irate, orate, 1, &err, &io, &q, NULL);
    err = soxr_process(sref, inbuf, total_in, &ref_idone, ref, 48000, &ref_odone);
    size_t f1, f2;
    err = soxr_process(sref, NULL, 0, NULL, ref+ref_odone, 48000-ref_odone, &f1);
    err = soxr_process(sref, NULL, 0, NULL, ref+ref_odone+f1, 48000-ref_odone-f1, &f2);
    size_t ref_total = ref_odone + f1 + f2;
    soxr_delete(sref);
    
    /* Stream: feed chunks then flush twice */
    soxr_t s = soxr_create(irate, orate, 1, &err, &io, &q, NULL);
    assert(s && !err);
    
    float *allout = malloc(48000 * sizeof(float));
    float *tmp = malloc(48000 * sizeof(float));
    size_t allout_len = 0;
    size_t offset = 0;
    
    for (int c = 0; c < nchunks; c++) {
        size_t remaining = chunks[c];
        size_t chunk_offset = 0;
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
    
    /* Two flushes with flush-sized buffers */
    for (int flush = 0; flush < 2; flush++) {
        size_t idone, odone;
        err = soxr_process(s, NULL, 0, &idone, tmp, olen_flush, &odone);
        assert(!err);
        memcpy(allout + allout_len, tmp, odone * sizeof(float));
        allout_len += odone;
    }
    
    /* Check for duplication: sliding window autocorrelation */
    int dup_found = 0;
    if (allout_len > 100) {
        for (size_t lag = 5; lag < 300; lag++) {
            int match_count = 0;
            size_t start = allout_len > lag * 3 ? allout_len - lag * 3 : lag;
            for (size_t i = start; i + lag < allout_len; i++) {
                if (fabsf(allout[i] - allout[i+lag]) < 1e-7f)
                    match_count++;
            }
            size_t total = allout_len - start - lag;
            if (total > 20 && match_count > total * 0.95) {
                printf("  QUALITY=%d: REPETITION lag=%zu (match=%zu/%zu=%.1f%%)\n",
                       quality, lag, match_count, total, 100.0*match_count/total);
                dup_found = 1;
                break;
            }
        }
    }
    
    /* Compare with reference */
    size_t cmp = allout_len < ref_total ? allout_len : ref_total;
    double maxd = 0;
    size_t maxd_pos = 0;
    for (size_t i = 0; i < cmp; i++) {
        double d = fabs((double)allout[i] - (double)ref[i]);
        if (d > maxd) { maxd = d; maxd_pos = i; }
    }
    
    printf("  QUALITY=%d: stream=%zu ref=%zu max_diff=%.6f @ %zu %s\n",
           quality, allout_len, ref_total, maxd, maxd_pos,
           dup_found ? "(DUP!)" : "");
    
    if (allout_len != ref_total)
        printf("    LENGTH MISMATCH: stream=%zu vs ref=%zu\n", allout_len, ref_total);
    
    free(inbuf);
    free(ref);
    free(allout);
    free(tmp);
    soxr_delete(s);
}

int main() {
    size_t chunks[] = {700, 700, 3400};
    
    printf("=== 48000->44100, chunks=700,700,3400, small buffers ===\n");
    test_tail(48000, 44100, SOXR_HQ, 4800, chunks, 3, 4096);
    test_tail(48000, 44100, SOXR_VHQ, 4800, chunks, 3, 4096);
    test_tail(48000, 44100, SOXR_LQ, 4800, chunks, 3, 4096);
    
    printf("\n=== With even smaller flush buffer ===\n");
    test_tail(48000, 44100, SOXR_HQ, 4800, chunks, 3, 200);
    test_tail(48000, 44100, SOXR_VHQ, 4800, chunks, 3, 200);
    
    printf("\n=== 44100->48000 ===\n");
    test_tail(44100, 48000, SOXR_HQ, 4410, chunks, 3, 4096);
    test_tail(44100, 48000, SOXR_HQ, 4410, chunks, 3, 200);
    
    return 0;
}
