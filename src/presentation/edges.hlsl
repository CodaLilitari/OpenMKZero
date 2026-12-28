// OpenMKZero. Final-pass edge smoothing and contrast-limited detail.
// The original pipelines still handle menus, movies and unfiltered output.
#ifdef __spirv__
[[vk::combinedImageSampler]]
#endif
Texture2D<float4> scene : register(t0, space2);
#ifdef __spirv__
[[vk::combinedImageSampler]]
#endif
SamplerState scene_sampler : register(s0, space2);
cbuffer Present : register(b0, space3) {
    uint2 origin;
    uint2 extent;
    uint scale;
    uint rgb24;
    uint disabled;
    uint vram_height;
};

struct Screen {
    float4 position : SV_Position;
    float2 uv : TEXCOORD0;
};

// Stay within the visible frame. Adjacent VRAM can contain the back buffer or an unrelated CLUT.
int3 sample8(float2 px) {
    float2 p = clamp(px, 0.5, float2(extent * scale) - 0.5);
    float2 coord = (float2(origin * scale) + p) / float2(1024 * scale, vram_height * scale);
    return int3(scene.SampleLevel(scene_sampler, coord, 0).rgb * 255.0 + 0.5);
}

int luminance(int3 rgb) {
    return (rgb.r + 2 * rgb.g + rgb.b + 2) >> 2;
}

float4 main(Screen input) : SV_Target0 {
    if (disabled || !extent.x || !extent.y || !scale) return float4(0,0,0,1);
    float2 pos = input.uv * float2(extent * scale);
    int3 center = sample8(pos);
    // Preserve the small health and status lettering.
    if (input.uv.y < 0.15 && input.uv.x < 0.5)
        return float4(center / 255.0, 1);
    int3 n=sample8(pos+float2(0,-1)), s=sample8(pos+float2(0,1));
    int3 e=sample8(pos+float2(1,0)),  w=sample8(pos+float2(-1,0));
    int y=luminance(center);
    int a=luminance(n)-y, b=luminance(s)-y, c=luminance(e)-y, d=luminance(w)-y;
    int along_x=max(abs(c),abs(d)), along_y=max(abs(a),abs(b));
    int strength=min(along_x,along_y);
    // Only round a corner with a similar neighbour on each axis and a coherent
    // edge across both axes. Horizontal strokes and single-pixel details stay sharp.
    int aa=0;
    if (min(abs(a),abs(b)) < 16 && min(abs(c),abs(d)) < 16 && (a+b)*(c+d)>0)
        aa=clamp((strength-16)/4,0,10);
    int3 result=center+(((n+s+e+w-4*center)*aa+32)>>6);
    if (!aa && max(along_x,along_y)<48) {
        float radius=max(1.0, floor(float(scale)*0.5));
        int3 l=sample8(pos-float2(radius,0)), r=sample8(pos+float2(radius,0));
        int3 u=sample8(pos-float2(0,radius)), v=sample8(pos+float2(0,radius));
        int3 low=min(min(l,r),min(u,v)), high=max(max(l,r),max(u,v));
        int3 boost=clamp((center*4-l-r-u-v)/9,-8,8);
        result=clamp(center+boost,min(low,center)-1,max(high,center)+1);
    }
    return float4(saturate(result / 255.0),1);
}
