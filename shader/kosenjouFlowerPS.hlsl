#include "kosenjouCommon.hlsl"

Texture2D ShadowTex : register(t1);
SamplerComparisonState ShadowSmp : register(s1);

static const float2 kPoisson[8] =
{
    float2(-0.326f, -0.406f), float2(-0.840f, -0.074f), float2(-0.696f, 0.457f), float2(-0.203f, 0.621f),
    float2(0.962f, -0.195f), float2(0.473f, -0.480f), float2(0.519f, 0.767f), float2(0.185f, -0.893f)
};
float ShadowAt(float4 lpos)
{
    float3 p = lpos.xyz / lpos.w;
    float2 uv = float2(p.x * 0.5f + 0.5f, -p.y * 0.5f + 0.5f);
    if (uv.x < 0.0f || uv.x > 1.0f || uv.y < 0.0f || uv.y > 1.0f || p.z > 1.0f)
        return 1.0f;
    float depth = p.z - ShadowParams.y;
    float sum = 0.0f;
    [unroll]
    for (int i = 0; i < 8; i++)
        sum += ShadowTex.SampleCmpLevelZero(ShadowSmp, uv + kPoisson[i] * ShadowParams.z, depth);
    return sum / 8.0f;
}

float Hash21(float2 p)
{
    return frac(sin(dot(p, float2(127.1f, 311.7f))) * 43758.5453f);
}

float4 main(in KS_PS_IN input) : SV_Target
{
    float code = input.tex.x;
    int kind = (int) floor(code + 0.001f);
    float v = saturate(frac(code + 0.001f) / 0.98f); // 根元 0 → 先 1
    float u = input.tex.y * 2.0f - 1.0f; // 横 −1〜1
    float h01 = input.col.a;
    float3 albedo = input.col.rgb;

    // ---- 形を切りぬく・模様 ----
    float thin = 0.5f; // 光のすけやすさ
    float sheen = 0.0f; // つや
    float ao = 1.0f; // 根元・花の奥の暗さ
    if (kind == 0)
    {
        // 草：先ほど明るく黄色っぽく、根元は暗い
        albedo = lerp(albedo * 0.7f, albedo * float3(1.15f, 1.12f, 0.85f), h01);
        ao = lerp(0.45f, 1.0f, h01);
        thin = 0.55f;
    }
    else if (kind == 1)
    {
        if (input.tex.y > 1.5f)
        {
            ao = lerp(0.5f, 1.0f, h01); // 茎
            thin = 0.3f;
        }
        else
        {
            // 葉：先のとがった細長い形。真ん中の筋が明るい
            float w = pow(sin(3.14159f * saturate(v * 0.96f + 0.02f)), 0.7f);
            clip(w - abs(u));
            albedo *= 0.88f + 0.22f * (1.0f - smoothstep(0.0f, 0.12f, abs(u)));
            ao = lerp(0.55f, 1.0f, h01);
            thin = 0.65f;
            sheen = 0.06f;
        }
    }
    else if (kind == 6)
    {
        // 花の真ん中：小さな粒がうずまき状に並ぶ（v ＝ 真ん中からの距離、y ＝ 角度）
        float ang = input.tex.y * 6.28318f;
        float r = v;
        float grain = 0.5f + 0.5f * sin(r * 38.0f + ang * 13.0f) * sin(r * 30.0f - ang * 21.0f);
        albedo *= lerp(0.65f, 1.08f, grain);
        albedo *= lerp(1.05f, 0.75f, smoothstep(0.7f, 1.0f, r)); // ふちは影になる
        thin = 0.05f;
        sheen = 0.04f;
    }
    else
    {
        float vein = abs(sin(u * 9.0f + v * 1.2f));
        float veinK = lerp(0.9f, 1.0f, smoothstep(0.0f, 0.35f, vein));
        if (kind == 2)
        {
            // コスモス：広い花びら、先に 3 つのぎざぎざ
            float w = lerp(0.55f, 1.0f, smoothstep(0.0f, 0.55f, v));
            float tipLimit = 0.86f + 0.14f * abs(cos(u * 4.71f));
            clip(min(w - abs(u), tipLimit - v));
            albedo = lerp(albedo * float3(0.82f, 0.55f, 0.72f), albedo, smoothstep(0.04f, 0.25f, v)); // 根元に濃い色の輪
            albedo *= veinK;
            thin = 1.0f;
            sheen = 0.08f;
        }
        else if (kind == 3)
        {
            // ヒナゲシ：まるくて大きい。ふちが波打つ。根元に黒い斑
            float a = atan2(u, v + 0.2f);
            float edge = 1.0f + 0.05f * sin(a * 16.0f) + 0.03f * sin(a * 37.0f);
            float r = length(float2(u, (v - 0.38f) / 0.62f));
            float baseW = lerp(0.45f, 1.0f, saturate(v / 0.38f));
            clip(v < 0.38f ? baseW - abs(u) : edge - r);
            float blotch = 1.0f - smoothstep(0.06f, 0.2f, v);
            albedo = lerp(albedo, float3(0.04f, 0.03f, 0.03f), blotch * 0.92f);
            albedo *= lerp(0.92f, 1.0f, smoothstep(0.0f, 0.3f, abs(sin(u * 14.0f + v * 3.0f)))); // しわ
            thin = 1.1f;
            sheen = 0.2f; // 絹のようなつや
        }
        else if (kind == 4)
        {
            // マーガレット：細い帯、先がまるい
            float w = lerp(0.45f, 0.85f, smoothstep(0.0f, 0.2f, v));
            float tip = (v > 0.8f) ? 1.0f - length(float2(u / 0.85f, (v - 0.8f) / 0.2f)) : 1.0f;
            clip(min(w - abs(u), tip));
            albedo *= lerp(0.93f, 1.0f, smoothstep(0.0f, 0.4f, abs(sin(u * 4.0f))));
            thin = 0.9f;
            sheen = 0.06f;
        }
        else
        {
            // ラベンダー：小さなだ円の花
            clip(1.0f - length(float2(u, v * 2.0f - 1.0f)));
            albedo *= lerp(0.8f, 1.05f, Hash21(floor(input.wpos.xz * 2.0f)));
            thin = 0.8f;
        }
        ao = lerp(0.55f, 1.0f, smoothstep(0.0f, 0.35f, v)); // 花の奥（根元）は暗い
    }
    albedo *= Material.Diffuse.rgb;

    // ---- 光 ----
    float3 V = normalize(CameraPos.xyz - input.wpos);
    float3 Nf = normalize(cross(ddy(input.wpos), ddx(input.wpos))); // 面そのものの向き
    if (dot(Nf, V) < 0.0f)
        Nf = -Nf;
    float3 N = normalize(input.nrm);
    if (dot(N, V) < 0.0f)
        N = -N;
    N = normalize(lerp(N, Nf, 0.4f)); // まるい向きに、面の折れ目を少しだけ混ぜる
    float3 L = ToLight.xyz;

    float shadow = lerp(1.0f, ShadowAt(input.lpos), Params.w);
    float wrap = saturate((dot(N, L) + 0.35f) / 1.35f); // やわらかい光の回りこみ
    float3 direct = LightColor.rgb * wrap * shadow;

    // すける光：裏から光が当たる時、花びら・葉が色を濃くして光る
    float back = saturate(dot(-Nf, L));
    float forward = pow(saturate(dot(-V, L)), 4.0f);
    float3 trans = LightColor.rgb * (albedo * 1.4f) * (back * 0.7f + forward * 0.6f) * thin * shadow;

    // つや
    float3 Hh = normalize(L + V);
    float3 spec = LightColor.rgb * pow(saturate(dot(N, Hh)), 24.0f) * sheen * shadow;

    float3 ambient = lerp(GroundAmbient.rgb, SkyAmbient.rgb, N.y * 0.5f + 0.5f) * ao;
    float heightFromGround = input.wpos.y - GroundHeightAt(input.wpos.x, input.wpos.z);
    ambient *= lerp(0.6f, 1.0f, saturate(heightFromGround / 30.0f));

    float3 color = albedo * (direct * ao + ambient) + trans + spec;

    // 夜の明かり・スポットライト
    int pointCount = (int) PointInfo.x;
    [loop]
    for (int pi = 0; pi < pointCount; pi++)
    {
        float3 toP = PointPos[pi].xyz - input.wpos;
        float pd = length(toP);
        float3 Lp = toP / max(pd, 0.001f);
        float att = saturate(1.0f - pd / PointPos[pi].w);
        att *= att;
        att *= SpotK(pi, Lp);
        float pndl = saturate(dot(N, Lp) * 0.6f + 0.4f);
        color += albedo * PointColor[pi].rgb * (att * pndl * ao);
    }

    // かすみ
    float dist = length(CameraPos.xyz - input.wpos);
    float fog = 1.0f - exp(-dist * FogColor.w);
    color = lerp(color, FogColor.rgb, fog);
    return float4(color, 1.0f);
}