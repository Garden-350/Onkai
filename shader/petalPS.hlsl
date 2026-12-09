#include "common.hlsl"

float4 main(in PS_IN input) : SV_TARGET
{
    float2 p = input.tex;
    float w = lerp(0.22f, 0.8f, saturate((p.y + 1.0f) * 0.7f));
    float d = length(float2(p.x / w, p.y));
    float edge = 1.0f - smoothstep(0.78f, 1.0f, d);
    float notch = smoothstep(0.0f, 0.22f, abs(p.x) * 1.2f + (1.0f - p.y) * 0.5f);
    float a = edge * notch * input.col.a;
    if (a < 0.01f)
        discard;
    float shade = 0.8f + 0.2f * (1.0f - d);
    float base = 1.0f - saturate((p.y + 1.0f) * 0.7f);
    float3 c = input.col.rgb * shade - float3(0.05f, 0.1f, 0.06f) * base;
    return float4(saturate(c), a);

}