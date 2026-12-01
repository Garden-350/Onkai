// スカイドーム：その方向の空の色（時間で変わる）・太陽・夕焼け・月・星
#include "kosenjouCommon.hlsl"

struct SKY_PS_IN
{
    float4 pos : SV_POSITION;
    float3 dir : TEXCOORD0;
};

// 方向から決まる乱数（星を散らす用）
float Hash13(float3 p)
{
    p = frac(p * 0.1031f);
    p += dot(p, p.zyx + 31.32f);
    return frac((p.x + p.y) * p.z);
}
float3 Hash33(float3 p)
{
    p = frac(p * float3(0.1031f, 0.1030f, 0.0973f));
    p += dot(p, p.yxz + 33.33f);
    return frac((p.xxy + p.yxx) * p.zyx);
}
float Noise3(float3 p)
{
    float3 i = floor(p), f = frac(p);
    f = f * f * (3.0f - 2.0f * f);
    return lerp(lerp(lerp(Hash13(i), Hash13(i + float3(1, 0, 0)), f.x), lerp(Hash13(i + float3(0, 1, 0)), Hash13(i + float3(1, 1, 0)), f.x), f.y),
                lerp(lerp(Hash13(i + float3(0, 0, 1)), Hash13(i + float3(1, 0, 1)), f.x), lerp(Hash13(i + float3(0, 1, 1)), Hash13(i + float3(1, 1, 1)), f.x), f.y), f.z);
}
float Fbm3(float3 p)
{
    float s = 0.0f, a = 0.5f;
    [unroll] for (int i = 0; i < 4; i++) { s += a * Noise3(p); p = p * 2.02f + 7.3f; a *= 0.5f; }
    return s / 0.9375f;
}

// 星 1 層ぶん（12/1）
//   空を 3D のマス目に分けて、chance の割合のマスに星を 1 つ置く。星はマスの真ん中寄り（はみ出して欠けないように）
//   px：1 ピクセルが何ラジアンか。星の大きさをピクセルで決めるので、画面の大きさが変わってもにじまない
float3 StarLayer(float3 dir, float density, float chance, float minB, float maxB, float px, float sizePx, float seed)
{
    float3 cell = floor(dir * density);
    float3 h = Hash33(cell + seed);
    float present = step(1.0f - chance, Hash13(cell + seed * 1.7f + 5.0f));
    float3 starDir = normalize((cell + 0.2f + 0.6f * h) / density);
    float d = length(dir - starDir);
    float r = px * sizePx;
    float shape = exp(-(d * d) / (r * r));
    float b = lerp(minB, maxB, pow(h.x, 4.0f));     // 暗い星がほとんどで、明るい星はたまに
    // またたき：明るい星ほど目立つ
    float tw = 1.0f - 0.35f * (0.5f + 0.5f * sin(Params.x * (1.5f + h.y * 5.0f) + h.z * 60.0f));
    // 色：青白い星〜白〜黄〜オレンジの星
    float3 c = lerp(float3(0.70f, 0.80f, 1.00f), float3(1.00f, 0.97f, 0.92f), smoothstep(0.0f, 0.45f, h.y));
    c = lerp(c, float3(1.00f, 0.80f, 0.55f), smoothstep(0.75f, 1.0f, h.y));
    return c * (present * b * tw * shape);
}

float4 main(in SKY_PS_IN input) : SV_Target
{
    float3 dir = normalize(input.dir);
    float up = dir.y;

    // 上へいくほどてっぺんの色。地平線の近くほど地平線の色（pow で地平線の帯を細くする）
    float t = pow(saturate(up), 0.45f);
    float3 color = lerp(SkyHorizon.rgb, SkyZenith.rgb, t);
    // 地平線より下は、少し暗くする（地面の向こう）
    color = lerp(color, SkyHorizon.rgb * 0.35f, saturate(-up * 6.0f));

    // 太陽
    float d = dot(dir, normalize(SunDir.xyz));
    float sunUp = saturate(SunDir.w * 8.0f + 0.6f);                         // 沈んだら見えない
    float disc = smoothstep(0.9990f, 0.9995f, d) * sunUp;                   // 太陽そのもの
    float halo = pow(saturate(d), 64.0f) * 0.6f + pow(saturate(d), 8.0f) * 0.25f;  // まわりのにじみ
    color += SunGlow.rgb * (disc * 3.0f + halo * sunUp);
    // 夕焼け：太陽のある方の地平線が、広く赤く染まる
    float horizonBand = pow(1.0f - saturate(abs(up)), 6.0f);
    color += SunGlow.rgb * pow(saturate(d * 0.5f + 0.5f), 4.0f) * horizonBand * SunGlow.w * 0.8f;

    // 月
    float m = dot(dir, normalize(MoonDir.xyz));
    float moon = smoothstep(0.9993f, 0.9996f, m) + pow(saturate(m), 200.0f) * 0.3f;
    color += float3(0.85f, 0.90f, 1.0f) * moon * Extra.y;

    // 星と天の川：夜だけ（12/1 作り直し）
    if (Extra.x > 0.001f && up > -0.02f)
    {
        float px = max(length(fwidth(dir)), 0.0002f);   // 1 ピクセルが何ラジアンか
        float horizonFade = smoothstep(0.0f, 0.25f, up); // 地平線の近くは空気が厚いので見えにくい
        float moonDim = 1.0f - 0.45f * Extra.y;          // 月が出ていると、暗い星は見えにくい

        // 天の川：空を斜めに横切る、雲のような光の帯。真ん中に暗いすじ（ちり）
        float3 mwN = normalize(float3(0.55f, 0.35f, -0.76f));
        float band = dot(dir, mwN);
        float mwMask = exp(-band * band / 0.035f);
        float clouds = Fbm3(dir * 3.5f + 11.0f);
        float fine = Fbm3(dir * 12.0f + 3.0f);
        float lane = smoothstep(0.45f, 0.75f, Fbm3(dir * 7.0f + 21.0f)) * exp(-band * band / 0.006f);
        float mw = mwMask * smoothstep(0.30f, 0.80f, clouds) * (0.6f + 0.4f * fine) * (1.0f - 0.75f * lane);
        float3 coreDir = normalize(float3(-0.75f, 0.45f, 0.48f));
        float core = exp(-dot(dir - coreDir, dir - coreDir) / 0.25f);
        float3 mwColor = lerp(float3(0.55f, 0.62f, 0.80f), float3(0.95f, 0.82f, 0.62f), core);

        // 星：細かい層（数が多くて暗い）＋ 中くらい ＋ 明るい星（少ない）＋ 天の川の中だけの細かい星
        float3 stars = 0.0f;
        stars += StarLayer(dir, 55.0f, 0.45f, 0.10f, 0.55f, px, 0.75f, 1.0f) * moonDim;
        stars += StarLayer(dir, 41.0f, 0.35f, 0.12f, 0.70f, px, 0.85f, 7.0f) * moonDim;
        stars += StarLayer(dir, 23.0f, 0.22f, 0.40f, 2.20f, px, 1.10f, 13.0f);
        stars += StarLayer(dir, 90.0f, 0.70f * mwMask, 0.08f, 0.35f, px, 0.70f, 29.0f) * moonDim;
        color += (mwColor * mw * (0.20f + 0.12f * core) * moonDim + stars) * horizonFade * Extra.x;
    }

    return float4(color, 1.0f);
}
