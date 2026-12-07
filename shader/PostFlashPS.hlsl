Texture2D screenTex : register(t0);
SamplerState samp : register(s0);

cbuffer FlashBuffer : register(b0)
{
    float4 flashColor;
    float flashAlpha;
    float heatTime; //—z‰Š
    float2 padding;
    float4 heat[4];
}

struct VS_OUT
{
    float4 pos : SV_POSITION;
    float2 uv : TEXCOORD0;
};

//—z‰ŠF”M‚¢‚Æ‚±‚ë‚Ìã‚Ì‹ó‹C‚ª‚ä‚ç‚ä‚ç‚µ‚ÄŒã‚ë‚ª‚ä‚ª‚Ş
float HeatHash(float2 p)
{
    p = frac(p * float2(123.34f, 456.21f));
    p += dot(p, p + 45.32f);
    return frac(p.x * p.y);
}
float HeatNoise(float2 p)
{
    float2 i = floor(p), f = frac(p);
    float2 u = f * f * (3.0f - 2.0f * f);
    return lerp(lerp(HeatHash(i), HeatHash(i + float2(1, 0)), u.x),
    lerp(HeatHash(i + float2(0, 1)), HeatHash(i + float2(1, 1)), u.x), u.y);

}
float2 HeatOffset(float2 uv)
{
    float2 o = float2(0, 0);
    for (int k = 0; k < 4; k++)
    {
        float4 h = heat[k];
        if (h.w <= 0.0f)
            continue;
        float2 d = uv - h.xy;
        d.x *= 16.0f / 9.0f;
        float ry = h.z * ((d.y < 0.0f) ? 2.6f : 0.8f);
        float w = h.w * exp(-(d.x * d.x) / (h.z * h.z) - (d.y * d.y) / (ry * ry));
        float2 p = uv * float2(38.0f, 22.0f) + float2(0.0f, heatTime * 2.4f);
        float2 n = float2(HeatNoise(p), HeatNoise(p + 7.3f)) - 0.5f;
        o += n * w * 0.0035f;
    }
    return o;
}

float4 main(VS_OUT input) : SV_TARGET
{
    float4 screenColor = screenTex.Sample(samp, input.uv + HeatOffset(input.uv));
    
    //‰ÁZ‡Œv‚Åƒtƒ‰ƒbƒVƒ…‚ğ‚©‚¯‚é
    //float3 result = screenColor.rgb + flashColor.rgb * flashAlpha;
    float3 result = 1.0f - (1.0f - screenColor.rgb) * (1.0f - flashColor.rgb * flashAlpha);
    return float4(result, screenColor.a);
}