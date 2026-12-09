#include "common.hlsl"

// 文字の絵（TextSprite・12/7）：絵の色 × 決めた色と濃さ
Texture2D TextTex : register(t0);
SamplerState TextSmp : register(s0);

cbuffer TextParams : register(b6) // Shader::UpdatePSConstantBuffer はスロット 6 に送る
{
    float4 tint; // rgb：色をかける、a：濃さ
}

float4 main(in PS_IN input) : SV_Target
{
    float4 c = TextTex.Sample(TextSmp, input.tex);
    return float4(c.rgb * tint.rgb, c.a * tint.a);
}
