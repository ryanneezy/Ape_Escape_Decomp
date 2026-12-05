#ifndef GAMETHREAD_H
#define GAMETHREAD_H

#include <stdint.h>

typedef void (*rt_vblank_cb)(void);
typedef void (*rt_tick_cb)(uint64_t tick, uint64_t vblank);
typedef void (*rt_game_entry)(void *arg);

/* Register the vblank callback (called once per virtual vblank, on the game thread). */
void rt_set_vblank_callback(rt_vblank_cb cb);

/* Register a tick callback (called once per game tick, after the game thread yields). */
void rt_set_tick_callback(rt_tick_cb cb);

/* Start the game thread. entry(arg) runs on it; returns immediately. */
void rt_start(rt_game_entry entry, void *arg);

/* Called from the game thread: block for n virtual vblanks, running the
   registered vblank callback once per vblank before unblocking. */
void rt_vsync(int n);

/* Host-side: advance one virtual vblank. Wakes the game thread if it is
   blocked in rt_vsync and the requested vblank count is satisfied.
   Returns after the game thread blocks again or finishes. */
void rt_step_vblank(void);

/* Host-side: advance vblanks until the game thread has completed `tick` game
   ticks (a tick = the game thread calling rt_vsync after doing a frame of work). */
void rt_run_until_tick(uint64_t tick);

/* Host-side: set a tick at which the game thread should pause (block in rt_vsync)
   until more vblanks are stepped. 0 = no pause. */
void rt_pause_at_tick(uint64_t tick);

/* Returns the current tick count. */
uint64_t rt_tick_count(void);

/* Returns the current vblank count. */
uint64_t rt_vblank_count(void);

/* Returns nonzero if the game thread has exited. */
int rt_finished(void);

/* Tear down the game thread (waits for it to finish). */
void rt_shutdown(void);

#endif /* GAMETHREAD_H */
