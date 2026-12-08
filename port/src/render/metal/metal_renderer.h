/* metal_renderer.h: Metal GPU renderer API (T21).
 *
 * Receives GpuCmd batches from the OT walker (gpu_decode) and
 * renders them to a Metal texture using PS1-accurate shaders. */
#ifndef METAL_RENDERER_H
#define METAL_RENDERER_H

#include "gpu_types.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Opaque handle. Created by the app shell (Obj-C), passed to the
 * HAL via metal_renderer_init. */
typedef struct MetalRenderer MetalRenderer;

/* Create / destroy (Obj-C: takes id<MTLDevice>). */
#ifdef __OBJC__
@protocol MTLDevice;
MetalRenderer *metal_renderer_create(id<MTLDevice> device);
@protocol MTLCommandQueue;
void metal_renderer_set_queue(MetalRenderer *r, id<MTLCommandQueue> queue);
@protocol MTLCommandBuffer;
void metal_renderer_flush_to_cmdbuf(MetalRenderer *r, id<MTLCommandBuffer> cmdBuf);
int metal_renderer_pending_batches(MetalRenderer *r);
#endif
void metal_renderer_destroy(MetalRenderer *r);

/* Change the resolution scale (1, 2, 4). Reallocates the render target. */
void metal_renderer_set_resolution_scale(MetalRenderer *r, int scale);

/* Called by the OT walker callback to submit a command. */
void metal_renderer_submit(MetalRenderer *r, const GpuCmd *cmd, const GpuDrawEnv *env);

/* Flush the current batch to the render target. Called at the end
 * of DrawOTag (once per frame). */
void metal_renderer_flush(MetalRenderer *r);

/* Upload a region of the VRAM shadow to the Metal VRAM texture.
 * Called after ClearImage/LoadImage/MoveImage. */
void metal_renderer_upload_vram(MetalRenderer *r, int x, int y, int w, int h);

/* Full VRAM upload (e.g. on init). */
void metal_renderer_upload_vram_full(MetalRenderer *r);

/* Run the CRT/scanline post-process pass (T84). Call after flush. */
void metal_renderer_post_process(MetalRenderer *r);

/* Get the display texture for presentation (post-processed if CRT is on). */
void *metal_renderer_display_texture(MetalRenderer *r);

/* Get/set the display area rectangle (from PutDispEnv). */
void metal_renderer_get_display_rect(MetalRenderer *r, int *x, int *y, int *w, int *h);
void metal_renderer_set_display_rect(MetalRenderer *r, int x, int y, int w, int h);

/* Present: render the display area scaled to dst texture (the drawable). */
#ifdef __OBJC__
void metal_renderer_present(MetalRenderer *r, id<MTLCommandBuffer> cmdBuf,
                            id<MTLTexture> dst);
#endif

#ifdef __cplusplus
}
#endif

#endif /* METAL_RENDERER_H */
