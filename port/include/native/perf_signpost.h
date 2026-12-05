#ifndef PERF_SIGNPOST_H
#define PERF_SIGNPOST_H

typedef enum {
    PERF_TICK,
    PERF_GPU_DECODE,
    PERF_GPU_ENCODE,
    PERF_AUDIO_MIX,
    PERF_CD_READ,
    PERF_COUNT
} PerfCategory;

void perf_signpost_init(void);
void perf_signpost_begin(PerfCategory cat);
void perf_signpost_end(PerfCategory cat);

#endif /* PERF_SIGNPOST_H */
