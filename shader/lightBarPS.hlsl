//光の柱と光の粒：加算

#include "common.hlsl"

struct BAR_PS_IN
{
    float4 pos : SV_POSITION;
    float4 col : COLOR0;
    float2 tex : TEXCOORD0;
    float2 kind : TEXCOORD1;
};

cbuffer KosenjouTime : register(b7)
{
    matrix LightViewProj_;
    float4 ToLight_, LightColor_, SkyAmbient_, GroundAmbient_, FogColor_, CameraPos_;
    float4 Params_;
}

float4 main(in BAR_PS_IN input) : SV_Target
{
    float3 c = input.col.rgb;
    if (input.kind.x < 0.5f)
    {
        float x = input.tex.x; // -1~1（横）
        float y = input.tex.y; // 0（下）?1（上）
        float core = exp(-x * x * 140.0f); // 芯（板の幅の 1/8 くらい）
        float glow = exp(-x * x * 7.0f) * 0.30f; // にじみ
        float along = smoothstep(0.0f, 0.04f, y) * (1.0f - smoothstep(0.80f, 1.0f, y)) * lerp(1.0f, 0.55f, y);
        float3 col = c * (core * 1.6f + glow) + float3(1.0f, 1.0f, 1.0f) * core * 0.8f;
        return float4(col * along, 1.0f);
    }
    float r2 = dot(input.tex, input.tex);
    float a = exp(-r2 * 7.0f) + exp(-r2 * 40.0f) * 1.5f;
    if (input.kind.y >= 0.0f)
        a *= 0.65f + 0.35f * sin(Params_.x * 6.0f + input.kind.y * 7.3f);
    a *= saturate(1.0f - r2);
    return float4(c * a, 1.0f);
}