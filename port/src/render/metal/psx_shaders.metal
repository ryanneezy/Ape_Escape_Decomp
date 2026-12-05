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
};

struct VertexOut {
    float4 position [[position]];
    float4 color;
    float2 uv;
};

/* Convert PS1 screen coords to Metal NDC. */
vertex VertexOut psx_vertex(PsxVertex in [[stage_in]],
                            constant PsxUniforms &u [[buffer(1)]]) {
    VertexOut out;
    float2 p = in.pos + u.draw_offset;
    out.position = float4(
        (p.x / u.viewport_size.x) * 2.0 - 1.0,
        1.0 - (p.y / u.viewport_size.y) * 2.0,
        0.0, 1.0);
    out.color = in.color;
    out.uv = in.uv;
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

fragment FragOut psx_fragment(VertexOut in [[stage_in]],
                             constant PsxUniforms &u [[buffer(1)]],
                             texture2d<uint, access::read> vram [[texture(0)]],
                             half4 fb_color [[color(0)]]) {
    FragOut out;
    bool textured    = (u.flags & 1u) != 0u;
    bool semi_trans  = (u.flags & 2u) != 0u;
    bool raw_tex     = (u.flags & 4u) != 0u;
    uint stp_mode    = (u.flags >> 4u) & 3u;

    half4 color;
    if (textured) {
        half4 texel = sample_texel(vram, in.uv, u.texpage, u.clut, u.tex_window);
        if (texel.a < 0.5h) discard_fragment(); /* transparent black texel */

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

    out.color = color;
    return out;
}
