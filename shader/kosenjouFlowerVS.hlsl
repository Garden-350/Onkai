// 古戦場：花と草（時間で育つ・風でゆれる）
//   NORMAL   ：根元の場所
//   TEXCOORD ：x = 0 茎・草 / 1 花びら、y = 茎の高さ
//   COLOR.a  ：咲く順番（0 = 早い、1 = 遅い）
#include "kosenjouCommon.hlsl"

KS_PS_IN main(in VS_IN input)
{
    KS_PS_IN o;
    float3 p = FlowerPos(input); // 育つ・風でゆれる（kosenjouCommon.hlsl）
    float3 base = input.nrm.xyz;
    float stemH = max(input.tex.y, 1.0f);

    // 向き：花びらは「花の真ん中の少し下」から外へ向く向き（お椀の外がわ）→ 花全体がまるく光る
    //       草・茎・葉は、ほぼ上向きで、茎から少し外へ
    float3 N;
    if (input.tex.x > 1.5f)
    {
        float3 head = base + float3(0.0f, stemH, 0.0f);
        N = normalize(input.pos.xyz - (head - float3(0.0f, 5.0f, 0.0f)));
    }
    else
    {
        float3 d = input.pos.xyz - base;
        d.y = 0.0f;
        N = normalize(d * 0.35f + float3(0.0f, 1.0f, 0.0f));
    }

    o.pos = mul(mul(float4(p, 1.0f), View), Projection);
    o.wpos = p;
    o.nrm = N;
    o.lpos = ToLightSpace(o.wpos, o.nrm);
    o.col = float4(input.col.rgb, saturate((p.y - base.y) / stemH)); // a：根元 0 → てっぺん 1
    o.tex = float2(input.tex.x, input.col.a); // x：種類＋長さの位置、y：横の位置
    return o;
}
