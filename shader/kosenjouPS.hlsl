// 古戦場：光・影・逆光・夜の窓の光・かすみ
#include "kosenjouCommon.hlsl"

Texture2D BaseTex : register(t0);                   // モデルの絵・地面の絵
SamplerState BaseSmp : register(s0);                // 繰り返して貼る（Renderer が作ったもの）
Texture2D ShadowTex : register(t1);
SamplerComparisonState ShadowSmp : register(s1);

// 影：1 = 光が当たる、0 = 影
//   まわりの 12 か所（円の中にばらけた点：ポアソン円盤）を調べて平均する → ふちがなめらかで、格子の模様が出にくい
static const float2 kPoisson[12] =
{
    float2(-0.326f, -0.406f), float2(-0.840f, -0.074f), float2(-0.696f,  0.457f), float2(-0.203f,  0.621f),
    float2( 0.962f, -0.195f), float2( 0.473f, -0.480f), float2( 0.519f,  0.767f), float2( 0.185f, -0.893f),
    float2( 0.507f,  0.064f), float2( 0.896f,  0.412f), float2(-0.322f, -0.933f), float2(-0.792f, -0.598f)
};
float ShadowAt(float4 lpos)
{
    float3 p = lpos.xyz / lpos.w;
    float2 uv = float2(p.x * 0.5f + 0.5f, -p.y * 0.5f + 0.5f);
    if (uv.x < 0.0f || uv.x > 1.0f || uv.y < 0.0f || uv.y > 1.0f || p.z > 1.0f) return 1.0f;

    float depth = p.z - ShadowParams.y;     // 少し手前にずらして比べる（ぶつぶつ模様よけ）
    float sum = 0.0f;
    [unroll] for (int i = 0; i < 12; i++)
    {
        sum += ShadowTex.SampleCmpLevelZero(ShadowSmp, uv + kPoisson[i] * ShadowParams.z, depth);
    }
    return sum / 12.0f;
}

float4 main(in KS_PS_IN input) : SV_Target
{
    // 物の色：頂点の色 × マテリアルの色（× 絵）
    //   Material.Specular：x = 逆光の縁を光らせるか、y = 色の a を光る印に使うか、z・w = 絵の uv の倍率とずらし
    float3 albedo = input.col.rgb * Material.Diffuse.rgb;
    if (Material.TextureEnable)
    {
        float4 t = BaseTex.Sample(BaseSmp, input.tex * Material.Specular.z + Material.Specular.w);
        clip(t.a - 0.5f);   // 絵の透明な所は描かない（葉っぱ・花の絵など）
        albedo *= t.rgb;
    }
    float3 N = normalize(input.nrm);
    float3 V = normalize(CameraPos.xyz - input.wpos);
    if (dot(N, V) < 0.0f) N = -N;   // 板の裏から見ている時は、裏を表として扱う

    // 直接の光（太陽・月）× 影
    float ndl = saturate(dot(N, ToLight.xyz));
    float shadow = lerp(1.0f, ShadowAt(input.lpos), Params.w);
    float3 direct = LightColor.rgb * ndl * shadow;

    // まわりの光：上を向いた面は空の色、下を向いた面は地面の照り返し
    float3 ambient = lerp(GroundAmbient.rgb, SkyAmbient.rgb, N.y * 0.5f + 0.5f);

    // 足元を暗くする：地面に近い所ほど、まわりの光が届きにくい（物が地面に立っている感じ）
    //   Material.Ambient.w = 1 の物だけ（地面そのものは 0）
    float heightFromGround = input.wpos.y - GroundHeightAt(input.wpos.x, input.wpos.z);
    float groundAO = lerp(1.0f, lerp(0.45f, 1.0f, saturate(heightFromGround / 45.0f)), Material.Ambient.w);
    ambient *= groundAO;

    float3 color = albedo * (direct + ambient);

    // 夜の明かり（篝火・城のたいまつ）：近いほど明るい。影は付けない（12/1）
    //   0.25 を足して、明かりに背を向けた面も少しだけ照らす（炎のまわりがふわっと明るくなる）
    int pointCount = (int)PointInfo.x;
    [loop] for (int pi = 0; pi < pointCount; pi++)
    {
        float3 toP = PointPos[pi].xyz - input.wpos;
        float pd = length(toP);
        float att = saturate(1.0f - pd / PointPos[pi].w);
        att *= att;
        att *= SpotK(pi, toP / max(pd, 0.001f));    //スポットライト
        float pndl = saturate(dot(N, toP / max(pd, 0.001f)) * 0.75f + 0.25f);
        color += albedo * PointColor[pi].rgb * (att * pndl);
    }

    // 逆光の縁：光がカメラの向こうにある時、輪郭だけが光る（Material.Specular.x が 1 の物だけ）
    float rim = pow(1.0f - saturate(dot(N, V)), 3.0f);
    float back = saturate(dot(-V, ToLight.xyz) * 0.5f + 0.5f);
    color += RimColor.rgb * rim * back * Material.Specular.x;

    // 窓や水晶：夕方〜夜ほど光る（色の a が光る所の印）
    color += input.col.rgb * input.col.a * GlowColor.w * Material.Specular.y;

    // かすみ：遠いほど地平線の色に近づく（魔法都市が空になじむ）
    float dist = length(CameraPos.xyz - input.wpos);
    float fog = 1.0f - exp(-dist * FogColor.w);
    color = lerp(color, FogColor.rgb, fog);

    return float4(color, 1.0f);
}
