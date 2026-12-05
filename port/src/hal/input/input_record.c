/* input_record.c: per-tick input recording and replay (T40).
 *
 * File format: InputRecHeader followed by frame_count InputFrame structs.
 * On replay, input_poll reads from the file instead of the live device. */
#include "input.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ---- Recording state ---- */
static FILE *g_rec_fp;
static uint32_t g_rec_count;

int input_rec_start(const char *path) {
    if (g_rec_fp) return -1;
    g_rec_fp = fopen(path, "wb");
    if (!g_rec_fp) return -1;

    InputRecHeader hdr;
    memset(&hdr, 0, sizeof(hdr));
    hdr.magic = INPUT_REC_MAGIC;
    hdr.version = INPUT_REC_VERSION;
    hdr.frame_count = 0;
    fwrite(&hdr, sizeof(hdr), 1, g_rec_fp);
    g_rec_count = 0;
    return 0;
}

/* Called each tick from input_poll when recording. */
static void rec_write_frame(const InputFrame *f) {
    if (!g_rec_fp) return;
    fwrite(f, sizeof(InputFrame), 1, g_rec_fp);
    g_rec_count++;
}

void input_rec_stop(void) {
    if (!g_rec_fp) return;
    fseek(g_rec_fp, 0, SEEK_SET);
    InputRecHeader hdr;
    hdr.magic = INPUT_REC_MAGIC;
    hdr.version = INPUT_REC_VERSION;
    hdr.frame_count = g_rec_count;
    hdr.reserved = 0;
    fwrite(&hdr, sizeof(hdr), 1, g_rec_fp);
    fclose(g_rec_fp);
    g_rec_fp = NULL;
    g_rec_count = 0;
}

/* ---- Replay state ---- */
static InputFrame *g_replay_buf;
static uint32_t g_replay_count;
static uint32_t g_replay_pos;

int input_replay_load(const char *path) {
    input_replay_unload();

    FILE *fp = fopen(path, "rb");
    if (!fp) return -1;

    InputRecHeader hdr;
    if (fread(&hdr, sizeof(hdr), 1, fp) != 1 ||
        hdr.magic != INPUT_REC_MAGIC ||
        hdr.version != INPUT_REC_VERSION ||
        hdr.frame_count == 0) {
        fclose(fp);
        return -1;
    }

    g_replay_buf = (InputFrame *)malloc(hdr.frame_count * sizeof(InputFrame));
    if (!g_replay_buf) { fclose(fp); return -1; }

    if (fread(g_replay_buf, sizeof(InputFrame), hdr.frame_count, fp) != hdr.frame_count) {
        free(g_replay_buf);
        g_replay_buf = NULL;
        fclose(fp);
        return -1;
    }

    fclose(fp);
    g_replay_count = hdr.frame_count;
    g_replay_pos = 0;
    return 0;
}

void input_replay_unload(void) {
    free(g_replay_buf);
    g_replay_buf = NULL;
    g_replay_count = 0;
    g_replay_pos = 0;
}

int input_replay_active(void) {
    return g_replay_buf != NULL && g_replay_pos < g_replay_count;
}

int input_replay_read(InputFrame *out) {
    if (!input_replay_active()) return 0;
    *out = g_replay_buf[g_replay_pos++];
    return 1;
}

/* Hook: input_poll calls rec_write_frame when recording.
 * We expose it through input_poll by updating the main input.c flow. */

/* Called from input.c after resolving the frame. */
void input_rec_frame(const InputFrame *f) {
    rec_write_frame(f);
}
