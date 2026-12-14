// ============================================================
// 古戦場（Kosenjou）のシェーダーで共通に使うもの
//   b7 の中身は Kosenjou.h の KosenjouCB と同じ並びにする
// ============================================================
#include "common.hlsl"

cbuffer KosenjouBuffer : register(b7)
{
    matrix LightViewProj; // 光から見た行列
    float4 ToLight; // xyz：地面 → 光（昼は太陽、夜は月）
    float4 LightColor; // rgb：光の色と強さ
    float4 SkyAmbient; // 上から来るまわりの明るさ
    float4 GroundAmbient; // 下から来るまわりの明るさ
    float4 FogColor; // rgb：かすみの色、w：濃さ
    float4 CameraPos; // xyz：カメラの場所
    float4 Params; // x：時間（秒） y：花の開き z：シャドウマップ 1 ピクセル w：影の濃さ
    float4 RimColor; // rgb：逆光の縁の色
    float4 GlowColor; // w：窓や水晶が光る強さ
    float4 SkyZenith; // 空のてっぺんの色
    float4 SkyHorizon; // 地平線の色
    float4 SunDir; // xyz：地面 → 太陽、w：太陽の高さ
    float4 SunGlow; // rgb：太陽のまわりの光の色、w：夕焼けの強さ
    float4 Extra; // x：星の量 y：月の明るさ z：風の強さ
    float4 MoonDir; // xyz：地面 → 月
    float4 ShadowParams; // x：法線の方へずらす量（ユニット） y：深さのずらし z：ぼかしの広さ（uv）
    float4 PointPos[24]; // 夜の明かり（篝火・たいまつ） xyz：場所 w：届く距離（Kosenjou::kMaxPointLights と同じ数）
    float4 PointColor[24]; // rgb：色×強さ
    float4 PointInfo; // x：明かりの数
    float4 PointDir[24];    //スポットライト　xyz:光が向く方向
}

// 頂点シェーダー → ピクセルシェーダー
struct KS_PS_IN
{
    float4 pos : SV_POSITION;
    float3 wpos : TEXCOORD0; // ワールドの場所
    float3 nrm : TEXCOORD1; // ワールドの法線
    float4 lpos : TEXCOORD2; // 光から見た場所（影を調べる用）
    float4 col : COLOR0; // rgb：色、a：光る所の印
    float2 tex : TEXCOORD3; // 絵の場所（モデル・地面の絵）
};

// 影を調べるための「光から見た場所」。法線の向きに少しずらして、自分で自分に影を落とす（ぶつぶつ模様）のを防ぐ
//   ずらす量はシャドウマップ 1 ピクセルの大きさに合わせて C++ が決める（ShadowParams.x）
float4 ToLightSpace(float3 wpos, float3 nrm)
{
    return mul(float4(wpos + nrm * ShadowParams.x, 1.0f), LightViewProj);
}

// 地面の高さ（Kosenjou::GroundHeight と同じ式。足元を暗くするのに使う）
float GroundHeightAt(float x, float z)
{
    float ax = abs(x);
    return -120.0f
        + 14.0f * cos(ax * 0.0045f) * sin(z * 0.0032f + 0.6f)
        + 6.0f * cos(ax * 0.012f + z * 0.009f)
        + 0.012f * max(0.0f, z - 600.0f)
        + 70.0f * exp(-(x * x + (z - 120.0f) * (z - 120.0f)) / (2.0f * 260.0f * 260.0f)); // 丘：Kosenjou.h の kHillX = 0・kHillZ = 120・kHillHeight = 70・kHillRadius = 260 と同じ）
}

// 花と草の場所：花の頂点シェーダーと、影の絵を描く頂点シェーダーで同じ動きにするため、ここにまとめた）
//   NORMAL   ：根元の場所
//   TEXCOORD ：x = 0 茎・草 / 1 花びら、y = 茎の高さ
//   COLOR.a  ：咲く順番（0 = 早い、1 = 遅い）
float FlowerSeed(VS_IN input)
{
    if (input.tex.x < 0.5f)
        return input.col.a;
    float h = frac(sin(dot(input.nrm.xz, float2(12.9898f, 78.233f))) + 43758.5453f);
    return lerp(0.25f, 1.0f, h);
}


float3 FlowerPos(VS_IN input)
{
    float3 base = input.nrm.xyz;
    float seed = input.col.a;
    float stemH = max(input.tex.y, 1.0f);
    bool isPetal = input.tex.x > 0.5f;

    // 育ち具合：Params.y（花の開き 0〜1）が自分の順番を越えた所から伸びる
    float grow = saturate((Params.y * 1.4f - seed * 0.9f) / 0.5f);
    float stemScale = saturate(grow * 1.6f); // 先に茎が伸びて
    float petalScale = saturate(grow * 2.0f - 0.8f); // あとから花びらが開く

    float3 local = input.pos.xyz - base;
    float3 headLocal = float3(0.0f, stemH, 0.0f);
    float3 p;
    if (isPetal)
        p = base + headLocal * stemScale + (local - headLocal) * petalScale;
    else
        p = base + local * stemScale;

    // 風：上の方ほど大きくゆれる。場所ごとに少しずつずれて、波のように見える
    float h01 = saturate((p.y - base.y) / stemH);
    float t = Params.x;
    float sway = sin(t * 1.6f + base.x * 0.035f + base.z * 0.02f) * 2.5f + sin(t * 3.1f + base.z * 0.05f) * 0.8f;
    p.x += sway * h01 * h01 * Extra.z;
    p.z += sway * 0.35f * h01 * h01 * Extra.z;
    return p;
}

float SpotK(int i, float3 L)
{
    float3 d = PointDir[i].xyz;
    if (dot(d, d) < 1e-6f)
        return 1.0f;    //向きなかったら点光源
    float c = dot(-L, d);   //明かり->その点　光の向きのcos
    return smoothstep(PointDir[i].w, PointColor[i].w, c);   //外の縁->内の縁
}
