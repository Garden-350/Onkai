// 古戦場：花と草（時間で育つ・風でゆれる）
//   NORMAL   ：根元の場所
//   TEXCOORD ：x = 0 茎・草 / 1 花びら、y = 茎の高さ
//   COLOR.a  ：咲く順番（0 = 早い、1 = 遅い）
#include "kosenjouCommon.hlsl"

KS_PS_IN main(in VS_IN input)
{
    KS_PS_IN o;
    float3 base = input.nrm.xyz;
    float seed = input.col.a;
    float stemH = max(input.tex.y, 1.0f);
    bool isPetal = input.tex.x > 0.5f;

    // 育ち具合：Params.y（花の開き 0〜1）が自分の順番を越えた所から伸びる
    float grow = saturate((Params.y * 1.4f - seed * 0.9f) / 0.5f);
    float stemScale = saturate(grow * 1.6f);            // 先に茎が伸びて
    float petalScale = saturate(grow * 2.0f - 0.8f);    // あとから花びらが開く

    float3 local = input.pos.xyz - base;
    float3 headLocal = float3(0.0f, stemH, 0.0f);
    float3 p;
    if (isPetal)
        p = base + headLocal * stemScale + (local - headLocal) * petalScale;
    else
        p = base + local * stemScale;

    // 風：上の方ほど大きくゆれる。場所ごとに少しずつずれて、波のように見える
    float h01 = saturate((p.y - base.y) / stemH);
    float t = Params.x;
    float sway = sin(t * 1.6f + base.x * 0.035f + base.z * 0.02f) * 2.5f + sin(t * 3.1f + base.z * 0.05f) * 0.8f;
    p.x += sway * h01 * h01 * Extra.z;
    p.z += sway * 0.35f * h01 * h01 * Extra.z;

    o.pos = mul(mul(float4(p, 1.0f), View), Projection);
    o.wpos = p;
    o.nrm = float3(0.0f, 1.0f, 0.0f);     // 小さいので、上向きとしてやわらかく光らせる
    o.lpos = ToLightSpace(o.wpos, o.nrm);
    o.col = float4(input.col.rgb, 0.0f);  // a は咲く順番に使ったので、光る印は 0
    o.tex = float2(0.0f, 0.0f);
    return o;
}
