#include "native/gamethread.h"
#include "native/perf_signpost.h"

#include <pthread.h>
#include <stdatomic.h>
#include <stdlib.h>
#include <string.h>

/*
 * Game thread / host synchronisation via two semaphores (condition variables):
 *
 *   game_may_run:  signalled by the host when the game thread should wake
 *   host_may_run:  signalled by the game thread when it yields (VSync / exit)
 *
 * Flow per vblank:
 *   Host calls rt_step_vblank()
 *     -> signals game_may_run, waits on host_may_run
 *   Game thread wakes
 *     -> runs vblank callback
 *     -> if remaining vblanks > 0, signals host_may_run and waits again
 *     -> if remaining == 0, the game thread runs until the next rt_vsync()
 *        call, then signals host_may_run
 */

static pthread_mutex_t mtx = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t  game_may_run = PTHREAD_COND_INITIALIZER;
static pthread_cond_t  host_may_run = PTHREAD_COND_INITIALIZER;

static pthread_t       game_tid;
static int             game_started;

static rt_vblank_cb    vblank_cb;
static rt_tick_cb      tick_cb;
static rt_game_entry   game_entry;
static void           *game_arg;

static atomic_uint_fast64_t tick_count;
static atomic_uint_fast64_t vbl_count;
static atomic_int           finished;

/* How many vblanks the game thread still needs before resuming game code. */
static int                  vblanks_remaining;
/* Whether the game thread is waiting inside rt_vsync. */
static int                  game_waiting;
/* Whether the host is waiting for the game to yield. */
static int                  host_waiting;

static uint64_t             pause_at_tick;

void rt_set_vblank_callback(rt_vblank_cb cb) { vblank_cb = cb; }
void rt_set_tick_callback(rt_tick_cb cb)     { tick_cb = cb; }

static void *game_thread_fn(void *unused)
{
    (void)unused;

    /* The game thread starts blocked: it waits for the first rt_step_vblank(). */
    pthread_mutex_lock(&mtx);
    game_waiting = 1;
    vblanks_remaining = 1; /* need one vblank to begin */
    if (host_waiting)
        pthread_cond_signal(&host_may_run);
    while (vblanks_remaining > 0)
        pthread_cond_wait(&game_may_run, &mtx);
    game_waiting = 0;
    pthread_mutex_unlock(&mtx);

    game_entry(game_arg);

    pthread_mutex_lock(&mtx);
    atomic_store(&finished, 1);
    if (host_waiting)
        pthread_cond_signal(&host_may_run);
    pthread_mutex_unlock(&mtx);
    return NULL;
}

void rt_start(rt_game_entry entry, void *arg)
{
    game_entry = entry;
    game_arg = arg;
    atomic_store(&tick_count, 0);
    atomic_store(&vbl_count, 0);
    atomic_store(&finished, 0);
    vblanks_remaining = 0;
    game_waiting = 0;
    host_waiting = 0;
    pause_at_tick = 0;
    game_started = 1;
    {
        pthread_attr_t attr;
        pthread_attr_init(&attr);
        pthread_attr_setstacksize(&attr, 8 * 1024 * 1024);
        pthread_create(&game_tid, &attr, game_thread_fn, NULL);
        pthread_attr_destroy(&attr);
    }
}

void rt_vsync(int n)
{
    if (n < 1) n = 1;

    atomic_fetch_add(&tick_count, 1);

    pthread_mutex_lock(&mtx);
    vblanks_remaining = n;
    game_waiting = 1;

    if (host_waiting)
        pthread_cond_signal(&host_may_run);

    /* Block until the host has stepped enough vblanks. */
    while (vblanks_remaining > 0 && !atomic_load(&finished))
        pthread_cond_wait(&game_may_run, &mtx);

    if (atomic_load(&finished)) {
        pthread_mutex_unlock(&mtx);
        pthread_exit(NULL);
    }

    /* If we hit a pause-at-tick, block until the host resumes us. */
    while (pause_at_tick != 0 && atomic_load(&tick_count) >= pause_at_tick && vblanks_remaining == 0)
        pthread_cond_wait(&game_may_run, &mtx);

    game_waiting = 0;
    pthread_mutex_unlock(&mtx);
}

void rt_step_vblank(void)
{
    if (atomic_load(&finished))
        return;

    pthread_mutex_lock(&mtx);

    /* Wait until the game thread is blocked in rt_vsync (or finished). */
    host_waiting = 1;
    while (!game_waiting && !atomic_load(&finished))
        pthread_cond_wait(&host_may_run, &mtx);
    host_waiting = 0;

    if (atomic_load(&finished)) {
        pthread_mutex_unlock(&mtx);
        return;
    }

    atomic_fetch_add(&vbl_count, 1);

    /* Run the vblank callback on the game thread's behalf (but it's safe here
       because the game thread is blocked and we own the game state). */
    if (vblank_cb)
        vblank_cb();

    vblanks_remaining--;

    if (vblanks_remaining <= 0) {
        /* The game thread's VSync is satisfied — wake it and wait for it to
           yield again (the next rt_vsync call or thread exit). */
        game_waiting = 0;
        host_waiting = 1;
        perf_signpost_begin(PERF_TICK);
        pthread_cond_signal(&game_may_run);

        while (!game_waiting && !atomic_load(&finished))
            pthread_cond_wait(&host_may_run, &mtx);
        host_waiting = 0;
        perf_signpost_end(PERF_TICK);

        /* The game completed a tick — fire the tick callback while we still
           own the game state (game thread is blocked in rt_vsync). */
        if (tick_cb && !atomic_load(&finished))
            tick_cb(atomic_load(&tick_count), atomic_load(&vbl_count));
    } else {
        /* More vblanks needed; just signal host_may_run so rt_step_vblank
           returns to the caller, who will call us again. */
    }

    pthread_mutex_unlock(&mtx);
}

void rt_run_until_tick(uint64_t tick)
{
    while (atomic_load(&tick_count) < tick && !atomic_load(&finished))
        rt_step_vblank();
}

void rt_pause_at_tick(uint64_t tick)
{
    pthread_mutex_lock(&mtx);
    pause_at_tick = tick;
    pthread_mutex_unlock(&mtx);
}

uint64_t rt_tick_count(void)  { return atomic_load(&tick_count); }
uint64_t rt_vblank_count(void){ return atomic_load(&vbl_count); }
int      rt_finished(void)    { return atomic_load(&finished); }

void rt_shutdown(void)
{
    if (!game_started)
        return;

    /* If the game thread is still alive and waiting, unblock it so it can
       finish. We set finished so rt_vsync and rt_step_vblank no-op. */
    pthread_mutex_lock(&mtx);
    atomic_store(&finished, 1);
    vblanks_remaining = 0;
    pause_at_tick = 0;
    pthread_cond_signal(&game_may_run);
    pthread_mutex_unlock(&mtx);

    pthread_join(game_tid, NULL);
    game_started = 0;
}
