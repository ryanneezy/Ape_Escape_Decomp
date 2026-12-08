/* camera_snap.c: per-tick camera snapshot for frame interpolation (T60). */
#include "camera_snap.h"
#include "interp_identity.h"
#include <string.h>
#include <math.h>

#define CUT_TRANS_THRESHOLD (500 * 500)

void camera_snap_init(CameraSnapRing *ring) {
    memset(ring, 0, sizeof(*ring));
}

void camera_snap_begin_tick(CameraSnapRing *ring) {
    CameraSnap *s = &ring->snaps[ring->current];
    s->valid = 0;
}

void camera_snap_capture(CameraSnapRing *ring,
                         const int16_t rot[3][3], const int32_t trans[3],
                         int32_t geom_screen,
                         uint16_t room, int event_cam_active) {
    CameraSnap *s = &ring->snaps[ring->current];
    memcpy(s->rot, rot, sizeof(s->rot));
    memcpy(s->trans, trans, sizeof(s->trans));
    s->geom_screen = geom_screen;
    s->room = room;
    s->event_cam = event_cam_active;
    s->valid = 1;
}

void camera_snap_end_tick(CameraSnapRing *ring) {
    const CameraSnap *cur = &ring->snaps[ring->current];
    const CameraSnap *prev = &ring->snaps[ring->current ^ 1];

    ring->cut_detected = 0;

    if (!cur->valid || !prev->valid) {
        ring->cut_detected = 1;
    } else {
        /* Room change. */
        if (cur->room != prev->room)
            ring->cut_detected = 1;

        /* Event camera state change. */
        if (cur->event_cam != prev->event_cam)
            ring->cut_detected = 1;

        /* Large translation jump. */
        if (!ring->cut_detected) {
            int64_t dx = (int64_t)cur->trans[0] - prev->trans[0];
            int64_t dy = (int64_t)cur->trans[1] - prev->trans[1];
            int64_t dz = (int64_t)cur->trans[2] - prev->trans[2];
            int64_t dist_sq = dx * dx + dy * dy + dz * dz;
            if (dist_sq > CUT_TRANS_THRESHOLD)
                ring->cut_detected = 1;
        }
    }

    ring->current ^= 1;
}

void camera_snap_interpolate(const CameraSnapRing *ring, float t, CameraSnap *out) {
    const CameraSnap *prev = &ring->snaps[ring->current];      /* after swap: current IS prev */
    const CameraSnap *cur  = &ring->snaps[ring->current ^ 1];  /* after swap: other IS cur */

    if (ring->cut_detected || !prev->valid || !cur->valid || t >= 1.0f) {
        *out = *cur;
        return;
    }
    if (t <= 0.0f) {
        *out = *prev;
        return;
    }

    interp_lerp_rot(out->rot, prev->rot, cur->rot, t);
    interp_lerp_trans(out->trans, prev->trans, cur->trans, t);
    out->geom_screen = (int32_t)roundf((float)prev->geom_screen * (1.0f - t) +
                                        (float)cur->geom_screen * t);
    out->room = cur->room;
    out->event_cam = cur->event_cam;
    out->valid = 1;
}

int camera_snap_is_cut(const CameraSnapRing *ring) {
    return ring->cut_detected;
}

const CameraSnap *camera_snap_prev(const CameraSnapRing *ring) {
    return &ring->snaps[ring->current];
}

const CameraSnap *camera_snap_current(const CameraSnapRing *ring) {
    return &ring->snaps[ring->current ^ 1];
}
