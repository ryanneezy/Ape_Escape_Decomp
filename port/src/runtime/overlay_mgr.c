/* overlay_mgr.c: tracks which overlay is resident and switches the dispatch
 * sub-table when a new overlay is loaded. */
#include "overlay_mgr.h"
#include <stdio.h>
#include <string.h>

/* From generated dispatch.cpp */
extern int dispatch_overlay_id(const char *name);
extern void dispatch_set_overlay(int id);
extern int dispatch_get_overlay(void);

static int overlay_mgr_ready;

void overlay_mgr_init(void) {
    overlay_mgr_ready = 1;
}

void overlay_mgr_set_by_name(const char *name) {
    if (!overlay_mgr_ready || !name) return;

    int dispatch_id = dispatch_overlay_id(name);
    if (dispatch_id >= 0) {
        dispatch_set_overlay(dispatch_id);
    } else {
        fprintf(stderr, "overlay_mgr: unknown overlay '%s'\n", name);
    }
}

void overlay_mgr_on_load(int file_id, psx_addr_t dest) {
    (void)file_id;
    (void)dest;
    /* Full file-ID-based identification deferred to T16 (game thread boot),
     * when the HED table is loaded from disc and the mapping can be resolved.
     * For now, overlay switching is driven by overlay_mgr_set_by_name(),
     * called from game-mode transitions or the headless boot sequence. */
}
