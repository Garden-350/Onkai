#include "common.hlsl"

struct BAR_PS_IN
{
    float4 pos : SV_POSITION;
    float4 col : COLOR0;
    float2 tex : TEXCOORD0;
    float2 kind : TEXCOORD1;
};

BAR_PS_IN main(in VS_IN input)
{
    BAR_PS_IN o;
    float4 wpos = mul(float4(input.pos.xyz, 1.0f), World);
    o.pos = mul(mul(wpos, View), Projection);
    o.col = input.col;
    o.tex = input.tex;
    o.kind = input.nrm.xy;
    return o;
}