#include "common.hlsl"

cbuffer BeamParams : register(b6)
{
    float4 params;
}

float Hash11(float n)
{
    return frac(sin(n * 12.9898f) * 43758.5453f);
}

float Noise1(float x)
{
    float i = floor(x), f = frac(x);
    f = f * f * (3.0f - 2.0f * f);
    return lerp(Hash11(i), Hash11(i + 1.0f), f);
}

float4 main(in PS_IN input) : SV_Target
{
    if(params.y > 0.5f)
    {
        float r2 = dot(input.tex, input.tex);
        float a = exp(-r2 * 4.0f) * input.col.a;
        if (a < 0.003f)
            discard;
        return float4(input.col.rgb, a);

    }
    
    float u = input.tex.x;
    float v = input.tex.y;
    float seed = input.col.a * 100.0f;  
    
    float across = exp(-u * u * 3.0f);
    float along = smoothstep(0.0f, 0.45f, v) * (1.0f - smoothstep(0.86f, 1.0f, v));
    along *= 0.55f + 0.45f * v;
    float breath = 0.45f + 0.55f * Noise1(params.x * 0.30f + seed); // ‚ä‚Á‚­‚è‘§‚ð‚·‚é‚æ‚¤‚É–¾‚é‚³‚ª‚ä‚ê‚é
    float streak = 0.70f + 0.30f * Noise1(u * 3.0f + seed * 7.0f - params.x * 0.06f); // ‹Ø‚Ì’†‚Ì×‚¢‚·‚¶
    float drift = 0.85f + 0.15f * Noise1(v * 10.0f - params.x * 0.5f + seed * 3.0f); // ‚¿‚è‚ª—¬‚ê‚Ä‚¢‚­‚æ‚¤‚È‚Þ‚ç
    float a = across * along * breath * streak * drift;
    return float4(input.col.rgb, a);
}