#include "bench.h"
#include <string.h>
#include <stdlib.h>

#ifdef __APPLE__
#include <mach/mach_time.h>
static uint64_t now_us(void) {
    static mach_timebase_info_data_t tbi;
    if (tbi.denom == 0) mach_timebase_info(&tbi);
    return mach_absolute_time() * tbi.numer / tbi.denom / 1000;
}
#else
#include <time.h>
static uint64_t now_us(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000000 + ts.tv_nsec / 1000;
}
#endif

static uint64_t ring[BENCH_RING_SIZE];
static uint32_t ring_pos;
static uint32_t ring_count;
static uint64_t frame_start;

void bench_init(void) {
    memset(ring, 0, sizeof(ring));
    ring_pos = 0;
    ring_count = 0;
    frame_start = 0;
}

void bench_frame_begin(void) {
    frame_start = now_us();
}

void bench_frame_end(void) {
    if (frame_start == 0) return;
    uint64_t elapsed = now_us() - frame_start;
    bench_record_us(elapsed);
    frame_start = 0;
}

void bench_record_us(uint64_t us) {
    ring[ring_pos] = us;
    ring_pos = (ring_pos + 1) % BENCH_RING_SIZE;
    if (ring_count < BENCH_RING_SIZE) ring_count++;
}

static int cmp_u64(const void *a, const void *b) {
    uint64_t va = *(const uint64_t *)a;
    uint64_t vb = *(const uint64_t *)b;
    return (va > vb) - (va < vb);
}

void bench_report(BenchReport *out) {
    memset(out, 0, sizeof(*out));
    if (ring_count == 0) return;

    uint64_t sorted[BENCH_RING_SIZE];
    memcpy(sorted, ring, ring_count * sizeof(uint64_t));

    /* When ring is full, copy from the right position for correct ordering
       — doesn't matter since we sort anyway. */
    qsort(sorted, ring_count, sizeof(uint64_t), cmp_u64);

    uint64_t sum = 0;
    for (uint32_t i = 0; i < ring_count; i++) sum += sorted[i];

    out->avg_ms = (float)sum / (float)ring_count / 1000.0f;
    out->max_ms = (float)sorted[ring_count - 1] / 1000.0f;
    out->frames = ring_count;

    uint32_t p95_idx = (uint32_t)((ring_count - 1) * 95 / 100);
    uint32_t p99_idx = (uint32_t)((ring_count - 1) * 99 / 100);
    out->p95_ms = (float)sorted[p95_idx] / 1000.0f;
    out->p99_ms = (float)sorted[p99_idx] / 1000.0f;
}
