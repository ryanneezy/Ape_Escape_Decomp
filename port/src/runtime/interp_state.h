/* interp_state.h: global interpolation state shared between GTE, camera, and renderer (T60/T60b).
 *
 * Singleton accessed by:
 *   - GTE (gte.c): records draw identities after RTPS/RTPT
 *   - Camera hooks (camera.c): captures camera snapshots
 *   - App shell: drives tick begin/end, queries interpolation data
 *   - Renderer: reads interpolated camera for re-projection */
#ifndef INTERP_STATE_H
#define INTERP_STATE_H

#include "camera_snap.h"
#include "tick_ring.h"
#include "native/port_settings.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    CameraSnapRing camera;
    TickRing       draws;
    float          interp_t;    /* current interpolation factor 0..1 */
    int            enabled;     /* nonzero when interpolation mode != off */
} InterpState;

/* Global singleton. */
extern InterpState g_interp;

/* Initialize all interpolation state. */
void interp_state_init(void);

/* Called at the start of each game tick (before game logic runs). */
void interp_state_begin_tick(void);

/* Called at the end of each game tick (after game logic, before render). */
void interp_state_end_tick(void);

/* Set the interpolation factor for the current display frame. */
void interp_state_set_t(float t);

/* Record a draw identity from the GTE (called from RTPS/RTPT).
 * call_site: return address of the game code that invoked the GTE command. */
void interp_state_add_draw(const int16_t rot[3][3], const int32_t trans[3],
                           uint32_t vert_addr, uint32_t call_site);

/* Notify of camera capture (called from Camera_LookAt APE_NATIVE hook).
 * rot: 3x3 rotation matrix (row-major int16_t, 1.3.12 fixed point).
 * trans: 3-element translation vector. geom_screen: projection distance (H). */
void interp_state_capture_camera(const int16_t rot[3][3], const int32_t trans[3],
                                 int32_t geom_screen,
                                 uint16_t room, int event_cam_active);

/* Get the interpolated camera for the current display frame. */
void interp_state_get_camera(CameraSnap *out);

#ifdef __cplusplus
}
#endif
#endif /* INTERP_STATE_H */
