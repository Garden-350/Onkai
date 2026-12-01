// 炎（12/1）：ノイズを下から上へ流して、ゆらめく火の形と色を作る（加算で描く）
#include "kosenjouCommon.hlsl"

struct FIRE_PS_IN
{
    float4 pos  : SV_POSITION;
    float2 uv   : TEXCOORD0;
    float  seed : TEXCOORD1;
};

float Hash21(float2 p)
{
    p = frac(p * float2(123.34f, 456.21f));
    p += dot(p, p + 45.32f);
    return frac(p.x * p.y);
}
float Noise(float2 p)
{
    float2 i = floor(p), f = frac(p);
    f = f * f * (3.0f - 2.0f * f);
    float a = Hash21(i), b = Hash21(i + float2(1, 0)), c = Hash21(i + float2(0, 1)), d = Hash21(i + float2(1, 1));
    return lerp(lerp(a, b, f.x), lerp(c, d, f.x), f.y);
}
float Fbm(float2 p)
{
    float s = 0.0f, a = 0.5f;
    [unroll] for (int i = 0; i < 4; i++) { s += a * Noise(p); p = p * 2.03f + 17.1f; a *= 0.5f; }
    return s / 0.9375f;
}

float4 main(in FIRE_PS_IN input) : SV_Target
{
    float t = Params.x;
    float2 uv = input.uv;
    float s = input.seed * 37.0f;
    float y = (uv.y - 0.13f) / 0.8f;     // 炎の根元 = 0、先 = 1

    // ゆらぎ：大きなうねり（左右にゆれる）と、細かい舌（先がちぎれる）。どちらも上へ流れる
    float n1 = Fbm(float2(uv.x * 2.0f + s, y * 2.5f - t * 3.2f));
    float n2 = Fbm(float2(uv.x * 4.5f - s, y * 5.0f - t * 5.5f));
    float sway = (n1 - 0.5f) * 0.7f * saturate(y) + sin(t * 2.3f + s) * 0.08f * y;
    float x = uv.x * 1.35f + sway;

    // 形：根元が丸くて太く、上へいくほど細い。幅もノイズでふくらんだりしぼんだりする
    float width = 0.62f * pow(saturate(1.0f - y), 0.55f) * sqrt(saturate((y + 0.1f) / 0.22f)) * (0.8f + 0.45f * n1);
    float body = sqrt(saturate(1.0f - abs(x) / max(width, 0.001f)));
    // 上ほどノイズで大きく削る → 先がちぎれて、舌のようにゆらめく
    float flame = body * (1.25f - y * 0.5f) - n2 * (0.4f + 1.05f * saturate(y));
    flame = saturate(flame * 1.35f);

    // 色：ふちは暗い赤 → オレンジ → 芯は黄色
    float3 col = float3(0.9f, 0.18f, 0.02f) * smoothstep(0.00f, 0.25f, flame)
               + float3(0.1f, 0.38f, 0.06f) * smoothstep(0.20f, 0.55f, flame)
               + float3(0.0f, 0.22f, 0.16f) * smoothstep(0.60f, 0.95f, flame);
    col *= 1.45f;

    // まわりのぼんやりした光（暗いほど目立つ）
    float2 g = float2(uv.x * 0.9f, (uv.y - 0.3f) * 1.3f);
    float glow = exp(-dot(g, g) * 4.0f) * 0.35f * saturate(GlowColor.w * 0.6f);
    col += float3(1.0f, 0.45f, 0.12f) * glow;

    // 火の粉：小さな点が上へ昇って、ちかちかする
    float2 ep = float2(uv.x * 6.0f + s, uv.y * 6.0f - t * 2.2f);
    float2 ec = floor(ep);
    float2 ef = frac(ep) - 0.5f;
    float eh = Hash21(ec + s);
    float2 eo = float2(Hash21(ec + 3.1f) - 0.5f, Hash21(ec + 7.7f) - 0.5f) * 0.6f;
    float ember = step(0.85f, eh) * smoothstep(0.08f, 0.0f, length(ef - eo))
                * saturate((uv.y - 0.4f) * 2.0f) * saturate(1.0f - abs(uv.x) * 1.2f)
                * (0.5f + 0.5f * sin(t * 9.0f + eh * 40.0f));
    col += float3(1.0f, 0.5f, 0.15f) * ember * 1.2f;

    // 板のふちで消す（四角が見えないように）
    float edge = saturate((1.0f - abs(uv.x)) * 4.0f) * saturate((1.0f - uv.y) * 5.0f) * saturate(uv.y * 8.0f);
    return float4(col * edge, 1.0f);
}
