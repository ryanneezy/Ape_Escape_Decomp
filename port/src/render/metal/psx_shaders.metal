/* psx_shaders.metal: PS1 GPU fragment/vertex shaders for the Metal renderer (T21).
 *
 * VRAM is a 1024x512 R16Uint texture. Textured primitives sample it
 * via CLUT/texpage lookup in the fragment shader. Semi-transparency
 * uses framebuffer fetch (available on all Apple GPUs). */

#include <metal_stdlib>
using namespace metal;

/* Vertex input from the CPU-side batcher. */
struct PsxVertex {
    float2 pos      [[attribute(0)]];  /* screen position (PS1 coords) */
    float4 color    [[attribute(1)]];  /* RGBA, 0-1 */
    float2 uv       [[attribute(2)]];  /* texcoord in texpage pixel space */
    float4 pgxp     [[attribute(3)]];  /* T81: xyz = float pos + 1/z, w = valid flag */
};

/* Per-draw uniforms pushed via constant buffer. */
struct PsxUniforms {
    float2 viewport_size;   /* render target size (e.g. 1024x512 for 1x) */
    float2 draw_offset;     /* GP0 E5: draw offset */
    uint   texpage;         /* GP0 E1: texpage word (TP bits, TX, TY, etc.) */
    uint   clut;            /* CLUT x,y packed: (y << 6) | (x >> 4) */
    uint   tex_window;      /* GP0 E2: texture window mask/offset */
    uint   flags;           /* bit 0: textured, bit 1: semi-transparent,
                               bit 2: raw texture, bit 3: dither,
                               bits 4-5: semi-transparency mode */
    uint   mask_set;        /* GP0 E6: set mask bit on write */
    uint   mask_check;      /* GP0 E6: check mask bit before write */
    uint   filter_mode;     /* T83: 0=nearest, 1=bilinear */
    uint   pgxp_enabled;    /* T81: use PGXP float positions when vertex has valid data */
    uint   resolution_scale; /* T82: 1, 2, 4 */
    uint   dither_mode;     /* T84: 0=off, 1=original (5bpc quantize), 2=scaled */
};

struct VertexOut {
    float4 position [[position]];
    float4 color;
    float2 uv;           /* affine UVs (always populated) */
    float2 uv_over_w;    /* T81: uv * pgxp_w for perspective correction */
    float  one_over_w;   /* T81: pgxp_w (1/z); 0 = no PGXP data, use affine */
};

/* Convert PS1 screen coords to Metal NDC for a (possibly upscaled) render target. */
vertex VertexOut psx_vertex(PsxVertex in [[stage_in]],
                            constant PsxUniforms &u [[buffer(1)]]) {
    VertexOut out;
    float2 p;
    float pgxp_w = 0.0;
    if (u.pgxp_enabled && in.pgxp.w > 0.5) {
        p = float2(in.pgxp.x, in.pgxp.y) + u.draw_offset;
        pgxp_w = in.pgxp.z;  /* 1/z from GTE projection */
    } else {
        p = in.pos + u.draw_offset;
    }
    /* viewport_size is always 1024x512 (PS1 coords).
     * resolution_scale stretches the render target but NDC is [-1,1]
     * regardless — the viewport_size→NDC mapping is scale-invariant. */
    out.position = float4(
        (p.x / u.viewport_size.x) * 2.0 - 1.0,
        1.0 - (p.y / u.viewport_size.y) * 2.0,
        0.0, 1.0);
    out.color = in.color;
    out.uv = in.uv;
    /* Perspective-correct texturing: output uv*w and w for linear
     * interpolation by the rasterizer; the fragment shader divides. */
    out.uv_over_w = in.uv * pgxp_w;
    out.one_over_w = pgxp_w;
    return out;
}

/* Read a 16-bit pixel from the VRAM texture at integer coords. */
inline uint vram_read(texture2d<uint, access::read> vram, uint2 p) {
    p.x = p.x & 1023u;
    p.y = p.y & 511u;
    return vram.read(p).r;
}

/* Decode a texel from VRAM given texpage mode, CLUT, and UV. */
inline half4 sample_texel(texture2d<uint, access::read> vram,
                          float2 uv, uint texpage, uint clut_packed, uint tex_window) {
    /* Texture window: mask and offset. */
    uint twm_x = (tex_window & 0x1Fu);
    uint twm_y = ((tex_window >> 5u) & 0x1Fu);
    uint two_x = ((tex_window >> 10u) & 0x1Fu);
    uint two_y = ((tex_window >> 15u) & 0x1Fu);

    uint u_int = uint(uv.x) & 0xFFu;
    uint v_int = uint(uv.y) & 0xFFu;
    u_int = (u_int & ~(twm_x * 8u)) | ((two_x & twm_x) * 8u);
    v_int = (v_int & ~(twm_y * 8u)) | ((two_y & twm_y) * 8u);

    uint tp_mode = (texpage >> 7u) & 3u;  /* 0=4bit, 1=8bit, 2=15bit */
    uint tp_x = (texpage & 0xFu) * 64u;   /* texpage base X (in 16-bit units) */
    uint tp_y = ((texpage >> 4u) & 1u) * 256u; /* texpage base Y */

    uint raw;
    if (tp_mode == 0u) {
        /* 4-bit CLUT */
        uint vram_x = tp_x + u_int / 4u;
        uint vram_y = tp_y + v_int;
        uint word = vram_read(vram, uint2(vram_x, vram_y));
        uint shift = (u_int & 3u) * 4u;
        uint idx = (word >> shift) & 0xFu;
        uint clut_x = (clut_packed & 0x3Fu) * 16u;
        uint clut_y = (clut_packed >> 6u) & 0x1FFu;
        raw = vram_read(vram, uint2(clut_x + idx, clut_y));
    } else if (tp_mode == 1u) {
        /* 8-bit CLUT */
        uint vram_x = tp_x + u_int / 2u;
        uint vram_y = tp_y + v_int;
        uint word = vram_read(vram, uint2(vram_x, vram_y));
        uint shift = (u_int & 1u) * 8u;
        uint idx = (word >> shift) & 0xFFu;
        uint clut_x = (clut_packed & 0x3Fu) * 16u;
        uint clut_y = (clut_packed >> 6u) & 0x1FFu;
        raw = vram_read(vram, uint2(clut_x + idx, clut_y));
    } else {
        /* 15-bit direct */
        uint vram_x = tp_x + u_int;
        uint vram_y = tp_y + v_int;
        raw = vram_read(vram, uint2(vram_x, vram_y));
    }

    /* Decode R5G5B5 + mask bit. */
    half r = half(raw & 0x1Fu) / 31.0h;
    half g = half((raw >> 5u) & 0x1Fu) / 31.0h;
    half b = half((raw >> 10u) & 0x1Fu) / 31.0h;
    half a = (raw == 0u) ? 0.0h : 1.0h; /* black = fully transparent in PS1 */

    return half4(r, g, b, a);
}

/* T83: Bilinear texture filtering with PS1-aware transparency handling.
 * Samples 4 neighbors; transparent texels get zero weight and their
 * share is redistributed among opaque neighbors. If all are transparent,
 * returns transparent. */
inline half4 sample_texel_filtered(texture2d<uint, access::read> vram,
                                   float2 uv, uint texpage, uint clut_packed,
                                   uint tex_window, uint filter_mode) {
    if (filter_mode == 0u)
        return sample_texel(vram, uv, texpage, clut_packed, tex_window);

    float fu = uv.x - 0.5f;
    float fv = uv.y - 0.5f;
    float u0 = floor(fu);
    float v0 = floor(fv);
    float frac_u = fu - u0;
    float frac_v = fv - v0;

    half4 s00 = sample_texel(vram, float2(u0,       v0),       texpage, clut_packed, tex_window);
    half4 s10 = sample_texel(vram, float2(u0 + 1.0f, v0),      texpage, clut_packed, tex_window);
    half4 s01 = sample_texel(vram, float2(u0,       v0 + 1.0f), texpage, clut_packed, tex_window);
    half4 s11 = sample_texel(vram, float2(u0 + 1.0f, v0 + 1.0f), texpage, clut_packed, tex_window);

    half w00 = half((1.0f - frac_u) * (1.0f - frac_v));
    half w10 = half(frac_u * (1.0f - frac_v));
    half w01 = half((1.0f - frac_u) * frac_v);
    half w11 = half(frac_u * frac_v);

    if (s00.a < 0.5h) w00 = 0.0h;
    if (s10.a < 0.5h) w10 = 0.0h;
    if (s01.a < 0.5h) w01 = 0.0h;
    if (s11.a < 0.5h) w11 = 0.0h;

    half wsum = w00 + w10 + w01 + w11;
    if (wsum < 0.001h)
        return half4(0.0h, 0.0h, 0.0h, 0.0h);

    half inv = 1.0h / wsum;
    half3 rgb = (s00.rgb * w00 + s10.rgb * w10 + s01.rgb * w01 + s11.rgb * w11) * inv;
    return half4(rgb, 1.0h);
}

/* Encode a color back to R5G5B5 for VRAM write. */
inline uint encode_r5g5b5(half4 c, uint mask_set) {
    uint r = uint(clamp(c.r * 31.0h + 0.5h, 0.0h, 31.0h));
    uint g = uint(clamp(c.g * 31.0h + 0.5h, 0.0h, 31.0h));
    uint b = uint(clamp(c.b * 31.0h + 0.5h, 0.0h, 31.0h));
    uint mask = mask_set ? (1u << 15u) : 0u;
    return r | (g << 5u) | (b << 10u) | mask;
}

/* PS1 semi-transparency blend modes (all in 0-31 R5G5B5 space, done in half). */
inline half4 semi_blend(half4 back, half4 front, uint mode) {
    switch (mode) {
    case 0u: return (back + front) * 0.5h;             /* B/2 + F/2 */
    case 1u: return clamp(back + front, 0.0h, 1.0h);   /* B + F */
    case 2u: return clamp(back - front, 0.0h, 1.0h);   /* B - F */
    case 3u: return clamp(back + front * 0.25h, 0.0h, 1.0h); /* B + F/4 */
    default: return front;
    }
}

/* Fragment shader with framebuffer fetch for semi-transparency. */
struct FragOut {
    half4 color [[color(0)]];
};

#if PSX_NO_FB_FETCH
fragment FragOut psx_fragment(VertexOut in [[stage_in]],
                             constant PsxUniforms &u [[buffer(1)]],
                             texture2d<uint, access::read> vram [[texture(0)]]) {
    half4 fb_color = half4(0);
#else
fragment FragOut psx_fragment(VertexOut in [[stage_in]],
                             constant PsxUniforms &u [[buffer(1)]],
                             texture2d<uint, access::read> vram [[texture(0)]],
                             half4 fb_color [[color(0)]]) {
#endif
    FragOut out;
    bool textured    = (u.flags & 1u) != 0u;
    bool semi_trans  = (u.flags & 2u) != 0u;
    bool raw_tex     = (u.flags & 4u) != 0u;
    uint stp_mode    = (u.flags >> 4u) & 3u;

    half4 color;
    if (textured) {
        /* Use perspective-correct UVs when PGXP data is available. */
        float2 tex_uv = in.uv;
        if (u.pgxp_enabled && in.one_over_w > 0.0001) {
            tex_uv = in.uv_over_w / in.one_over_w;
        }
        half4 texel = sample_texel_filtered(vram, tex_uv, u.texpage, u.clut,
                                              u.tex_window, u.filter_mode);
        if (texel.a < 0.5h) discard_fragment();

        if (raw_tex) {
            color = texel;
        } else {
            color = half4(texel.rgb * half3(in.color.rgb) * 2.0h, texel.a);
            color = clamp(color, 0.0h, 1.0h);
        }

        /* Textured semi-transparency: only when texel's STP bit is set. */
        if (semi_trans) {
            /* For now, always blend (TODO: check STP bit from raw VRAM read). */
            color = half4(semi_blend(fb_color, color, stp_mode).rgb, 1.0h);
        }
    } else {
        color = half4(in.color);
        if (semi_trans) {
            color = half4(semi_blend(fb_color, color, stp_mode).rgb, 1.0h);
        }
    }

    /* T84: PS1 dithering — 4x4 Bayer matrix, quantize to 5 bits per channel. */
    if (u.dither_mode != 0u && (u.flags & 8u) != 0u) {
        const int dither_table[4][4] = {
            {-4,  0, -3,  1},
            { 2, -2,  3, -1},
            {-3,  1, -4,  0},
            { 3, -1,  2, -2}
        };
        int2 dxy;
        if (u.dither_mode == 2u) {
            dxy = int2(in.position.xy);
        } else {
            dxy = int2(in.position.xy) / int2(max(u.resolution_scale, 1u));
        }
        int dx = dxy.x & 3;
        int dy = dxy.y & 3;
        int d = dither_table[dy][dx];
        half3 c31 = color.rgb * 31.0h;
        c31 += half(d);
        c31 = clamp(round(c31), 0.0h, 31.0h);
        color.rgb = c31 / 31.0h;
    }

    out.color = half4(color.rgb, 1.0h);
    return out;
}

/* ---- Fullscreen blit shader (scales render target to drawable) ---- */

struct BlitUniforms {
    float2 uv_origin;  /* top-left UV of source rect */
    float2 uv_size;    /* UV extent of source rect */
};

struct BlitOut {
    float4 pos [[position]];
    float2 uv;
};

vertex BlitOut blit_vertex(uint vid [[vertex_id]],
                           constant BlitUniforms &u [[buffer(0)]]) {
    float2 corner = float2((vid & 1) * 2.0, (vid >> 1) * 2.0);
    BlitOut out;
    out.pos = float4(corner * float2(2, -2) + float2(-1, 1), 0, 1);
    out.uv  = u.uv_origin + corner * u.uv_size;
    return out;
}

fragment half4 blit_fragment(BlitOut in [[stage_in]],
                             texture2d<half> tex [[texture(0)]]) {
    constexpr sampler s(mag_filter::nearest, min_filter::nearest);
    return tex.sample(s, in.uv);
}
