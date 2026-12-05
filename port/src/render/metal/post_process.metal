/* post_process.metal: CRT/scanline post-processing pass (T84). */

#include <metal_stdlib>
using namespace metal;

struct PostUniforms {
    uint  filter_mode;   /* 0=off, 1=scanlines, 2=aperture */
    float strength;      /* 0..1, default 0.3 */
    float2 output_size;  /* render target dimensions */
};

struct PostVertexOut {
    float4 position [[position]];
    float2 uv;
};

vertex PostVertexOut post_vertex(uint vid [[vertex_id]]) {
    PostVertexOut out;
    /* Fullscreen triangle strip: 3 vertices cover the screen. */
    float2 pos = float2((vid == 1) ? 3.0 : -1.0,
                        (vid == 2) ? -3.0 : 1.0);
    out.position = float4(pos, 0.0, 1.0);
    out.uv = float2((pos.x + 1.0) * 0.5, (1.0 - pos.y) * 0.5);
    return out;
}

fragment half4 post_fragment(PostVertexOut in [[stage_in]],
                             constant PostUniforms &u [[buffer(0)]],
                             texture2d<half> scene [[texture(0)]]) {
    constexpr sampler samp(filter::linear, address::clamp_to_edge);
    half4 color = scene.sample(samp, in.uv);

    if (u.filter_mode == 1u) {
        /* Scanlines: darken every other output row. */
        float row = in.uv.y * u.output_size.y;
        float scanline = fract(row * 0.5);
        half dim = (scanline < 0.5) ? 1.0h : half(1.0 - u.strength);
        color.rgb *= dim;
    } else if (u.filter_mode == 2u) {
        /* Aperture grille: RGB subpixel pattern. */
        float col = in.uv.x * u.output_size.x;
        uint sub = uint(col) % 3u;
        half3 mask = half3(1.0h);
        half s = half(1.0 - u.strength * 0.5);
        if (sub == 0u)      mask = half3(1.0h, s, s);
        else if (sub == 1u) mask = half3(s, 1.0h, s);
        else                mask = half3(s, s, 1.0h);
        color.rgb *= mask;
        /* Also add slight scanline for realism. */
        float row = in.uv.y * u.output_size.y;
        float scanline = fract(row * 0.5);
        half dim = (scanline < 0.5) ? 1.0h : half(1.0 - u.strength * 0.3);
        color.rgb *= dim;
    }

    return color;
}
