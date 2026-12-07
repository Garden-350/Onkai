// レーンの帯・判定円・切る演出（12/1）：加算で描く
//   Material.Diffuse  : rgb = 色、a = 強さ
//   Material.Specular.x : 0 = 帯（ふちが明るく、先へいくほど薄い）/ 1 = 輪（判定円）/ 2 = 光の線
#include "common.hlsl"

float4 main(in PS_IN input) : SV_Target
{
    float2 uv = input.tex;
    float mode = Material.Specular.x;
    float shape;
    if (mode < 0.5f)
    {
        float edge = abs(uv.x - 0.5f) * 2.0f;                  // 0 = 真ん中、1 = ふち
        float rim = smoothstep(0.7f, 0.98f, edge) * (1.0f - smoothstep(0.98f, 1.0f, edge));
        float body = 0.18f + 0.82f * rim;
        float fade = lerp(1.0f, 0.25f, uv.y);                  // 先へいくほど薄く
        float tipFade = 1.0f - smoothstep(0.92f, 1.0f, uv.y);  // 先の端はふわっと
        shape = body * fade * tipFade;
    }
    else if (mode < 1.5f)
    {
        float d = length(uv - 0.5f) * 2.0f;                    // 0 = 真ん中、1 = ふち
        shape = smoothstep(0.70f, 0.80f, d) * (1.0f - smoothstep(0.90f, 1.0f, d)) + 0.08f * (1.0f - smoothstep(0.0f, 0.8f, d));
    }
    else
    {
        float across = 1.0f - abs(uv.y - 0.5f) * 2.0f;         // 線の真ん中ほど明るい
        float along = 1.0f - smoothstep(0.8f, 1.0f, abs(uv.x - 0.5f) * 2.0f);
        shape = pow(saturate(across), 2.0f) * along;
    }
    return float4(Material.Diffuse.rgb, Material.Diffuse.a * shape);
}
