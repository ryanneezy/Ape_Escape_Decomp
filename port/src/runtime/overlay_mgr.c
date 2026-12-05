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

/* File-ID → overlay name mapping, extracted from D_800AFB10_modeTable (main.c)
 * and the GAME_MODE_* comments in game.h. File IDs are indices into KKIIDDZZ.HED. */
static const struct { int fid; const char *name; } fileid_to_overlay[] = {
    { 384, "cutscene" },        /* bns.000000 */
    { 385, "boot" },            /* bns.007000 — GAME_MODE_BOOT */
    { 386, "title" },           /* bns.009800 — GAME_MODE_TITLE */
    { 387, "sound_test" },      /* bns.00B800 */
    { 388, "stage0_demo" },     /* bns.00C800 */
    { 390, "memory_card" },     /* bns.00E000 — GAME_MODE_CARD_FILES */
    { 391, "results" },         /* bns.01D800 */
    { 392, "briefing" },        /* bns.021800 */
    { 393, "level_select" },    /* bns.027800 */
    { 394, "game_over" },       /* bns.02B800 */
    { 395, "new_gadget" },      /* bns.02D000 */
    { 427, "galaxy_monkey" },   /* bns.0C4800 */
    { 428, "fmv_player" },      /* bns.0CF000 */
    { 429, "monkey_book" },     /* bns.0D2000 */
    { 430, "credits" },         /* bns.0D5000 */
    { 431, "notice_screen" },   /* bns.0D8000 */
    { 0,   NULL },
};

void overlay_mgr_on_load(int file_id, psx_addr_t dest) {
    (void)dest;
    if (!overlay_mgr_ready) return;

    for (int i = 0; fileid_to_overlay[i].name; i++) {
        if (fileid_to_overlay[i].fid == file_id) {
            overlay_mgr_set_by_name(fileid_to_overlay[i].name);
            return;
        }
    }
}
