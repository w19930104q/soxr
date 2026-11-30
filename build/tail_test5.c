#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <assert.h>
#include "../src/soxr.h"
#include "../src/internal.h"

/* Access internal rate_t structure */
typedef struct rate rate_t;
struct rate {
  void const * core;
  double     io_ratio;
  int64_t    samples_in, samples_out;
  int        num_stages, flushing;
  void *    stages;
};

typedef struct stage {
  int        num;
  int        core_flags;
  void * fn;
  void * fifo_data;
  char _pad1[48];
  int        pre;
  int        pre_post;
  int        preload;
  double     out_in_ratio;
  int        input_size;
  int        is_input;
} stage_t;

int main() {
    double irate = 48000, orate = 44100;
    unsigned ch = 1;
    size_t total_in = 4800;

    soxr_error_t err;
    soxr_io_spec_t io = soxr_io_spec(SOXR_FLOAT32_I, SOXR_FLOAT32_I);
    soxr_quality_spec_t q = soxr_quality_spec(SOXR_HQ, 0);
    soxr_t s = soxr_create(irate, orate, ch, &err, &io, &q, NULL);
    assert(s && !err);

    /* Access internal structure */
    /* soxr_t has resamplers array; first resampler is rate_t */
    void **resamplers = *(void***)((char*)s + 88);
    rate_t *r = (rate_t*)resamplers[0];
    printf("num_stages: %d\n", r->num_stages);
    printf("io_ratio: %.10f\n", r->io_ratio);
    printf("samples_in: %ld\n", (long)r->samples_in);

    /* Stage info */
    stage_t *stages = (stage_t*)r->stages;
    for (int i = 0; i <= r->num_stages; i++) {
        printf("Stage %d: pre=%d pre_post=%d preload=%d input_size=%d is_input=%d\n",
               stages[i].num, stages[i].pre, stages[i].pre_post,
               stages[i].preload, stages[i].input_size, stages[i].is_input);
    }

    float *inbuf = malloc(total_in * sizeof(float));
    for (size_t i = 0; i < total_in; i++)
        inbuf[i] = sinf(2.0f * 3.14159265f * 1000.0f * i / irate) * 0.5f;

    float *outbuf = malloc(48000 * sizeof(float));

    /* Feed chunks: 700, 700, 3400 */
    size_t chunks[] = {700, 700, 3400};
    size_t offset = 0;
    for (int c = 0; c < 3; c++) {
        size_t ilen = chunks[c];
        size_t idone, odone;
        err = soxr_process(s, inbuf + offset, ilen, &idone, outbuf, 4096, &odone);
        printf("Chunk %d: in=%zu consumed=%zu out=%zu\n", c, ilen, idone, odone);
        printf("  samples_in=%ld samples_out=%ld flushing=%d\n",
               (long)r->samples_in, (long)r->samples_out, r->flushing);
        offset += idone;
    }

    /* First flush */
    {
        size_t idone, odone;
        err = soxr_process(s, NULL, 0, &idone, outbuf, 4096, &odone);
        printf("Flush 1: out=%zu\n", odone);
        printf("  samples_in=%ld samples_out=%ld flushing=%d\n",
               (long)r->samples_in, (long)r->samples_out, r->flushing);
    }

    /* Second flush */
    {
        size_t idone, odone;
        err = soxr_process(s, NULL, 0, &idone, outbuf, 4096, &odone);
        printf("Flush 2: out=%zu\n", odone);
        printf("  samples_in=%ld samples_out=%ld flushing=%d\n",
               (long)r->samples_in, (long)r->samples_out, r->flushing);
    }

    /* Stage state after flushes */
    for (int i = 0; i <= r->num_stages; i++) {
        printf("Stage %d after: input_size=%d\n", stages[i].num, stages[i].input_size);
    }

    free(inbuf);
    free(outbuf);
    soxr_delete(s);
    return 0;
}
