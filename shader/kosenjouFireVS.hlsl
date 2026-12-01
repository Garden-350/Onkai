// 炎（12/1）：たいまつ・篝火の火。いつもカメラの方を向く縦長の板（ビルボード）
//   World の場所 = 炎の根元、World の大きさ = 炎の大きさ
#include "kosenjouCommon.hlsl"

struct FIRE_PS_IN
{
    float4 pos  : SV_POSITION;
    float2 uv   : TEXCOORD0;    // x：-1〜1（左右）、y：0〜1（下 → 上）
    float  seed : TEXCOORD1;    // 炎ごとに模様をずらす数
};

FIRE_PS_IN main(in VS_IN input)
{
    FIRE_PS_IN o;
    float3 base = mul(float4(0.0f, 0.0f, 0.0f, 1.0f), World).xyz;
    float size = length(mul(float4(1.0f, 0.0f, 0.0f, 0.0f), World).xyz);

    // 縦はまっすぐのまま、横だけカメラの方を向く（火は上へ燃えるので、縦は傾けない）
    float3 toCam = CameraPos.xyz - base;
    toCam.y = 0.0f;
    toCam = normalize(toCam + float3(0.0001f, 0.0f, 0.0f));
    float3 right = normalize(cross(float3(0.0f, 1.0f, 0.0f), toCam));

    // 板は炎より大きめ（まわりのぼんやりした光の分）。炎の根元は板の下から 13% の所
    float w = size * 2.2f;
    float h = size * 3.4f;
    float3 wpos = base + right * (input.pos.x * w) + float3(0.0f, 1.0f, 0.0f) * ((input.pos.y - 0.13f) * h);

    o.pos = mul(mul(float4(wpos, 1.0f), View), Projection);
    o.uv = float2(input.pos.x * 2.0f, input.pos.y);
    o.seed = frac(sin(dot(base.xz, float2(12.9898f, 78.233f))) * 43758.5453f);
    return o;
}
