/* metal_renderer.m: Metal PS1 GPU renderer (T21).
 *
 * Creates pipeline states, manages the VRAM texture, batches
 * GPU commands into vertex buffers, and renders with the PSX
 * fragment shader (framebuffer fetch for semi-transparency). */

#import <Metal/Metal.h>
#import <simd/simd.h>
#include <stdlib.h>
#include <string.h>

#include "metal_renderer.h"
#include "gpu_types.h"
#include "native/port_settings.h"
#include "native/perf_signpost.h"

/* Must match psx_shaders.metal */
typedef struct {
    simd_float2 pos;
    simd_float4 color;
    simd_float2 uv;
    simd_float4 pgxp;      /* T81: xyz = float pos + 1/z, w = valid flag */
} MetalPsxVertex;

typedef struct {
    simd_float2 viewport_size;
    simd_float2 draw_offset;
    uint32_t texpage;
    uint32_t clut;
    uint32_t tex_window;
    uint32_t flags;
    uint32_t mask_set;
    uint32_t mask_check;
    uint32_t filter_mode;   /* T83: 0=nearest, 1=bilinear */
    uint32_t pgxp_enabled;  /* T81 */
    uint32_t resolution_scale; /* T82: 1, 2, 4 */
    uint32_t dither_mode;   /* T84: 0=off, 1=original, 2=scaled */
} MetalPsxUniforms;

/* Batch: a run of triangles sharing the same state. */
typedef struct {
    MetalPsxUniforms uniforms;
    uint32_t first_vertex;
    uint32_t vertex_count;
} MetalBatch;

#define MAX_VERTICES (64 * 1024)
#define MAX_BATCHES  4096

/* T84: Post-process uniform (must match post_process.metal). */
typedef struct {
    uint32_t filter_mode;
    float    strength;
    float    output_w;
    float    output_h;
} MetalPostUniforms;

struct MetalRenderer {
    id<MTLDevice>              device;
    id<MTLCommandQueue>        queue;
    id<MTLRenderPipelineState> pipeline;
    id<MTLRenderPipelineState> msaa_pipeline;  /* T84: MSAA variant */
    id<MTLRenderPipelineState> post_pipeline;  /* T84: CRT/scanline */
    id<MTLRenderPipelineState> blit_pipeline;  /* fullscreen blit to drawable */
    id<MTLTexture>             vram_tex;      /* 1024x512 R16Uint */
    id<MTLTexture>             render_target;  /* BGRA8 for display (resolve target when MSAA) */
    id<MTLTexture>             msaa_target;    /* T84: multisample texture (nil when MSAA off) */
    id<MTLTexture>             post_target;    /* T84: post-process output */
    id<MTLBuffer>              vertex_buf;
    id<MTLBuffer>              uniform_buf;

    MetalPsxVertex  *vertices;
    uint32_t         vertex_count;
    MetalBatch       batches[MAX_BATCHES];
    uint32_t         batch_count;

    /* Current draw state. */
    MetalPsxUniforms cur_uniforms;

    /* Display area (from PutDispEnv). */
    uint16_t disp_x, disp_y, disp_w, disp_h;

    /* Resolution scale (T82): 1=PS1, 2=2x, 4=4x. */
    int      res_scale;
    /* MSAA sample count (T84): 1=off, 2=2x, 4=4x. */
    int      msaa_samples;
};

/* ---- Create / Destroy ---- */

MetalRenderer *metal_renderer_create(id<MTLDevice> device) {
    MetalRenderer *r = calloc(1, sizeof(MetalRenderer));
    if (!r) return NULL;

    r->device = device;
    r->queue = [device newCommandQueue];

    /* Load shader library from default. */
    NSError *err = nil;
    NSString *shaderPath = [[NSBundle mainBundle] pathForResource:@"psx_shaders" ofType:@"metallib"];
    id<MTLLibrary> lib = nil;
    if (shaderPath) {
        NSURL *shaderURL = [NSURL fileURLWithPath:shaderPath];
        lib = [device newLibraryWithURL:shaderURL error:&err];
    }
    if (!lib) {
        /* Try default library (shaders compiled into the binary). */
        lib = [device newDefaultLibrary];
    }

    id<MTLFunction> vertFunc = [lib newFunctionWithName:@"psx_vertex"];
    id<MTLFunction> fragFunc = [lib newFunctionWithName:@"psx_fragment"];

    /* Vertex descriptor. */
    MTLVertexDescriptor *vdesc = [MTLVertexDescriptor vertexDescriptor];
    vdesc.attributes[0].format = MTLVertexFormatFloat2;
    vdesc.attributes[0].offset = offsetof(MetalPsxVertex, pos);
    vdesc.attributes[0].bufferIndex = 0;
    vdesc.attributes[1].format = MTLVertexFormatFloat4;
    vdesc.attributes[1].offset = offsetof(MetalPsxVertex, color);
    vdesc.attributes[1].bufferIndex = 0;
    vdesc.attributes[2].format = MTLVertexFormatFloat2;
    vdesc.attributes[2].offset = offsetof(MetalPsxVertex, uv);
    vdesc.attributes[2].bufferIndex = 0;
    vdesc.attributes[3].format = MTLVertexFormatFloat4;
    vdesc.attributes[3].offset = offsetof(MetalPsxVertex, pgxp);
    vdesc.attributes[3].bufferIndex = 0;
    vdesc.layouts[0].stride = sizeof(MetalPsxVertex);
    vdesc.layouts[0].stepFunction = MTLVertexStepFunctionPerVertex;

    /* Pipeline. */
    MTLRenderPipelineDescriptor *pdesc = [[MTLRenderPipelineDescriptor alloc] init];
    pdesc.vertexFunction = vertFunc;
    pdesc.fragmentFunction = fragFunc;
    pdesc.vertexDescriptor = vdesc;
    pdesc.colorAttachments[0].pixelFormat = MTLPixelFormatBGRA8Unorm;
    /* Enable blending only for programmable blending via framebuffer fetch —
     * the actual blending is done in the shader, so we disable fixed-function. */
    pdesc.colorAttachments[0].blendingEnabled = NO;

    r->pipeline = [device newRenderPipelineStateWithDescriptor:pdesc error:&err];
    if (!r->pipeline) {
        NSLog(@"metal_renderer: pipeline creation failed: %@", err);
        free(r);
        return NULL;
    }

    /* T84: MSAA pipeline variant (4x). Created upfront; used only when MSAA is active. */
    {
        int msaa_count = 4;
        if ([device supportsTextureSampleCount:msaa_count]) {
            pdesc.rasterSampleCount = msaa_count;
            r->msaa_pipeline = [device newRenderPipelineStateWithDescriptor:pdesc error:&err];
            if (!r->msaa_pipeline)
                NSLog(@"metal_renderer: MSAA pipeline creation failed: %@", err);
            pdesc.rasterSampleCount = 1;
        }
    }

    /* T84: Post-process pipeline (CRT/scanline). */
    id<MTLFunction> postVert = [lib newFunctionWithName:@"post_vertex"];
    id<MTLFunction> postFrag = [lib newFunctionWithName:@"post_fragment"];
    if (postVert && postFrag) {
        MTLRenderPipelineDescriptor *postDesc = [[MTLRenderPipelineDescriptor alloc] init];
        postDesc.vertexFunction = postVert;
        postDesc.fragmentFunction = postFrag;
        postDesc.colorAttachments[0].pixelFormat = MTLPixelFormatBGRA8Unorm;
        r->post_pipeline = [device newRenderPipelineStateWithDescriptor:postDesc error:&err];
        if (!r->post_pipeline) {
            NSLog(@"metal_renderer: post-process pipeline failed: %@", err);
        }
    }

    /* Blit pipeline (fullscreen triangle, samples render target). */
    id<MTLFunction> blitVert = [lib newFunctionWithName:@"blit_vertex"];
    id<MTLFunction> blitFrag = [lib newFunctionWithName:@"blit_fragment"];
    if (blitVert && blitFrag) {
        MTLRenderPipelineDescriptor *blitDesc = [[MTLRenderPipelineDescriptor alloc] init];
        blitDesc.vertexFunction = blitVert;
        blitDesc.fragmentFunction = blitFrag;
        blitDesc.colorAttachments[0].pixelFormat = MTLPixelFormatBGRA8Unorm;
        r->blit_pipeline = [device newRenderPipelineStateWithDescriptor:blitDesc error:&err];
        if (!r->blit_pipeline)
            NSLog(@"metal_renderer: blit pipeline failed: %@", err);
    }

    /* VRAM texture: 1024x512, R16Uint. */
    MTLTextureDescriptor *tdesc = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatR16Uint
                                                                                    width:1024
                                                                                   height:512
                                                                                mipmapped:NO];
    tdesc.usage = MTLTextureUsageShaderRead;
    tdesc.storageMode = MTLStorageModeShared;
    r->vram_tex = [device newTextureWithDescriptor:tdesc];

    /* Render target: BGRA8 at current resolution scale. */
    int scale = ae_vanilla_mode() ? 1 : ae_resolution_scale();
    if (scale < 1) scale = 1;
    r->res_scale = scale;

    MTLTextureDescriptor *rtdesc = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatBGRA8Unorm
                                                                                     width:1024 * scale
                                                                                    height:512 * scale
                                                                                 mipmapped:NO];
    rtdesc.usage = MTLTextureUsageRenderTarget | MTLTextureUsageShaderRead;
    rtdesc.storageMode = MTLStorageModePrivate;
    r->render_target = [device newTextureWithDescriptor:rtdesc];

    /* T84: MSAA target (created on demand by _ensure_msaa_target). */
    r->msaa_samples = 1;
    r->msaa_target = nil;

    /* T84: Post-process output texture (same size as render target). */
    MTLTextureDescriptor *ptdesc = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatBGRA8Unorm
                                                                                     width:1024 * scale
                                                                                    height:512 * scale
                                                                                 mipmapped:NO];
    ptdesc.usage = MTLTextureUsageRenderTarget | MTLTextureUsageShaderRead;
    ptdesc.storageMode = MTLStorageModePrivate;
    r->post_target = [device newTextureWithDescriptor:ptdesc];

    /* Vertex buffer. */
    r->vertex_buf = [device newBufferWithLength:MAX_VERTICES * sizeof(MetalPsxVertex)
                                        options:MTLResourceStorageModeShared];
    r->vertices = (MetalPsxVertex *)[r->vertex_buf contents];

    r->disp_x = 0; r->disp_y = 0;
    r->disp_w = 320; r->disp_h = 240;

    /* Clear render target to black so the first frames don't show garbage. */
    {
        id<MTLCommandQueue> initQ = [device newCommandQueue];
        id<MTLCommandBuffer> initCB = [initQ commandBuffer];
        MTLRenderPassDescriptor *rpd = [MTLRenderPassDescriptor renderPassDescriptor];
        rpd.colorAttachments[0].texture = r->render_target;
        rpd.colorAttachments[0].loadAction = MTLLoadActionClear;
        rpd.colorAttachments[0].storeAction = MTLStoreActionStore;
        rpd.colorAttachments[0].clearColor = MTLClearColorMake(0, 0, 0, 1);
        id<MTLRenderCommandEncoder> enc = [initCB renderCommandEncoderWithDescriptor:rpd];
        [enc endEncoding];
        [initCB commit];
        [initCB waitUntilCompleted];
    }

    return r;
}

void metal_renderer_set_queue(MetalRenderer *r, id<MTLCommandQueue> queue) {
    if (r && queue) r->queue = queue;
}

void metal_renderer_destroy(MetalRenderer *r) {
    if (!r) return;
    free(r);
}

void metal_renderer_set_resolution_scale(MetalRenderer *r, int scale) {
    if (!r || scale < 1) return;
    if (r->res_scale == scale) return;
    r->res_scale = scale;

    MTLTextureDescriptor *rtdesc = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatBGRA8Unorm
                                                                                     width:1024 * scale
                                                                                    height:512 * scale
                                                                                 mipmapped:NO];
    rtdesc.usage = MTLTextureUsageRenderTarget | MTLTextureUsageShaderRead;
    rtdesc.storageMode = MTLStorageModePrivate;
    r->render_target = [r->device newTextureWithDescriptor:rtdesc];

    MTLTextureDescriptor *ptdesc = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatBGRA8Unorm
                                                                                     width:1024 * scale
                                                                                    height:512 * scale
                                                                                 mipmapped:NO];
    ptdesc.usage = MTLTextureUsageRenderTarget | MTLTextureUsageShaderRead;
    ptdesc.storageMode = MTLStorageModePrivate;
    r->post_target = [r->device newTextureWithDescriptor:ptdesc];

    /* Invalidate MSAA target so it gets recreated at the new size. */
    r->msaa_target = nil;
    r->msaa_samples = 0;
}

/* ---- Helpers ---- */

static inline simd_float4 color_to_float4(uint8_t r, uint8_t g, uint8_t b) {
    return (simd_float4){r / 255.0f, g / 255.0f, b / 255.0f, 1.0f};
}

static uint32_t pack_tex_window(const GpuDrawEnv *env) {
    return (uint32_t)env->tex_win_mask_x
         | ((uint32_t)env->tex_win_mask_y << 5)
         | ((uint32_t)env->tex_win_ofs_x << 10)
         | ((uint32_t)env->tex_win_ofs_y << 15);
}

static uint32_t make_flags(const GpuCmd *cmd, const GpuDrawEnv *env) {
    uint32_t f = 0;
    if (cmd->textured)   f |= 1;
    if (cmd->semi_trans)  f |= 2;
    if (cmd->shade_tex)   f |= 4; /* raw texture = no vertex color modulation */
    if (env->dither)      f |= 8;
    uint16_t tp = (cmd->textured && cmd->n_verts > 1) ? cmd->v[1].tpage : env->tpage;
    f |= ((uint32_t)(tp >> 5) & 3) << 4; /* STP mode from tpage bits 5-6 */
    return f;
}

static MetalPsxUniforms make_uniforms(const GpuCmd *cmd, const GpuDrawEnv *env, int scale) {
    MetalPsxUniforms u;
    u.viewport_size = (simd_float2){1024.0f, 512.0f};
    u.draw_offset = (simd_float2){(float)env->ofs_x, (float)env->ofs_y};
    u.texpage = (cmd->textured && cmd->n_verts > 1) ? cmd->v[1].tpage : env->tpage;
    u.clut = (cmd->n_verts > 0) ? cmd->v[0].clut : 0;
    u.tex_window = pack_tex_window(env);
    u.flags = make_flags(cmd, env);
    u.mask_set = env->set_mask;
    u.mask_check = env->check_mask;
    u.filter_mode = ae_vanilla_mode() ? 0 : (uint32_t)ae_tex_filter();
    u.pgxp_enabled = !ae_vanilla_mode();
    u.resolution_scale = (uint32_t)scale;
    u.dither_mode = ae_vanilla_mode() ? 1 : (uint32_t)ae_dither_mode();
    return u;
}

static int uniforms_eq(const MetalPsxUniforms *a, const MetalPsxUniforms *b) {
    return memcmp(a, b, sizeof(MetalPsxUniforms)) == 0;
}

static void emit_vertex(MetalRenderer *r, float x, float y,
                        uint8_t cr, uint8_t cg, uint8_t cb,
                        float u, float v,
                        float pgxp_x, float pgxp_y, float pgxp_w, int pgxp_valid) {
    if (r->vertex_count >= MAX_VERTICES) return;
    MetalPsxVertex *vt = &r->vertices[r->vertex_count++];
    vt->pos = (simd_float2){x, y};
    vt->color = color_to_float4(cr, cg, cb);
    vt->uv = (simd_float2){u, v};
    vt->pgxp = (simd_float4){pgxp_x, pgxp_y, pgxp_w, pgxp_valid ? 1.0f : 0.0f};
}

static void start_batch(MetalRenderer *r, const MetalPsxUniforms *u) {
    if (r->batch_count >= MAX_BATCHES) return;
    MetalBatch *b = &r->batches[r->batch_count++];
    b->uniforms = *u;
    b->first_vertex = r->vertex_count;
    b->vertex_count = 0;
}

static void end_batch_vertices(MetalRenderer *r) {
    if (r->batch_count == 0) return;
    MetalBatch *b = &r->batches[r->batch_count - 1];
    b->vertex_count = r->vertex_count - b->first_vertex;
}

/* ---- Submit commands ---- */

void metal_renderer_submit(MetalRenderer *r, const GpuCmd *cmd, const GpuDrawEnv *env) {
    if (!r) return;

    MetalPsxUniforms u = make_uniforms(cmd, env, r->res_scale);

    /* Start a new batch if state changed. */
    if (r->batch_count == 0 || !uniforms_eq(&u, &r->batches[r->batch_count - 1].uniforms)) {
        if (r->batch_count > 0) end_batch_vertices(r);
        start_batch(r, &u);
    }

    const GpuVertex *v = cmd->v;
    int is_tri = (cmd->kind == GPU_CMD_POLY_F3 || cmd->kind == GPU_CMD_POLY_FT3 ||
                  cmd->kind == GPU_CMD_POLY_G3 || cmd->kind == GPU_CMD_POLY_GT3);
    int is_quad = (cmd->kind == GPU_CMD_POLY_F4 || cmd->kind == GPU_CMD_POLY_FT4 ||
                   cmd->kind == GPU_CMD_POLY_G4 || cmd->kind == GPU_CMD_POLY_GT4);
    int is_rect = (cmd->kind == GPU_CMD_RECT || cmd->kind == GPU_CMD_RECT_1 ||
                   cmd->kind == GPU_CMD_RECT_8 || cmd->kind == GPU_CMD_RECT_16 ||
                   cmd->kind == GPU_CMD_SPRT || cmd->kind == GPU_CMD_SPRT_8 ||
                   cmd->kind == GPU_CMD_SPRT_16);
    int is_line = (cmd->kind == GPU_CMD_LINE_F2 || cmd->kind == GPU_CMD_LINE_G2);

    #define EMIT_V(idx) emit_vertex(r, v[idx].x, v[idx].y, v[idx].r, v[idx].g, v[idx].b, \
        v[idx].u, v[idx].v, v[idx].pgxp_x, v[idx].pgxp_y, v[idx].pgxp_w, v[idx].pgxp_valid)

    if (is_tri) {
        for (int i = 0; i < 3; i++)
            EMIT_V(i);
    } else if (is_quad) {
        /* PS1 quad vertex order: 0,1,2 and 1,2,3. */
        EMIT_V(0); EMIT_V(1); EMIT_V(2);
        EMIT_V(1); EMIT_V(2); EMIT_V(3);
    } else if (is_rect) {
        float x0 = v[0].x, y0 = v[0].y;
        float x1 = x0 + cmd->rect_w, y1 = y0 + cmd->rect_h;
        uint8_t cr = v[0].r, cg = v[0].g, cb = v[0].b;
        float u0 = v[0].u, v0_ = v[0].v;
        float u1 = u0 + cmd->rect_w, v1 = v0_ + cmd->rect_h;

        emit_vertex(r, x0, y0, cr, cg, cb, u0, v0_, 0, 0, 0, 0);
        emit_vertex(r, x1, y0, cr, cg, cb, u1, v0_, 0, 0, 0, 0);
        emit_vertex(r, x0, y1, cr, cg, cb, u0, v1,  0, 0, 0, 0);
        emit_vertex(r, x1, y0, cr, cg, cb, u1, v0_, 0, 0, 0, 0);
        emit_vertex(r, x1, y1, cr, cg, cb, u1, v1,  0, 0, 0, 0);
        emit_vertex(r, x0, y1, cr, cg, cb, u0, v1,  0, 0, 0, 0);
    } else if (cmd->kind == GPU_CMD_FILL) {
        /* VRAM fill: draw an untextured, non-transparent rectangle directly. */
        float x0 = v[0].x, y0 = v[0].y;
        float x1 = x0 + cmd->rect_w, y1 = y0 + cmd->rect_h;
        uint8_t cr = v[0].r, cg = v[0].g, cb = v[0].b;

        MetalPsxUniforms fill_u = {0};
        fill_u.viewport_size = (simd_float2){1024.0f, 512.0f};
        fill_u.resolution_scale = (uint32_t)r->res_scale;
        if (r->batch_count > 0) end_batch_vertices(r);
        start_batch(r, &fill_u);

        emit_vertex(r, x0, y0, cr, cg, cb, 0, 0, 0, 0, 0, 0);
        emit_vertex(r, x1, y0, cr, cg, cb, 0, 0, 0, 0, 0, 0);
        emit_vertex(r, x0, y1, cr, cg, cb, 0, 0, 0, 0, 0, 0);
        emit_vertex(r, x1, y0, cr, cg, cb, 0, 0, 0, 0, 0, 0);
        emit_vertex(r, x1, y1, cr, cg, cb, 0, 0, 0, 0, 0, 0);
        emit_vertex(r, x0, y1, cr, cg, cb, 0, 0, 0, 0, 0, 0);
    } else if (is_line) {
        float dx = v[1].x - v[0].x;
        float dy = v[1].y - v[0].y;
        float len = sqrtf(dx*dx + dy*dy);
        if (len < 0.001f) len = 1.0f;
        float nx = -dy / len * 0.5f;
        float ny =  dx / len * 0.5f;

        emit_vertex(r, v[0].x + nx, v[0].y + ny, v[0].r, v[0].g, v[0].b, 0, 0, 0, 0, 0, 0);
        emit_vertex(r, v[0].x - nx, v[0].y - ny, v[0].r, v[0].g, v[0].b, 0, 0, 0, 0, 0, 0);
        emit_vertex(r, v[1].x + nx, v[1].y + ny, v[1].r, v[1].g, v[1].b, 0, 0, 0, 0, 0, 0);
        emit_vertex(r, v[0].x - nx, v[0].y - ny, v[0].r, v[0].g, v[0].b, 0, 0, 0, 0, 0, 0);
        emit_vertex(r, v[1].x + nx, v[1].y + ny, v[1].r, v[1].g, v[1].b, 0, 0, 0, 0, 0, 0);
        emit_vertex(r, v[1].x - nx, v[1].y - ny, v[1].r, v[1].g, v[1].b, 0, 0, 0, 0, 0, 0);
    }
    #undef EMIT_V
    /* GPU_CMD_FILL, GPU_CMD_COPY_VRAM, GPU_CMD_LOAD_IMAGE, GPU_CMD_STORE_IMAGE,
     * GPU_CMD_DRAW_MODE..GPU_CMD_MASK_BIT are handled by VRAM ops, not draws. */
}

/* ---- MSAA target management (T84) ---- */

static void ensure_msaa_target(MetalRenderer *r) {
    int samples = ae_vanilla_mode() ? 1 : ae_msaa_samples();
    if (samples != 2 && samples != 4) samples = 1;
    if (!r->msaa_pipeline && samples > 1) samples = 1;
    if (samples > 1 && ![r->device supportsTextureSampleCount:samples]) samples = 1;

    if (samples == r->msaa_samples && (samples == 1 || r->msaa_target != nil))
        return;

    r->msaa_samples = samples;
    r->msaa_target = nil;

    if (samples <= 1) return;

    MTLTextureDescriptor *desc = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatBGRA8Unorm
                                                                                   width:r->render_target.width
                                                                                  height:r->render_target.height
                                                                               mipmapped:NO];
    desc.textureType = MTLTextureType2DMultisample;
    desc.sampleCount = samples;
    desc.usage = MTLTextureUsageRenderTarget;
    desc.storageMode = MTLStorageModePrivate;
    r->msaa_target = [r->device newTextureWithDescriptor:desc];
}

/* ---- Flush: encode and submit the render pass ---- */

static void metal_renderer_encode_render(MetalRenderer *r, id<MTLCommandBuffer> cmdBuf) {
    end_batch_vertices(r);
    ensure_msaa_target(r);

    MTLRenderPassDescriptor *rpd = [MTLRenderPassDescriptor renderPassDescriptor];
    int use_msaa = (r->msaa_samples > 1 && r->msaa_target != nil);
    if (use_msaa) {
        rpd.colorAttachments[0].texture = r->msaa_target;
        rpd.colorAttachments[0].loadAction = MTLLoadActionLoad;
        rpd.colorAttachments[0].storeAction = MTLStoreActionMultisampleResolve;
        rpd.colorAttachments[0].resolveTexture = r->render_target;
    } else {
        rpd.colorAttachments[0].texture = r->render_target;
        rpd.colorAttachments[0].loadAction = MTLLoadActionLoad;
        rpd.colorAttachments[0].storeAction = MTLStoreActionStore;
    }

    id<MTLRenderCommandEncoder> enc = [cmdBuf renderCommandEncoderWithDescriptor:rpd];
    [enc setRenderPipelineState:(use_msaa ? r->msaa_pipeline : r->pipeline)];
    [enc setVertexBuffer:r->vertex_buf offset:0 atIndex:0];
    [enc setFragmentTexture:r->vram_tex atIndex:0];

    for (uint32_t i = 0; i < r->batch_count; i++) {
        MetalBatch *b = &r->batches[i];
        if (b->vertex_count == 0) continue;

        [enc setVertexBytes:&b->uniforms length:sizeof(MetalPsxUniforms) atIndex:1];
        [enc setFragmentBytes:&b->uniforms length:sizeof(MetalPsxUniforms) atIndex:1];
        [enc drawPrimitives:MTLPrimitiveTypeTriangle
                vertexStart:b->first_vertex
                vertexCount:b->vertex_count];
    }

    [enc endEncoding];



    r->vertex_count = 0;
    r->batch_count = 0;
}

void metal_renderer_flush(MetalRenderer *r) {
    if (!r || r->batch_count == 0) return;

    id<MTLCommandBuffer> cmdBuf = [r->queue commandBuffer];
    metal_renderer_encode_render(r, cmdBuf);
    [cmdBuf commit];
}

void metal_renderer_flush_to_cmdbuf(MetalRenderer *r, id<MTLCommandBuffer> cmdBuf) {
    if (!r || r->batch_count == 0 || !cmdBuf) return;
    metal_renderer_encode_render(r, cmdBuf);
}

int metal_renderer_pending_batches(MetalRenderer *r) {
    return r ? (int)r->batch_count : 0;
}

/* ---- VRAM texture upload ---- */

void metal_renderer_upload_vram(MetalRenderer *r, int x, int y, int w, int h) {
    if (!r) return;
    extern uint16_t *vram_ptr(void);
    uint16_t *vram = vram_ptr();
    if (!vram) return;

    MTLRegion region = MTLRegionMake2D(x, y, w, h);
    [r->vram_tex replaceRegion:region
                   mipmapLevel:0
                     withBytes:&vram[y * 1024 + x]
                   bytesPerRow:1024 * sizeof(uint16_t)];
}

void metal_renderer_upload_vram_full(MetalRenderer *r) {
    metal_renderer_upload_vram(r, 0, 0, 1024, 512);
}

void metal_renderer_post_process(MetalRenderer *r) {
    if (!r || !r->post_pipeline) return;

    int crt = ae_vanilla_mode() ? AE_CRT_OFF : (int)ae_crt_filter();
    if (crt == AE_CRT_OFF) return;

    id<MTLCommandBuffer> cmdBuf = [r->queue commandBuffer];
    MTLRenderPassDescriptor *rpd = [MTLRenderPassDescriptor renderPassDescriptor];
    rpd.colorAttachments[0].texture = r->post_target;
    rpd.colorAttachments[0].loadAction = MTLLoadActionDontCare;
    rpd.colorAttachments[0].storeAction = MTLStoreActionStore;

    id<MTLRenderCommandEncoder> enc = [cmdBuf renderCommandEncoderWithDescriptor:rpd];
    [enc setRenderPipelineState:r->post_pipeline];

    MetalPostUniforms pu;
    pu.filter_mode = (uint32_t)crt;
    pu.strength = 0.3f;
    pu.output_w = (float)r->post_target.width;
    pu.output_h = (float)r->post_target.height;
    [enc setFragmentBytes:&pu length:sizeof(pu) atIndex:0];
    [enc setFragmentTexture:r->render_target atIndex:0];
    [enc drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:3];
    [enc endEncoding];

    [cmdBuf commit];
}

void *metal_renderer_display_texture(MetalRenderer *r) {
    int crt = ae_vanilla_mode() ? AE_CRT_OFF : (int)ae_crt_filter();
    if (crt != AE_CRT_OFF && r->post_target)
        return (__bridge void *)r->post_target;
    return (__bridge void *)r->render_target;
}

void metal_renderer_get_display_rect(MetalRenderer *r, int *x, int *y, int *w, int *h) {
    if (x) *x = r->disp_x;
    if (y) *y = r->disp_y;
    if (w) *w = r->disp_w ? r->disp_w : 320;
    if (h) *h = r->disp_h ? r->disp_h : 240;
}

void metal_renderer_set_display_rect(MetalRenderer *r, int x, int y, int w, int h) {
    if (!r) return;
    r->disp_x = x;
    r->disp_y = y;
    r->disp_w = w;
    r->disp_h = h;
}

typedef struct { simd_float2 uv_origin; simd_float2 uv_size; } BlitUniforms;

void metal_renderer_present(MetalRenderer *r, id<MTLCommandBuffer> cmdBuf,
                            id<MTLTexture> dst) {
    if (!r || !r->blit_pipeline || !r->render_target || !dst) return;

    id<MTLTexture> src = r->render_target;
    int dx = r->disp_x, dy = r->disp_y;
    int dw = r->disp_w ? r->disp_w : 320;
    int dh = r->disp_h ? r->disp_h : 240;

    BlitUniforms u;
    u.uv_origin = (simd_float2){(float)dx / src.width, (float)dy / src.height};
    u.uv_size   = (simd_float2){(float)dw / src.width, (float)dh / src.height};

    MTLRenderPassDescriptor *rpd = [MTLRenderPassDescriptor renderPassDescriptor];
    rpd.colorAttachments[0].texture = dst;
    rpd.colorAttachments[0].loadAction = MTLLoadActionClear;
    rpd.colorAttachments[0].storeAction = MTLStoreActionStore;
    rpd.colorAttachments[0].clearColor = MTLClearColorMake(0, 0, 0, 1);

    id<MTLRenderCommandEncoder> enc = [cmdBuf renderCommandEncoderWithDescriptor:rpd];

    /* Letterbox: fit PS1 aspect ratio within drawable, centered. */
    float dst_w = dst.width, dst_h = dst.height;
    float src_aspect = (float)dw / (float)dh;
    float dst_aspect = dst_w / dst_h;
    float vp_x = 0, vp_y = 0, vp_w = dst_w, vp_h = dst_h;
    if (dst_aspect > src_aspect) {
        vp_w = dst_h * src_aspect;
        vp_x = (dst_w - vp_w) * 0.5f;
    } else {
        vp_h = dst_w / src_aspect;
        vp_y = (dst_h - vp_h) * 0.5f;
    }
    MTLViewport vp = {vp_x, vp_y, vp_w, vp_h, 0, 1};
    [enc setViewport:vp];

    [enc setRenderPipelineState:r->blit_pipeline];
    [enc setVertexBytes:&u length:sizeof(u) atIndex:0];
    [enc setFragmentTexture:src atIndex:0];
    [enc drawPrimitives:MTLPrimitiveTypeTriangleStrip vertexStart:0 vertexCount:3];
    [enc endEncoding];
}
