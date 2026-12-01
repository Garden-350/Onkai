// 古戦場：花と草の影の深さを描く（12/1）
//   画面に描く時（kosenjouFlowerVS）と同じ FlowerPos で、育ち具合と風のゆれを合わせる
//   ShadowMap::Begin で View・Projection が光のものになっている
#include "kosenjouCommon.hlsl"

float4 main(in VS_IN input) : SV_POSITION
{
    float3 p = FlowerPos(input);
    return mul(mul(float4(p, 1.0f), View), Projection);
}
