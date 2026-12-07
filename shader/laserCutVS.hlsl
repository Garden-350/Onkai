#include "common.hlsl"

struct LVS_IN
{
    float3 pos : POSITION0;
    float4 col : COLOR0;
    float2 uv : TEXCOORD0;
    float4 a : TEXCOORD1;
    float4 b : TEXCOORD2;
    float4 c : TEXCOORD3;
};

struct LPS_IN
{
    float4 pos : SV_POSITION;
    float4 col : COLOR0;
    float2 uv : TEXCOORD0;
    float4 a : TEXCOORD1;
    float4 b : TEXCOORD2;
    float4 c : TEXCOORD3;
};

LPS_IN main(in LVS_IN i)
{
    LPS_IN o;
    o.pos = mul(mul(float4(i.pos, 1.0f), View), Projection);
    o.col = i.col;
    o.uv = i.uv;
    o.a = i.a;
    o.b = i.b;
    o.c = i.c;
    return o;
}