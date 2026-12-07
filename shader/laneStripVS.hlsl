#include "common.hlsl"

PS_IN main(in VS_IN input)
{
    PS_IN o;
    matrix wvp = mul(mul(World, View), Projection);
    o.pos = mul(float4(input.pos.xyz, 1.0f), wvp);
    o.col = input.col;
    o.tex = input.tex;
    return o;
}
