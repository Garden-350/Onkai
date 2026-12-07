#include "LaserCutMesh.h"
#include <algorithm>
#include <cmath>
#undef max
#undef min

using namespace DirectX::SimpleMath;
using namespace LaneShow;
using namespace LaserCut;

namespace
{
	const Vector3 kBeatLineColor(0.70f, 0.85f, 1.00f);	//JudgeLineGuide の拍の線と同じ色
	constexpr float kBandHalf = 60.0f;					//切り口のまわりの熱を描く幅（片側）
	constexpr size_t kMaxHeatSpots = 4;
}

//形の部品
void LaserCutMesh::Quad(std::vector<LaserVertex>& out, const Vector3 p[4], const Vector2 uv[4],
	const Vector4& col, const Vector4& a, const Vector4& b, const Vector4& c)
{
	for (int k = 0; k < 4; k++)
	{
		LaserVertex v;
		v.pos = p[k];
		v.col = col;
		v.uv = uv[k];
		v.a = a; v.b = b; v.c = c;
		out.push_back(v);
	}
}

void LaserCutMesh::Ribbon(std::vector<LaserVertex>& out, const Vector3& p0, const Vector3& p1, float width,
	const Vector4& col, const Vector4& a, bool signedX, const Vector4& b)
{
	Vector3 along = p1 - p0;
	Vector3 toCam = m_In.camPos - (p0 + p1) * 0.5f;
	Vector3 side = along.Cross(toCam);
	if (side.LengthSquared() < 1e-8f) side = Vector3::UnitX;
	side.Normalize();
	side *= width * 0.5f;
	const float x0 = signedX ? -1.0f : 0.0f;
	Vector3 p[4] = { p0 - side, p0 + side, p1 + side, p1 - side };
	Vector2 uv[4] = { Vector2(x0, 0.0f), Vector2(1.0f, 0.0f), Vector2(1.0f, 1.0f), Vector2(x0, 1.0f) };
	Quad(out, p, uv, col, a, b, Vector4::Zero);
}

void LaserCutMesh::Sprite(std::vector<LaserVertex>& out, const Vector3& p, float radius, const Vector4& col, const Vector4& a)
{
	Vector3 toCam = m_In.camPos - p;
	toCam.Normalize();
	Vector3 right = Vector3::UnitY.Cross(toCam);
	if (right.LengthSquared() < 1e-6f) right = Vector3::UnitX;
	right.Normalize();
	Vector3 up = toCam.Cross(right);
	right *= radius; up *= radius;
	Vector3 q[4] = { p - right - up, p + right - up, p + right + up, p - right + up };
	Vector2 uv[4] = { Vector2(-1, -1), Vector2(1, -1), Vector2(1, 1), Vector2(-1, 1) };
	Quad(out, q, uv, col, a, Vector4::Zero, Vector4::Zero);
}

//切り口のまわり：熱（加算）と焼け跡（半透明）を同じ四角で 2 回
void LaserCutMesh::Band(const Line& L, float u0, float u1, float d0, float d1, float mask, const Sweep& sw,
	float fade, float seed, const Rigid* xf)
{
	if (d1 - d0 < 0.01f || u1 - u0 < 0.001f) return;
	Vector3 p[4] = { L.At(u0, d0), L.At(u1, d0), L.At(u1, d1), L.At(u0, d1) };
	if (xf) for (auto& q : p) q = xf->Apply(q);
	Vector2 uv[4] = { Vector2(u0, d0), Vector2(u1, d0), Vector2(u1, d1), Vector2(u0, d1) };
	const Vector4 b(sw.on, sw.dwell, sw.dur, fade);
	const float W = L.Length();
	const float q = HeatOf(W, sw.dur);
	Quad(glow, p, uv, Vector4(1, 1, 1, 1), Vector4(1.0f, mask, seed, W), b, Vector4(q, 0, 0, 0));
	Quad(under, p, uv, Vector4(1, 1, 1, 1), Vector4(2.0f, mask, seed, W), b, Vector4(q, 0, 0, 0));

	//遠くから見ると切り口は細すぎるので、熱い所の光がカメラの中でにじむ分を、カメラを向いた帯で足す
	const float now = m_In.now;
	const float dEdge = mask * kKerfHalf;
	auto at = [&](float u) { Vector3 q = L.At(u, dEdge); return xf ? xf->Apply(q) : q; };
	auto heatCol = [&](float u)
		{
			float tau = now - sw.PassTime(u);
			if (tau < 0.0f) return Vector3::Zero;
			return Glow(WakeK(tau, 0.0f, q)) * (0.55f * fade);
		};
	const int kSeg = 20;
	for (int k = 0; k < kSeg; k++)
	{
		float ua = u0 + (u1 - u0) * (float)k / kSeg, ub = u0 + (u1 - u0) * (float)(k + 1) / kSeg;
		Vector3 ca = heatCol(ua), cb = heatCol(ub);
		if (ca.x + cb.x < 0.004f) continue;
		Vector3 pa = at(ua), pb = at(ub);
		Vector3 side = (pb - pa).Cross(m_In.camPos - (pa + pb) * 0.5f);
		if (side.LengthSquared() < 1e-8f) continue;
		side.Normalize(); side *= 5.0f;
		Vector3 q[4] = { pa - side, pa + side, pb + side, pb - side };
		Vector3 cc[4] = { ca, ca, cb, cb };
		Vector2 quv[4] = { Vector2(-1, 0), Vector2(1, 0), Vector2(1, 1), Vector2(-1, 1) };
		for (int v = 0; v < 4; v++)
		{
			LaserVertex x;
			x.pos = q[v]; x.col = Vector4(cc[v].x, cc[v].y, cc[v].z, 1.0f); x.uv = quv[v];
			x.a = Vector4(9.0f, 0, 0, 0); x.b = Vector4::Zero; x.c = Vector4::Zero;
			glow.push_back(x);
		}
	}

	//冷めたあとも数秒残る火の粉（遠くからでも見える大きさの点）
	const uint32_t es = Mix((uint32_t)(seed * 1000.0f) + 77u);
	for (int e = 0; e < 14; e++)
	{
		float u = u0 + (u1 - u0) * Rand(es, e, 1);
		float tau = now - sw.PassTime(u);
		if (tau < 0.15f) continue;
		float h = Rand(es, e, 2);
		float life = 1.5f + 4.5f * h;
		float flick = 0.6f + 0.4f * std::sin(now * (5.0f + 7.0f * h) + h * 20.0f) * std::sin(now * (3.1f + 2.0f * h) + h * 7.0f);
		float I = std::exp(-tau / life) * Smooth01((tau - 0.15f) / 0.45f) * fade;
		if (I < 0.02f) continue;
		Vector3 col = Glow(950.0f + 350.0f * flick) * (3.0f * I);
		Sprite(glow, at(u), 3.2f, Vector4(col.x, col.y, col.z, 1.0f), Vector4(5.0f, 1.0f, 0, 0));
	}
}

//ビームと、当たっている所の光
void LaserCutMesh::BeamAndSpot(const Line& L, const Sweep& sw, float seed)
{
	const float now = m_In.now;
	if (!sw.BeamOn(now)) return;
	const float u = std::clamp(sw.BeamU(now), 0.0f, 1.08f);
	const Vector3 contact = L.At(u);
	const float on = Smooth01((now - sw.on) / 0.03f);
	const float off = 1.0f - Smooth01((now - sw.End()) / kBeamTail);
	const float I = on * off;
	if (I <= 0.001f) return;
	const bool dwelling = now < sw.on + sw.dwell;
	const Vector3 bc = m_In.beamColor;

	Ribbon(glow, contact, L.beamFrom, 26.0f, Vector4(bc.x, bc.y, bc.z, I), Vector4(8.0f, (L.beamFrom - contact).Length(), seed, 0.09f), true);

	const float boost = dwelling ? 1.4f : 1.0f;
	const Vector3 molten = Glow(2500.0f) * (1.2f * I * boost);
	Sprite(glow, contact, 90.0f * boost, Vector4(bc.x * 0.18f * I, bc.y * 0.18f * I, bc.z * 0.18f * I, 1.0f), Vector4(5.0f, 0.0f, seed, 0.0f));
	Sprite(glow, contact, 16.0f * boost, Vector4(molten.x, molten.y, molten.z, 1.0f), Vector4(5.0f, 2.0f, seed, 0.0f));
	Sprite(glow, contact + L.normal * 1.5f, 7.0f, Vector4(1.45f * I, 1.5f * I, 1.6f * I, 1.0f), Vector4(5.0f, 1.0f, seed, 0.0f));

	HeatSpot h;
	h.pos = contact;
	h.strength = I;
	h.radius = 60.0f;
	heat.push_back(h);
}

//切り離された板（ガラスのような板 / 増やしたレーンの帯）
void LaserCutMesh::PlateQuad(const Vector3 corner[4], const Body& body, const Vector3& normal, const Vector3& color, float alpha, bool strip, float v0, float v1, float x0, float x1)
{
	if (alpha <= 0.003f) return;
	Vector3 p[4];
	for (int k = 0; k < 4; k++) p[k] = body.xf.Apply(corner[k]);
	//光の反射：板がカメラに対して斜めになるほど明るい（フレネル）
	Vector3 n = body.xf.Rot(normal);
	Vector3 toCam = m_In.camPos - body.com; toCam.Normalize();
	float glint = std::pow(1.0f - std::fabs(n.Dot(toCam)), 4.0f);
	Vector2 uv[4] = { Vector2(x0, 0.0f), Vector2(x1, 0.0f), Vector2(x1, 1.0f), Vector2(x0, 1.0f) };
	Vector3 c = strip ? color : (color * 0.5f + Vector3(0.5f, 0.5f, 0.5f));
	Quad(glow, p, uv, Vector4(c.x, c.y, c.z, strip ? alpha * 0.55f : alpha), Vector4(3.0f, strip ? 1.0f : 0.0f, v0, v1), Vector4(glint, 0, 0, 0), Vector4::Zero);
}

//切り離された板に乗っている拍の線
void LaserCutMesh::MarksOn(const std::vector<BeatMark>& marks, float s0, float s1, const LaneGeo& g, float h0, float h1, const Body& body, float alpha)
{
	for (const BeatMark& m : marks)
	{
		if (m.s <= s0 + 0.002f || m.s > s1) continue;
		float I = m.intensity * alpha;
		if (I <= 0.002f) continue;
		Vector3 c = g.judge + g.full * m.s;
		Vector3 p0 = body.xf.Apply(c + g.half * h0), p1 = body.xf.Apply(c + g.half * h1);
		Ribbon(glow, p0, p1, m.width, Vector4(kBeatLineColor.x, kBeatLineColor.y, kBeatLineColor.z, I), Vector4(4.0f, 0, 0, 0));
	}
}

//全部
void LaserCutMesh::Build(const std::vector<Lane>& lanes, const LaserInput& in)
{
	under.clear(); glow.clear(); smoke.clear(); heat.clear();
	m_In = in;
	if (!in.geoAt) return;
	const float now = in.now;

	for (const Lane& l : lanes)
	{
		if (l.key < 0 || l.key >= 6) continue;
		const State st = Evaluate(l, now);
		const Vector3 laneCol = in.color ? in.color(l.key) : Vector3(1, 1, 1);

		//伸びて戻っている先が光る
		if (st.regrow >= 0.0f && st.alpha > 0.01f)
		{
			LaneGeo g = in.geoAt(l, now);
			Vector3 c = g.judge + g.full * st.regrow;
			Vector3 col = laneCol * 1.2f + Vector3(0.3f, 0.3f, 0.3f);
			Ribbon(glow, c - g.half, c + g.half, 6.0f, Vector4(col.x, col.y, col.z, 1.1f * st.alpha), Vector4(4.0f, 0, 0, 0));
			Ribbon(glow, c - g.half * 1.05f, c + g.half * 1.05f, 26.0f, Vector4(col.x, col.y, col.z, 0.25f * st.alpha), Vector4(4.0f, 0, 0, 0));
		}

		for (const Cut& c : l.cuts)
		{
			const Sweep cross = CrossSweep(c);
			if (now < cross.on) continue;
			if (Evaluate(l, c.time - 0.0001f).alpha < 0.01f) continue;	//見えていないレーンは切らない
			const float top = LenBeforeCut(l, c);
			if (top <= c.at + 0.001f) continue;	//切る所より短い
			const uint32_t seedI = SeedOf(l, c);
			const float seed = Rand(seedI, 1, 1) * 97.0f;
			const float sign = StartSign(l, c);
			float fade = 1.0f;	//焼け跡の残り具合（元の長さに戻ると消える）
			if (c.restoreAt >= 0.0f && now >= c.restoreAt) fade = 1.0f - Smooth01((now - c.restoreAt) / kRegrow);

			const LaneGeo gNow = in.geoAt(l, now);
			const float Llen = gNow.full.Length();

			if (now < c.time)
			{
				//切っている途中：切り口の両側に熱、ビーム
				Line L = CrossLine(gNow, c.at, sign);
				Band(L, 0.0f, 1.0f, -std::min(kBandHalf, c.at * Llen), std::min(kBandHalf, (top - c.at) * Llen), 0.0f, cross, 1.0f, seed, nullptr);
				BeamAndSpot(L, cross, seed);
			}
			else
			{
				const LaneGeo gRel = in.geoAt(l, c.time);
				const Line Lrel = CrossLine(gRel, c.at, sign);
				BeamAndSpot(CrossLine(gNow, c.at, sign), cross, seed);	//切り終わった直後、少しだけビームが残る
				if (!l.IsCopy() && in.beats) in.beats(l.key, c.time, m_Marks); else m_Marks.clear();

				if (c.mode == CutMode::Short)
				{
					//残ったレーンの切り口
					if (fade > 0.001f && st.alpha > 0.01f)
						Band(CrossLine(gNow, c.at, sign), 0.0f, 1.0f, -std::min(kBandHalf, c.at * Llen), 0.0f, -1.0f, cross, fade * st.alpha, seed, nullptr);

					//落ちる部分
					Body pb = PieceBody(l, c, now, gRel, top);
					if (pb.active)
					{
						const float lenP = gRel.full.Length() * (top - c.at);
						Vector3 corner[4] = { Lrel.At(0.0f, kKerfHalf), Lrel.At(1.0f, kKerfHalf), Lrel.At(1.0f, lenP), Lrel.At(0.0f, lenP) };
						PlateQuad(corner, pb, Lrel.normal, laneCol, pb.alpha, l.IsCopy(), c.at, top, 0.0f, 1.0f);
						MarksOn(m_Marks, c.at, top, gRel, -1.0f, 1.0f, pb, pb.alpha);
						Band(Lrel, 0.0f, 1.0f, 0.0f, std::min(kBandHalf, lenP), 1.0f, cross, pb.alpha, seed, &pb.xf);
					}
				}
				else
				{
					//幕：真ん中を縦に切って、2 枚の扉が開く
					const Sweep slit = SlitSweep(c);
					const Line S = SlitLine(gRel, c.at);
					BeamAndSpot(S, slit, seed + 13.0f);
					const float atLen = gRel.full.Length() * c.at;
					const float hw = gRel.half.Length();
					Vector3 axisU = gRel.full; axisU.Normalize();
					for (int k = 0; k < 2; k++)
					{
						const float side = (k == 0) ? -1.0f : 1.0f;
						Body db = DoorBody(c, now, gRel, side);
						if (!db.active) continue;
						const Vector3 in0 = gRel.judge + S.across * (side * kKerfHalf);
						const Vector3 out0 = gRel.judge + S.across * (side * hw);
						const Vector3 len = axisU * std::max(0.0f, atLen - kKerfHalf);
						Vector3 corner[4] = { in0, out0, out0 + len, in0 + len };
						PlateQuad(corner, db, S.normal, laneCol, db.alpha, l.IsCopy(), 0.0f, c.at, 0.5f, (side > 0.0f) ? 1.0f : 0.0f);	//外側の辺だけふちが光る
						MarksOn(m_Marks, -0.001f, c.at, gRel, (side > 0.0f) ? kKerfHalf / hw : -1.0f, (side > 0.0f) ? 1.0f : -kKerfHalf / hw, db, db.alpha);
						//横の切り口（扉の側の半分だけ）
						const bool firstHalf = ((side > 0.0f) == (ScreenSign(gRel, c.at, sign) > 0.0f));
						Band(Lrel, firstHalf ? 0.0f : 0.5f, firstHalf ? 0.5f : 1.0f, -std::min(kBandHalf, atLen), 0.0f, -1.0f, cross, db.alpha, seed, &db.xf);
						//縦の切り口
						Band(S, 0.0f, 1.0f, (side > 0.0f) ? 0.0f : -std::min(kBandHalf, hw), (side > 0.0f) ? std::min(kBandHalf, hw) : 0.0f, side, slit, db.alpha, seed + 5.0f, &db.xf);
					}
				}

				//冷めていく切り口のゆらゆら
				float Te = WakeK(now - cross.PassTime(0.5f), 0.0f);
				if (Te > 900.0f)
				{
					HeatSpot h;
					h.pos = CrossLine(gNow, c.at, sign).At(0.5f);
					h.strength = std::clamp((Te - 900.0f) / 1200.0f, 0.0f, 1.0f);
					h.radius = 45.0f;
					heat.push_back(h);
				}
			}

			//火花・溶けた玉・煙
			Scene sc;
			Particles(l, c, now, [&](float t) { return in.geoAt(l, t); }, top, sc);
			for (const Spark& s : sc.sparks)
			{
				Vector3 col = Glow(s.kelvin) * (0.55f + 0.45f * std::min(1.0f, s.size / 2.2f));
				if (col.x + col.y + col.z < 0.01f) continue;
				Vector3 tail = s.tail, head = s.head;
				Vector3 d = head - tail;
				float minLen = s.size * 1.2f;
				if (d.LengthSquared() < minLen * minLen)	//ほとんど止まっている玉は丸く見えるように
				{
					Vector3 dir = (d.LengthSquared() > 1e-6f) ? d / d.Length() : Vector3::UnitY;
					tail = head - dir * minLen;
				}
				Ribbon(glow, tail, head, 0.9f + 0.9f * s.size, Vector4(col.x, col.y, col.z, 1.0f), Vector4(6.0f, 0, 0, 0), true);
			}
			for (const Puff& p : sc.smoke)
			{
				Vector3 col = Vector3(0.36f, 0.36f, 0.38f) + p.light;
				col.x = std::min(col.x, 1.0f); col.y = std::min(col.y, 1.0f); col.z = std::min(col.z, 1.0f);
				Sprite(smoke, p.pos, p.radius, Vector4(col.x, col.y, col.z, p.alpha), Vector4(7.0f, p.seed, p.age, 0.0f));
			}
		}
	}

	//陽炎は強いものから 4 つまで
	std::sort(heat.begin(), heat.end(), [](const HeatSpot& a, const HeatSpot& b) { return a.strength > b.strength; });
	if (heat.size() > kMaxHeatSpots) heat.resize(kMaxHeatSpots);
}
