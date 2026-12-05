/* hal_callbacks.h: VSyncCallback, DrawSyncCallback, CdReadyCallback and the
 * PS1 event system (OpenEvent/EnableEvent/CloseEvent) for the native build.
 *
 * The game thread calls these Psy-Q functions; natively they register callbacks
 * that the virtual-clock driver fires at the right moments. */
#ifndef HAL_CALLBACKS_H
#define HAL_CALLBACKS_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Initialise the callback/event/clock system. Call once at boot. */
void hal_callbacks_init(void);

typedef void (*hal_vsync_cb)(void);
typedef void (*hal_drawsync_cb)(void);
typedef void (*hal_cdready_cb)(uint8_t status, uint8_t *result);

/* Register/replace a callback. Returns the previous one (NULL if none). */
hal_vsync_cb    hal_set_vsync_callback(hal_vsync_cb cb);
hal_drawsync_cb hal_set_drawsync_callback(hal_drawsync_cb cb);
hal_cdready_cb  hal_set_cdready_callback(hal_cdready_cb cb);

/* Fire registered callbacks (called by the virtual clock / frame pacer). */
void hal_fire_vsync(void);
void hal_fire_drawsync(void);
void hal_fire_cdready(uint8_t status, uint8_t *result);
int  hal_has_cdready_callback(void);

/* Root counters (RCnt0..3). The game only calls StopRCnt on all four at init;
 * no actual timer reads are done in the main game code. These are no-ops. */
void hal_rcnt_init(void);

/* PS1 event system. The game uses it only for the SPU DMA completion event.
 * We model events as simple flags. */
#define HAL_MAX_EVENTS 16

int32_t hal_open_event(uint32_t class_id, int32_t spec, int32_t mode, void *func);
void    hal_close_event(int32_t event);
void    hal_enable_event(int32_t event);
void    hal_disable_event(int32_t event);
int32_t hal_test_event(int32_t event);
void    hal_deliver_event(uint32_t class_id, int32_t spec);

/* Critical sections — on the native build these are no-ops since we're
 * single-threaded on the game thread and there are no real interrupts. */

/* Virtual clock state for VSync(n) return values. */
typedef struct {
    uint32_t vblank_count;      /* total vblank ticks since boot */
    uint32_t hcounter;          /* simulated horizontal counter (wraps at 0xFFFF) */
} hal_clock_state;

extern hal_clock_state hal_clock;

/* Advance the virtual clock by one vblank (50 Hz PAL). */
void hal_clock_tick(void);

#ifdef __cplusplus
}
#endif
#endif /* HAL_CALLBACKS_H */
