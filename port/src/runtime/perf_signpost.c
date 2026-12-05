#include "native/perf_signpost.h"

#ifdef __APPLE__
#include <os/log.h>
#include <os/signpost.h>

static os_log_t s_logs[PERF_COUNT];
static os_signpost_id_t s_ids[PERF_COUNT];

static const char *cat_names[PERF_COUNT] = {
    "tick", "gpu_decode", "gpu_encode", "audio_mix", "cd_read"
};

void perf_signpost_init(void) {
    for (int i = 0; i < PERF_COUNT; i++) {
        s_logs[i] = os_log_create("com.apescape.port", cat_names[i]);
        s_ids[i] = os_signpost_id_generate(s_logs[i]);
    }
}

void perf_signpost_begin(PerfCategory cat) {
    os_signpost_interval_begin(s_logs[cat], s_ids[cat], "interval");
}

void perf_signpost_end(PerfCategory cat) {
    os_signpost_interval_end(s_logs[cat], s_ids[cat], "interval");
}

#else /* !__APPLE__ */

void perf_signpost_init(void) {}
void perf_signpost_begin(PerfCategory cat) { (void)cat; }
void perf_signpost_end(PerfCategory cat) { (void)cat; }

#endif
