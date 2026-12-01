// スカイドーム：カメラを包む球。どの方向を見ているかをピクセルシェーダーに渡す
#include "kosenjouCommon.hlsl"

struct SKY_PS_IN
{
    float4 pos : SV_POSITION;
    float3 dir : TEXCOORD0;     // カメラから見た方向
};

SKY_PS_IN main(in VS_IN input)
{
    SKY_PS_IN o;
    float4 wpos = mul(float4(input.pos.xyz, 1.0f), World);
    o.pos = mul(mul(wpos, View), Projection);
    o.pos.z = o.pos.w * 0.99999f;   // 一番奥に貼りつける（どんなに大きい物よりも後ろ）
    o.dir = input.pos.xyz;          // 球の頂点 = 真ん中から見た方向
    return o;
}
