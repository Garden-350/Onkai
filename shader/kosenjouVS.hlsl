// 古戦場：地面と物（影を受けて光る）
#include "kosenjouCommon.hlsl"

KS_PS_IN main(in VS_IN input)
{
    KS_PS_IN o;
    float4 wpos = mul(float4(input.pos.xyz, 1.0f), World);
    o.pos = mul(mul(wpos, View), Projection);
    o.wpos = wpos.xyz;
    o.nrm = normalize(mul(float4(input.nrm.xyz, 0.0f), World).xyz);
    o.lpos = ToLightSpace(o.wpos, o.nrm);
    o.col = input.col;
    o.tex = input.tex;
    return o;
}
