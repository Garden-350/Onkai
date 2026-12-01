// 古戦場：影の深さを描く（ShadowMap::Begin で View・Projection が光のものになっている）
#include "common.hlsl"

float4 main(in VS_IN input) : SV_POSITION
{
    float4 wpos = mul(float4(input.pos.xyz, 1.0f), World);
    return mul(mul(wpos, View), Projection);
}
