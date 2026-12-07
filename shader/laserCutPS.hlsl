//レーザーで焼き切るためのシェーダーです
//a.xが種類。

#include "common.hlsl"

cbuffer LaserParms : register(b6)
{
    float4 Now; //x = 曲の秒
    float4 BeamColor;   //rgb = ビームの色
}

struct LPS_IN
{
    float4 pos : SV_POSITION;
    float4 col : COLOR0;
    float2 uv : TEXCOORD0;
    float4 a : TEXCOORD1;
    float4 b : TEXCOORD2;
    float4 c : TEXCOORD3;
};

static const float kRoomK = 300.0f;
static const float kPeakK = 2450.0f;
static const float kGlowK = 800.0f;
static const float kGlowGain = 3.4f;
static const float kDiffuse = 110.0f;
static const float kTau0 = 0.07f;
static const float kCoolSec = 0.9f;
static const float kKerfHalf = 1.1f;
static const float kBeamTail = 0.05f;

//乱数
float Hash1(float2 p)
{
    p = frac(p * float2(123.34f, 456.21f));
    p += dot(p, p + 45.32f);
    return frac(p.x * p.y);
}
float Noise(float2 p)
{
    float2 i = floor(p), f = frac(p);
    float2 u = f * f * (3.0f - 2.0f * f);
    return lerp(lerp(Hash1(i), Hash1(i + float2(1, 0)), u.x),
                lerp(Hash1(i + float2(0, 1)), Hash1(i + float2(1, 1)), u.x), u.y);
}
float Fbm(float2 p)
{
    float s = 0.0f, amp = 0.5f;
    for (int k = 0; k < 4; k++)
    {
        s += amp * Noise(p);
        p = p * 2.03f + 17.1f;
        amp *= 0.5f;
    }
    return s;
}

//温度と色
//q=入った熱の量
float WakeK(float tau, float d, float q)
{
    if (tau < 0.0f)
        return kRoomK;
    float s = kTau0 + tau;
    float amp = sqrt(kTau0 / s) * exp(-tau / kCoolSec);
    return kRoomK + (kPeakK - kRoomK) * q * amp * exp(-d * d / (4.0f * kDiffuse * s));
}
float PeakK(float d, float q)
{
    float c = sqrt(2.0f * kDiffuse * kTau0 / 2.718282f);
    return kRoomK + (kPeakK - kRoomK) * q * min(1.0f, c / max(d, 1e-3f));
}
float Planck(float um, float kelvin)
{
    return 1.0f / (um * um * um * um * um * (exp(min(80.0f, 14388.0f / (um * kelvin))) - 1.0f));
}
float3 Glow(float kelvin)
{
    if (kelvin < kGlowK * 0.9f)
        return float3(0, 0, 0);
    float3 p = float3(Planck(0.610f, kelvin), Planck(0.549f, kelvin), Planck(0.465f, kelvin));
    p /= max(p.r, max(p.g, p.b));
    float x = clamp((kelvin - kGlowK) / (kPeakK - kGlowK), 0.0f, 1.3f);
    float e = kGlowGain * pow(x, 1.7f);
    return 1.0f - exp(-e * p);
}
//焼け色（その場所が一番熱くなった温度から）。rgb と 濃さ
float4 TemperColor(float peakK)
{
    static const float kK[8] = { 470.0f, 495.0f, 525.0f, 552.0f, 575.0f, 640.0f, 850.0f, 1350.0f };
    static const float4 kC[8] =
    {
        float4(0.80f, 0.70f, 0.40f, 0.00f), //ここまでは色が変わらない
        float4(0.74f, 0.64f, 0.38f, 0.14f), //麦わら色
        float4(0.52f, 0.36f, 0.22f, 0.18f), //茶
        float4(0.42f, 0.24f, 0.46f, 0.21f), //紫
        float4(0.22f, 0.30f, 0.60f, 0.24f), //青
        float4(0.34f, 0.42f, 0.56f, 0.24f), //薄い青灰
        float4(0.13f, 0.13f, 0.15f, 0.52f), //黒い酸化膜
        float4(0.06f, 0.05f, 0.05f, 0.82f)
    }; //焦げ
    if (peakK <= kK[0])
        return float4(0, 0, 0, 0);
    if (peakK >= kK[7])
        return kC[7];
    float4 r = kC[0];
    for (int k = 0; k < 7; k++)
    {
        if (peakK >= kK[k] && peakK < kK[k + 1])
            r = lerp(kC[k], kC[k + 1], (peakK - kK[k]) / (kK[k + 1] - kK[k]));
    }
    return r;
}

//1・2 の共通：切り口の形と、レーザーが通ってからの秒
struct CutPoint
{
    float u, d, x, tau, dd, beamU;
    bool beamOn, dwelling;
};
CutPoint ReadCut(LPS_IN i)
{
    CutPoint p;
    p.u = i.uv.x;
    p.d = i.uv.y;
    float seed = i.a.z, W = i.a.w;
    float on = i.b.x, dwell = i.b.y, dur = i.b.z;
    p.x = p.u * W;
    p.tau = Now.x - (on + dwell + dur * p.u);
    //切り口はまっすぐではない：細かい波（レーザーの筋）＋ノイズ
    float edge = kKerfHalf + 0.55f * (Fbm(float2(p.x * 0.18f, seed)) - 0.5f) * 2.0f + 0.22f * sin(p.x * 1.9f + seed * 3.0f);
    edge = max(0.3f, edge);
    p.dd = abs(p.d) - edge;
    p.beamU = (Now.x - on - dwell) / max(dur, 1e-4f);
    p.beamOn = (Now.x >= on) && (Now.x <= on + dwell + dur + kBeamTail);
    p.dwelling = (Now.x < on + dwell);
    return p;
}

float4 HeatGlow(LPS_IN i)
{
    float mask = i.a.y, seed = i.a.z, W = i.a.w, fade = i.b.w;
    CutPoint p = ReadCut(i);
    if (mask != 0.0f && mask * p.d < 0.0f)
        discard;

    float3 col = float3(0, 0, 0);
    float T = kRoomK;
    if (p.tau >= 0.0f)
    {
        if (p.dd < 0.0f && p.tau > 0.04f)
            discard; //溶けた所が抜けたあとは隙間
        T = WakeK(p.tau, max(p.dd, 0.0f), i.c.x);
    }
    if (p.beamOn)
    {
        //ビームの当たっている所：溶けた池と、そのまわりの予熱
        float bu = clamp(p.beamU, 0.0f, 1.08f);
        float2 r = float2((p.u - bu) * W, p.d);
        float rr = dot(r, r);
        float pool = exp(-rr / (2.0f * 5.5f * 5.5f)) * (p.dwelling ? 1.25f : 1.0f);
        float pre = exp(-rr / (2.0f * 14.0f * 14.0f)) * 0.22f;
        T = max(T, kRoomK + (kPeakK - kRoomK) * saturate(pool + pre));
        //プラズマの光が板に当たって散る
        float flick = 0.85f + 0.15f * Noise(float2(Now.x * 61.0f, seed));
        float spill = 1.0f / (1.0f + rr / (12.0f * 12.0f));
        col += (BeamColor.rgb * 0.22f + Glow(2300.0f) * 0.12f) * spill * flick;
    }
    col += Glow(T);

    //冷えたあとも切り口に残る火の粉（数秒かけて消える）
    if (p.tau > 0.0f)
    {
        float cell = floor(p.x / 2.2f + seed);
        float h = Hash1(float2(cell, seed));
        float life = 1.5f + 4.5f * h;
        float flick = 0.6f + 0.4f * Noise(float2(cell * 3.1f, Now.x * (4.0f + 6.0f * h)));
        float ddp = max(p.dd, 0.0f);
        float near = exp(-ddp * ddp / (2.0f * 1.2f * 1.2f));
        float ember = near * step(0.55f, h) * exp(-p.tau / life) * smoothstep(0.15f, 0.6f, p.tau);
        col += Glow(900.0f + 300.0f * flick) * ember * fade;
        col += Glow(860.0f + 80.0f * flick) * near * 0.35f * exp(-p.tau / 2.5f) * smoothstep(0.2f, 0.8f, p.tau) * fade;
    }
    return float4(col, 1.0f);
}

float4 Scorch(LPS_IN i)
{
    float mask = i.a.y, seed = i.a.z, fade = i.b.w;
    CutPoint p = ReadCut(i);
    if (mask != 0.0f && mask * p.d < 0.0f)
        discard;
    if (p.tau <= 0.0f || p.dd < 0.0f)
        discard;

    float q = i.c.x;
    float wob = 1.0f + 0.22f * (Fbm(float2(p.x * 0.12f, p.d * 0.15f + seed)) - 0.5f);
    float peak = PeakK(p.dd * wob, q);
    float4 tint = TemperColor(peak);
    if (peak > 1350.0f)    //焦げ：ざらざら、ところどころ灰
    {
        float n = Fbm(float2(p.x * 0.7f, p.d * 0.7f + seed));
        tint.rgb = lerp(float3(0.045f, 0.038f, 0.033f), float3(0.22f, 0.20f, 0.19f), step(0.72f, n));
        tint.a = 0.88f;
    }
    float reveal = 1.0f - smoothstep(650.0f, 1050.0f, WakeK(p.tau, p.dd, q)); // 光っている間は見えない。冷めると見えてくる
    float tPeak = p.dd * p.dd / (2.0f * kDiffuse) - kTau0; //熱が届いて一番熱くなる秒（遠いほど遅い）
    float formed = smoothstep(0.6f, 1.2f, p.tau / max(tPeak, 0.02f)); //焼け色は一番熱くなった時にできる
    tint.a *= reveal * formed * fade;
    if (tint.a <= 0.002f)
        discard;
    return tint;
}

float4 Plate(LPS_IN i)
{
    float2 uv = i.uv;
    float x = abs(uv.x * 2.0f - 1.0f);
    float shape;
    if (i.a.y < 0.5f)  //ガラスのような板（元からのレーン：ふちが少し光る。光が反射するとき明るい
    {
        float rail = smoothstep(0.86f, 0.97f, x) * (1.0f - smoothstep(0.97f, 1.0f, x));
        shape = (rail * 0.12f + 0.012f) * (1.0f + 3.0f * i.b.x);
    }
    else //帯（増やしたレーン：laneStripPS の帯と同じ形
    {
        float v = lerp(i.a.z, i.a.w, uv.y);
        float rim = smoothstep(0.7f, 0.98f, x) * (1.0f - smoothstep(0.98f, 1.0f, x));
        float body = 0.18f + 0.82f * rim;
        float fadeV = lerp(1.0f, 0.25f, v);
        float tipFade = 1.0f - smoothstep(0.92f, 1.0f, v);
        shape = body * fadeV * tipFade * (1.0f + 1.5f * i.b.x);
    }
    return float4(i.col.rgb, i.col.a * shape);
}

float4 LineGlow(LPS_IN i)  //judgeGuidePS の線と同じ形
{
    float x = abs(i.uv.x * 2.0f - 1.0f);
    float a = exp(-x * x * 4.0f) * i.col.a;
    float3 col = i.col.rgb + pow(saturate(1.0f - x), 6.0f) * 0.4f;
    return float4(col * max(1.0f, a), saturate(a));
}

float4 Sprite(LPS_IN i)
{
    float r2 = dot(i.uv, i.uv);
    if (r2 >= 1.0f)
        discard;
    float shape;
    if (i.a.y < 0.5f)
        shape = exp(-r2 * 4.0f) * (1.0f - r2);
    else if (i.a.y < 1.5f)
        shape = exp(-r2 * 18.0f);
    else
    {
        float n = Noise(i.uv * 3.0f + float2(Now.x * 23.0f, i.a.z));
        shape = exp(-r2 * 6.0f) * (0.75f + 0.5f * n);
    }
    return float4(i.col.rgb * shape, 1.0f);
}

float4 SparkStreak(LPS_IN i)
{
    float across = exp(-i.uv.x * i.uv.x * 3.0f);
    float along = 0.35f + 0.65f * pow(saturate(i.uv.y), 1.5f);
    return float4(i.col.rgb * across * along, 1.0f);
}

float4 Smoke(LPS_IN i)
{
    float r = length(i.uv);
    if (r >= 1.0f)
        discard;
    float n = Fbm(i.uv * 2.2f + float2(i.a.y, i.a.y * 0.37f) + float2(0.0f, -i.a.z * 0.25f));
    float dens = saturate((1.0f - r) * 1.4f) * smoothstep(0.35f, 0.85f, n) * 1.6f; // すじっぽく、うすく
    float alpha = i.col.a * dens * (1.0f - smoothstep(0.6f, 1.0f, r));
    if (alpha <= 0.002f)
        discard;
    return float4(i.col.rgb * (0.8f + 0.4f * n), alpha);
}

float4 Beam(LPS_IN i)
{
    float x = i.uv.x;
    float dist = saturate(i.uv.y) * i.a.y;
    float scatter = 0.25f + 0.75f * exp(-dist / 220.0f); //当たる所の近くは煙で光が散って明るい
    float coreR = max(i.a.w, 0.02f);
    float core = exp(-(x / coreR) * (x / coreR));
    float halo = exp(-x * x * 5.0f) * 0.35f;
    float flick = 0.92f + 0.08f * Noise(float2(Now.x * 60.0f, i.a.z));
    float3 col = (BeamColor.rgb * (halo + core) + core * 0.9f) * scatter * flick * i.col.a;
    return float4(col, 1.0f);
}

float4 Glare(LPS_IN i)
{
    float across = exp(-i.uv.x * i.uv.x * 3.5f);
    return float4(i.col.rgb * across, 1.0f);
}

float4 main(in LPS_IN i) : SV_Target
{
    float kind = i.a.x;
    if (kind < 1.5f)
        return HeatGlow(i);
    if (kind < 2.5f)
        return Scorch(i);
    if (kind < 3.5f)
        return Plate(i);
    if (kind < 4.5f)
        return LineGlow(i);
    if (kind < 5.5f)
        return Sprite(i);
    if (kind < 6.5f)
        return SparkStreak(i);
    if (kind < 7.5f)
        return Smoke(i);
    if (kind < 8.5f)
        return Beam(i);
    return Glare(i);
}