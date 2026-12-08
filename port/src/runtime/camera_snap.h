/* camera_snap.h: per-tick camera snapshot for frame interpolation (T60).
 *
 * Camera_LookAt sets the GTE rotation matrix + translation vector;
 * Camera_SetGeomScreen sets the projection distance.  The snapshot
 * captures these per tick so the renderer can interpolate between
 * two consecutive ticks at display rate. */
#ifndef CAMERA_SNAP_H
#define CAMERA_SNAP_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    int16_t  rot[3][3];     /* GTE rotation matrix (R11..R33) */
    int32_t  trans[3];      /* GTE translation vector (TRX/TRY/TRZ) */
    int32_t  geom_screen;   /* projection distance (H register) */
    uint16_t room;          /* current room id (cut detection) */
    int      event_cam;     /* nonzero when an event camera is active */
    int      valid;         /* nonzero after first capture */
} CameraSnap;

typedef struct {
    CameraSnap snaps[2];
    int current;            /* index being written (0 or 1) */
    int cut_detected;       /* set when interpolation should be skipped */
} CameraSnapRing;

void camera_snap_init(CameraSnapRing *ring);

/* Begin a new tick. */
void camera_snap_begin_tick(CameraSnapRing *ring);

/* Capture the current camera state from the view matrix and game globals. */
void camera_snap_capture(CameraSnapRing *ring,
                         const int16_t rot[3][3], const int32_t trans[3],
                         int32_t geom_screen,
                         uint16_t room, int event_cam_active);

/* End tick: swap slots, run cut detection. */
void camera_snap_end_tick(CameraSnapRing *ring);

/* Get the interpolated camera at factor t (0 = previous tick, 1 = current).
 * If a cut was detected, t is forced to 1.0 (snap to current). */
void camera_snap_interpolate(const CameraSnapRing *ring, float t, CameraSnap *out);

/* True if interpolation should be skipped this frame. */
int camera_snap_is_cut(const CameraSnapRing *ring);

/* Get the previous and current snapshots directly (for the renderer). */
const CameraSnap *camera_snap_prev(const CameraSnapRing *ring);
const CameraSnap *camera_snap_current(const CameraSnapRing *ring);

#ifdef __cplusplus
}
#endif
#endif /* CAMERA_SNAP_H */
