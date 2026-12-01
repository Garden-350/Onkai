// 古戦場：花と草（時間で育つ・風でゆれる）
//   NORMAL   ：根元の場所
//   TEXCOORD ：x = 0 茎・草 / 1 花びら、y = 茎の高さ
//   COLOR.a  ：咲く順番（0 = 早い、1 = 遅い）
#include "kosenjouCommon.hlsl"

KS_PS_IN main(in VS_IN input)
{
    KS_PS_IN o;
    float3 p = FlowerPos(input);   // 育つ・風でゆれる（kosenjouCommon.hlsl）

    o.pos = mul(mul(float4(p, 1.0f), View), Projection);
    o.wpos = p;
    o.nrm = float3(0.0f, 1.0f, 0.0f);     // 小さいので、上向きとしてやわらかく光らせる
    o.lpos = ToLightSpace(o.wpos, o.nrm);
    o.col = float4(input.col.rgb, 0.0f);  // a は咲く順番に使ったので、光る印は 0
    o.tex = float2(0.0f, 0.0f);
    return o;
}
