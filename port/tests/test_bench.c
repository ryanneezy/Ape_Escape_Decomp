#include "../src/runtime/bench.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>

static void test_empty_report(void) {
    bench_init();
    BenchReport r;
    bench_report(&r);
    assert(r.frames == 0);
    assert(r.avg_ms == 0.0f);
    printf("  empty_report: OK\n");
}

static void test_single_frame(void) {
    bench_init();
    bench_record_us(5000); /* 5ms */
    BenchReport r;
    bench_report(&r);
    assert(r.frames == 1);
    assert(fabsf(r.avg_ms - 5.0f) < 0.01f);
    assert(fabsf(r.max_ms - 5.0f) < 0.01f);
    assert(fabsf(r.p95_ms - 5.0f) < 0.01f);
    assert(fabsf(r.p99_ms - 5.0f) < 0.01f);
    printf("  single_frame: OK\n");
}

static void test_known_distribution(void) {
    bench_init();
    /* 100 frames: 90 at 4ms, 5 at 8ms, 4 at 12ms, 1 at 20ms */
    for (int i = 0; i < 90; i++) bench_record_us(4000);
    for (int i = 0; i < 5; i++) bench_record_us(8000);
    for (int i = 0; i < 4; i++) bench_record_us(12000);
    bench_record_us(20000);

    BenchReport r;
    bench_report(&r);
    assert(r.frames == 100);

    /* avg = (90*4 + 5*8 + 4*12 + 20) / 100 = (360+40+48+20)/100 = 4.68 ms */
    assert(fabsf(r.avg_ms - 4.68f) < 0.01f);
    assert(fabsf(r.max_ms - 20.0f) < 0.01f);

    /* p95: index 94 (0-based) in sorted array. 90 entries of 4ms, so idx 94 = 8ms */
    assert(fabsf(r.p95_ms - 8.0f) < 0.01f);

    /* p99: index 98. 90+5+4=99, so idx 98 = 12ms */
    assert(fabsf(r.p99_ms - 12.0f) < 0.01f);

    printf("  known_distribution: OK\n");
}

static void test_ring_overflow(void) {
    bench_init();
    /* Fill ring past capacity — only last BENCH_RING_SIZE entries count */
    for (int i = 0; i < BENCH_RING_SIZE + 50; i++)
        bench_record_us(1000);
    /* One outlier */
    bench_record_us(10000);

    BenchReport r;
    bench_report(&r);
    assert(r.frames == BENCH_RING_SIZE);
    assert(fabsf(r.max_ms - 10.0f) < 0.01f);
    printf("  ring_overflow: OK\n");
}

int main(void) {
    printf("test_bench:\n");
    test_empty_report();
    test_single_frame();
    test_known_distribution();
    test_ring_overflow();
    printf("PASS\n");
    return 0;
}
