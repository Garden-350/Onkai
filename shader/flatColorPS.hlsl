#include "common.hlsl"

float4 main(in PS_IN input) : SV_Target
{
    return input.col;
}