#ifndef BENCH_H
#define BENCH_H

#include <stdint.h>

#define BENCH_RING_SIZE 300

typedef struct {
    float avg_ms;
    float p95_ms;
    float p99_ms;
    float max_ms;
    uint32_t frames;
} BenchReport;

void bench_init(void);
void bench_frame_begin(void);
void bench_frame_end(void);
void bench_report(BenchReport *out);

/* For testing: insert a known duration in microseconds. */
void bench_record_us(uint64_t us);

#endif /* BENCH_H */
