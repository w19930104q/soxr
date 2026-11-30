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
    
    /* Generate a distinctive test signal - impulse at sample 2000 */
    float *inbuf = calloc(total_in, sizeof(float));
    inbuf[2000] = 1.0f;  /* impulse */
    
    /* Oneshot reference */
    size_t ref_idone, ref_odone;
    float *ref = malloc(48000 * sizeof(float));
    soxr_t sref = soxr_create(irate, orate, 1, &err, &io, &q, NULL);
    err = soxr_process(sref, inbuf, total_in, &ref_idone, ref, 48000, &ref_odone);
    size_t f1, f2;
    err = soxr_process(sref, NULL, 0, NULL, ref+ref_odone, 48000-ref_odone, &f1);
    err = soxr_process(sref, NULL, 0, NULL, ref+ref_odone+f1, 48000-ref_odone-f1, &f2);
    size_t ref_total = ref_odone + f1 + f2;
    printf("Ref total: %zu (normal=%zu flush1=%zu flush2=%zu)\n", ref_total, ref_odone, f1, f2);
    soxr_delete(sref);
    
    /* Streaming: chunks 700, 700, 3400 with small output buf */
    soxr_t s = soxr_create(irate, orate, 1, &err, &io, &q, NULL);
    
    float *allout = calloc(48000, sizeof(float));
    float *tmp = malloc(48000 * sizeof(float));
    size_t allout_len = 0;
    size_t *chunk_boundaries = malloc(100 * sizeof(size_t));
    int num_chunks = 0;
    size_t offset = 0;
    
    size_t chunks[] = {700, 700, 3400};
    for (int c = 0; c < 3; c++) {
        size_t remaining = chunks[c];
        while (remaining > 0) {
            size_t ilen = remaining < 300 ? remaining : 300;
            size_t idone, odone;
            err = soxr_process(s, inbuf + offset, ilen, &idone, tmp, 200, &odone);
            assert(!err);
            if (odone > 0) {
                memcpy(allout + allout_len, tmp, odone * sizeof(float));
                allout_len += odone;
                chunk_boundaries[num_chunks++] = allout_len;
            }
            remaining -= idone;
            offset += idone;
        }
    }
    
    /* Two flushes */
    for (int flush = 0; flush < 2; flush++) {
        size_t idone, odone;
        err = soxr_process(s, NULL, 0, &idone, tmp, 200, &odone);
        assert(!err);
        if (odone > 0) {
            memcpy(allout + allout_len, tmp, odone * sizeof(float));
            allout_len += odone;
            chunk_boundaries[num_chunks++] = allout_len;
        }
    }
    
    printf("Stream total: %zu in %d chunks\n", allout_len, num_chunks);
    
    /* Check for duplicate samples anywhere in output */
    /* For each pair of samples (i, j) with i < j, check if they match */
    int dup_count = 0;
    for (size_t i = 0; i < allout_len; i++) {
        for (size_t j = i + 10; j < allout_len; j++) {
            if (fabsf(allout[i] - allout[j]) > 1e-6f) continue;
            /* Check if following samples also match (run of at least 5) */
            int run = 1;
            for (size_t k = 1; k < 15 && i+k < allout_len && j+k < allout_len; k++) {
                if (fabsf(allout[i+k] - allout[j+k]) < 1e-6f) run++;
                else break;
            }
            if (run >= 10 && fabsf(allout[i]) > 1e-8f) {
                printf("DUPLICATE RUN: [%zu..%zu] == [%zu..%zu] (len=%d)\n",
                       i, i+run-1, j, j+run-1, run);
                dup_count++;
                if (dup_count >= 5) goto done_dup;
                i += run; /* skip ahead */
                break; /* break inner loop */
            }
        }
    }
done_dup:
    if (dup_count == 0) printf("No duplicate runs found\n");
    
    /* Also check for reversed segments */
    int rev_count = 0;
    for (size_t i = 0; i + 20 < allout_len; i++) {
        for (size_t j = i + 20; j + 20 < allout_len; j++) {
            int match = 1;
            for (int k = 0; k < 15; k++) {
                if (fabsf(allout[i+k] - allout[j+14-k]) > 1e-6f) {
                    match = 0;
                    break;
                }
            }
            if (match && fabsf(allout[i]) > 1e-8f) {
                printf("REVERSED: [%zu..%zu] reverse of [%zu..%zu]\n",
                       i, i+14, j, j+14);
                rev_count++;
                if (rev_count >= 3) goto done_rev;
            }
        }
    }
done_rev:
    if (rev_count == 0) printf("No reversed segments found\n");
    
    /* Print chunk boundaries and check for patterns near boundaries */
    printf("\nChunk boundaries:");
    for (int c = 0; c < num_chunks; c++)
        printf(" %zu", chunk_boundaries[c]);
    printf("\n");
    
    /* Show samples around each boundary */
    for (int c = 0; c < num_chunks && c < 10; c++) {
        size_t b = chunk_boundaries[c];
        printf("\nAround boundary %d (pos %zu):\n", c, b);
        for (size_t i = (b > 5 ? b - 5 : 0); i < b + 5 && i < allout_len; i++)
            printf("  [%3zu] %12.8f\n", i, allout[i]);
    }
    
    free(inbuf);
    free(ref);
    free(allout);
    free(tmp);
    free(chunk_boundaries);
    soxr_delete(s);
    return 0;
}
