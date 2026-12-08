/* interp_state.c: global interpolation state (T60/T60b). */
#include "interp_state.h"
#include <string.h>

InterpState g_interp;

void interp_state_init(void) {
    memset(&g_interp, 0, sizeof(g_interp));
    camera_snap_init(&g_interp.camera);
    tick_ring_init(&g_interp.draws);
}

void interp_state_begin_tick(void) {
    AeInterpMode mode = ae_interp_mode();
    g_interp.enabled = (mode != AE_INTERP_OFF) && !ae_vanilla_mode();

    if (g_interp.enabled) {
        camera_snap_begin_tick(&g_interp.camera);
        if (mode == AE_INTERP_FULL)
            tick_ring_begin_tick(&g_interp.draws);
    }
}

void interp_state_end_tick(void) {
    if (!g_interp.enabled) return;

    AeInterpMode mode = ae_interp_mode();
    camera_snap_end_tick(&g_interp.camera);
    if (mode == AE_INTERP_FULL)
        tick_ring_end_tick(&g_interp.draws);
}

void interp_state_set_t(float t) {
    g_interp.interp_t = t;
}

void interp_state_add_draw(const int16_t rot[3][3], const int32_t trans[3],
                           uint32_t vert_addr, uint32_t call_site) {
    if (!g_interp.enabled || ae_interp_mode() != AE_INTERP_FULL)
        return;

    /* Skip HUD/2D draws: identity rotation with zero translation. */
    if (trans[0] == 0 && trans[1] == 0 && trans[2] == 0) {
        int is_ident = 1;
        for (int r = 0; r < 3 && is_ident; r++)
            for (int c = 0; c < 3; c++)
                if (rot[r][c] != ((r == c) ? 0x1000 : 0)) { is_ident = 0; break; }
        if (is_ident)
            return;
    }

    InterpIdentity id;
    interp_identity_fill(&id, rot, trans, vert_addr, call_site);
    tick_ring_add_draw(&g_interp.draws, &id);
}

void interp_state_capture_camera(const int16_t rot[3][3], const int32_t trans[3],
                                 int32_t geom_screen,
                                 uint16_t room, int event_cam_active) {
    if (!g_interp.enabled) return;
    camera_snap_capture(&g_interp.camera, rot, trans, geom_screen,
                        room, event_cam_active);
}

void interp_state_get_camera(CameraSnap *out) {
    if (!g_interp.enabled) {
        /* No interpolation: return the latest camera. */
        const CameraSnap *cur = camera_snap_current(&g_interp.camera);
        if (cur->valid)
            *out = *cur;
        else
            memset(out, 0, sizeof(*out));
        return;
    }
    camera_snap_interpolate(&g_interp.camera, g_interp.interp_t, out);
}
