#include "kosenjouCommon.hlsl"

Texture2D ShadowTex : register(t1);
SamplerComparisonState ShadowSmp : register(s1);

static const float PI = 3.14159265f;
static const float kMeterInv = 1.0f / 55.0f; // 1 ユニットが何 m か（指のあとの模様の細かさ用）
static const float kSkyReflect = 1.0f; // 黒い塗りに映る空の明るさ（夜空はとても暗いので少し持ち上げる）

// ---- 影（kosenjouPS.hlsl と同じ） ----
static const float2 kPoisson[12] =
{
    float2(-0.326f, -0.406f), float2(-0.840f, -0.074f), float2(-0.696f, 0.457f), float2(-0.203f, 0.621f),
    float2(0.962f, -0.195f), float2(0.473f, -0.480f), float2(0.519f, 0.767f), float2(0.185f, -0.893f),
    float2(0.507f, 0.064f), float2(0.896f, 0.412f), float2(-0.322f, -0.933f), float2(-0.792f, -0.598f)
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
    for (int i = 0; i < 12; i++)
        sum += ShadowTex.SampleCmpLevelZero(ShadowSmp, uv + kPoisson[i] * ShadowParams.z, depth);
    return sum / 12.0f;
}

// ---- PBR の式（Google Filament の資料と同じ形） ----
float D_GGX(float NoH, float a)
{
    float a2 = a * a;
    float f = (NoH * a2 - NoH) * NoH + 1.0f;
    return a2 / (PI * f * f + 1e-7f);
}
float V_SmithGGXCorrelated(float NoV, float NoL, float a)
{
    float a2 = a * a;
    float gv = NoL * sqrt(NoV * NoV * (1.0f - a2) + a2);
    float gl = NoV * sqrt(NoL * NoL * (1.0f - a2) + a2);
    return 0.5f / (gv + gl + 1e-7f);
}
float V_Kelemen(float LoH)
{
    return 0.25f / (LoH * LoH + 1e-4f);
}
float3 F_Schlick(float3 f0, float u)
{
    return f0 + (1.0f - f0) * pow(1.0f - u, 5.0f);
}
float F_Schlick1(float f0, float u)
{
    return f0 + (1.0f - f0) * pow(1.0f - u, 5.0f);
}

// まわりの光の映りこみの割合（Karis の近い式。BRDF の表の代わり）
float2 EnvBRDFApprox(float NoV, float rough)
{
    const float4 c0 = float4(-1.0f, -0.0275f, -0.572f, 0.022f);
    const float4 c1 = float4(1.0f, 0.0425f, 1.04f, -0.04f);
    float4 r = rough * c0 + c1;
    float a004 = min(r.x * r.x, exp2(-9.28f * NoV)) * r.x + r.y;
    return float2(-1.04f, 1.04f) * a004 + r.zw;
}

// 空の色（向き R・ざらざら rough）。月はざらざらほど大きくぼやける（明るさの合計は同じ）
float3 SkyAt(float3 R, float rough)
{
    float3 c = lerp(SkyHorizon.rgb, SkyZenith.rgb, pow(saturate(R.y), 0.45f)) * kSkyReflect;
    float m = saturate(dot(R, normalize(MoonDir.xyz)));
    float n = exp2(lerp(11.0f, 3.0f, saturate(rough * 1.6f))); // 2048（鏡）→ 8（ざらざら）
    float3 moonColor = float3(0.85f, 0.90f, 1.0f) * Extra.y;
    c += moonColor * (0.0047f * (n + 1.0f) / (2.0f * PI)) * pow(m, n); // 月の円の明るさ × 大きさ を、ぼかしても同じに
    c += moonColor * 0.03f * pow(m, 6.0f); // 月のまわりのにじみ
    if (R.y < 0.0f)
        c = lerp(c, GroundAmbient.rgb * 0.5f, saturate(-R.y * 5.0f)); // 地平線より下は暗い地面
    return c;
}

// 指のあと・ほこり：場所で透明な塗りのざらざらを少し変える（これがあると急に本物っぽくなる）
float Hash21(float2 p)
{
    p = frac(p * float2(123.34f, 456.21f));
    p += dot(p, p + 45.32f);
    return frac(p.x * p.y);
}
float Noise2(float2 p)
{
    float2 i = floor(p), f = frac(p);
    f = f * f * (3.0f - 2.0f * f);
    return lerp(lerp(Hash21(i), Hash21(i + float2(1, 0)), f.x), lerp(Hash21(i + float2(0, 1)), Hash21(i + float2(1, 1)), f.x), f.y);
}
float Smudge(float3 wpos)
{
    float2 q = (wpos.xz + wpos.y * 0.37f) * kMeterInv;
    float n = Noise2(q * 6.0f) * 0.6f + Noise2(q * 23.0f) * 0.4f;
    float prints = smoothstep(0.62f, 0.8f, Noise2(q * 11.0f + 3.1f));
    return 0.02f * n + 0.06f * prints;
}

// 光 1 つぶん（kosenjouPS と明るさをそろえるため、全体に π をかけた形：地の色 × 光 × NoL が拡散）
float3 Shade(float3 albedo, float3 f0, float a, float coat, float ac, float3 N, float3 V, float3 L, float3 light)
{
    float3 H = normalize(L + V);
    float NoL = saturate(dot(N, L));
    float NoV = max(dot(N, V), 1e-4f);
    float NoH = saturate(dot(N, H));
    float LoH = saturate(dot(L, H));
    float3 Fr = D_GGX(NoH, a) * V_SmithGGXCorrelated(NoV, NoL, a) * F_Schlick(f0, LoH);
    float3 base = (albedo + PI * Fr) * NoL;
    float Fc = F_Schlick1(0.04f, LoH) * coat;
    float cc = D_GGX(NoH, ac) * V_Kelemen(LoH) * Fc;
    return (base * (1.0f - Fc) + PI * cc * NoL) * light;
}

float4 main(in KS_PS_IN input) : SV_Target
{
    float3 color0 = Material.Diffuse.rgb;
    float metal = Material.Diffuse.a;
    float rough = max(Material.Specular.x, Material.Specular.z * Material.Specular.y); // 塗りの下は少しぼやける
    float coat = Material.Specular.y;
    float coatRough = saturate(Material.Specular.z + Material.Specular.w * Smudge(input.wpos));

    float3 albedo = color0 * (1.0f - metal);
    float3 f0 = lerp(float3(0.04f, 0.04f, 0.04f), color0, metal);
    float a = max(rough * rough, 0.01f);
    float ac = max(coatRough * coatRough, 0.004f);

    float3 N = normalize(input.nrm);
    float3 V = normalize(CameraPos.xyz - input.wpos);
    if (dot(N, V) < 0.0f)
        N = -N; // 板の裏から見ている時は裏を表に
    
    //アンチエイリアシング
    float3 dNdx = ddx(N), dNdy = ddy(N);
    float kernel = min(0.5f * (dot(dNdx, dNdx) + dot(dNdy, dNdy)), 0.18f);
    a = sqrt(saturate(a * a + kernel));
    ac = sqrt(saturate(ac * ac + kernel));
    
    float NoV = max(dot(N, V), 1e-4f);

    // 月（影つき）
    float shadow = lerp(1.0f, ShadowAt(input.lpos), Params.w);
    float3 color = Shade(albedo, f0, a, coat, ac, N, V, normalize(ToLight.xyz), LightColor.rgb * shadow);

    // 夜の明かり（城のたいまつ・光の柱）
    int pointCount = (int) PointInfo.x;
    [loop]
    for (int pi = 0; pi < pointCount; pi++)
    {
        float3 toP = PointPos[pi].xyz - input.wpos;
        float pd = length(toP);
        float att = saturate(1.0f - pd / PointPos[pi].w);
        att *= att;
        att *= SpotK(pi, toP / max(pd, 0.001f));
        color += Shade(albedo, f0, a, coat, ac, N, V, toP / max(pd, 0.001f), PointColor[pi].rgb * att);
    }

    // まわりの光：ぼんやりした光（上は空、下は地面）＋ 空の映りこみ
    float heightFromGround = input.wpos.y - GroundHeightAt(input.wpos.x, input.wpos.z);
    float groundAO = lerp(1.0f, lerp(0.45f, 1.0f, saturate(heightFromGround / 45.0f)), Material.Ambient.w);
    float3 ambient = lerp(GroundAmbient.rgb, SkyAmbient.rgb, N.y * 0.5f + 0.5f) * groundAO;
    float3 R = reflect(-V, N);
    float spec0cc = saturate(1.0f + N.y * 1.2f) * groundAO;
    float2 ab = EnvBRDFApprox(NoV, rough);
    float env = albedo * ambient + SkyAt(R, rough) * (f0 * ab.x + ab.y) * spec0cc;
    float Fc = F_Schlick1(0.04f, NoV) * coat;
    env = env * (1.0f - Fc) + SkyAt(R, coatRough) * Fc * spec0cc;
    color += env;

    // かすみ（kosenjouPS と同じ）
    float dist = length(CameraPos.xyz - input.wpos);
    float fog = 1.0f - exp(-dist * FogColor.w);
    color = lerp(color, FogColor.rgb, fog);
    return float4(color, 1.0f);
}