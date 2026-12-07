#pragma once

//レーザーで焼き切る
//ゲームとエディターどっちでも同じものを使用。すべて時刻から計算する。
//使用物理：熱伝導・光・焼ける色・火花・レーンの落下

#include "LaneShow.h"
#include <vector>
#include <functional>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <algorithm>
#include <SimpleMath.h>
#undef min
#undef max

namespace LaserCut
{
	using Vec3 = DirectX::SimpleMath::Vector3;

	//調整用
	//laserCutPS.hlslにも同じ値を用意
	constexpr float kRoomK = 300.0f;	//まわりの温度（ケルビン）
	constexpr float kPeakK = 2450.0f;	//切り口の一番熱い温度
	constexpr float kGlowK = 800.0f;	//これより熱いと光って見える(ドレーバー点　798K)
	constexpr float kGlowGain = 3.4f;	//光の強さ
	constexpr float kDiffuse = 110.0f;	//熱の広がりやすさ　大きいほど焼け跡の幅が広い
	constexpr float kTau0 = 0.07f;		//切った瞬間の熱の幅を決める秒数。大きいほど熱が多く、長く光る
	constexpr float kCoolSec = 0.9f;	//空気へ熱が逃げる速さ
	constexpr float kKerfHalf = 1.1f;	//切り口の隙間の半分
	constexpr float kBeamTail = 0.05f;	//切り終わってからビームが消えるまで
	//=================================================================================
	constexpr float kDwellMax = 0.09f;	//端を溶かし始めるまでの最大秒
	constexpr float kGravity = 2600.0f;	//重力
	constexpr float kPieceLife = 1.8f;	//落ちる部分を描く秒数
	constexpr float kHingeSec = 0.12f;	//最後のつなぎ目が千切れるまでの秒数
	constexpr float kGasKick = 90.0f;	//アシストガスに押される速さ
	constexpr float kSlitDelay = 0.03f;	//幕：縦に切り始めるまで
	constexpr float kSlitSec = 0.22f;	//幕：中心を縦に切る秒数
	constexpr float kDoorOpenDeg = 80.0f;	//幕：扉が個の角度まで開いたら外れる
	constexpr float kExposure = 1.0f / 50.0f;	//火花の尾の長さ　カメラのシャッターが開いている秒数
	constexpr float kBeamReach = 1600.0f;	//ビームが来るところまでの距離
	constexpr int kSparkMain = 170;	//切っている間に出る火花の量
	constexpr int kSparkDwell = 45;	//溶かし初めに上へ跳ね上がる火花の量
	constexpr int kSparkKids = 4;	//弾けたときにわかれる数
	constexpr int kDrips = 24;		//切ったあとに落ちる溶けた玉
	constexpr int kSmoke = 45;		//煙

	//乱数
	inline uint32_t Mix(uint32_t x)
	{
		x ^= x >> 16; x *= 0x7feb352dU;
		x ^= x >> 15; x *= 0x846ca68bU;
		x ^= x >> 16;
		return x;
	}
	inline uint32_t SeedOf(const LaneShow::Lane& l, const LaneShow::Cut& c)
	{
		uint32_t bits = 0;
		std::memcpy(&bits, &c.time, sizeof(bits));
		return Mix(bits ^ Mix((uint32_t)(l.id + 1) * 0x9E3779B9U));
	}
	inline float Rand(uint32_t seed, uint32_t i, uint32_t k)
	{
		return (float)(Mix(seed ^ Mix(i * 0x85ebca6bU + k * 0xc2b2ae35U + 0x27d4eb2fU)) & 0xFFFFFFu) / 16777216.0f;
	}
	inline Vec3 RandDir(uint32_t seed, uint32_t i, uint32_t k)	//向きだけの乱数（球の上で均等）
	{
		float z = 2.0f * Rand(seed, i, k) - 1.0f;
		float a = 6.2831853f * Rand(seed, i, k + 1);
		float r = std::sqrt(std::max(0.0f, 1.0f - z * z));
		return Vec3(r * std::cos(a), r * std::sin(a), z);
	}
	inline float Smooth01(float x) { x = std::clamp(x, 0.0f, 1.0f); return x * x * (3.0f - 2.0f * x); }

	//時間
	struct Sweep	//レーザーが一本の線を切る時間
	{
		float on = 0.0f;	//ビーム起動
		float dwell = 0.0f;	//端を溶かしている秒
		float dur = 0.1f;	//線の端から端まで動く秒
		float End() const { return on + dwell + dur; }
		float PassTime(float u) const { return on + dwell + dur * u; }	//u(0~1)のところを通る時刻
		float BeamU(float t) const { return (t - on - dwell) / std::max(dur, 1e-4f); }	//t秒のビームの位置（0 より前・1 より先もある）
		bool BeamOn(float t) const { return t >= on && t <= End() + kBeamTail; }
	};
	//横に切る：切り終わりがc.timeになるようにc.burn秒前から切り始める
	inline Sweep CrossSweep(const LaneShow::Cut& c)
	{
		float burn = std::max(0.12f, c.burn);
		Sweep s;
		s.on = c.time - burn;
		s.dwell = std::min(kDwellMax, burn * 0.25f);
		s.dur = burn - s.dwell;
		return s;
	}
	//幕：横に切った後切り口の真ん中から判定円へ縦に切る
	inline Sweep SlitSweep(const LaneShow::Cut& c)
	{
		Sweep s;
		s.on = c.time + kSlitDelay;
		s.dwell = 0.02f;
		s.dur = kSlitSec;
		return s;
	}
	//どちらの端から切り始めるか（+1 = 画面の右の端、-1 = 左の端）
	inline float StartSign(const LaneShow::Lane& l, const LaneShow::Cut& c)
	{
		if (c.from != 0) return (c.from > 0) ? 1.0f : -1.0f;
		return (Rand(SeedOf(l, c), 7, 7) < 0.5f) ? -1.0f : 1.0f;
	}

	//形
	struct LaneGeo	//ある時刻のレーンの形
	{
		Vec3 judge;		//判定円（ずらし込み）
		Vec3 full;		//判定円から先の端まで（長さ 1 の時。傾き込み）
		Vec3 half;		//幅の半分（横の向き）
		Vec3 toCam;		//判定円からカメラへの向き（単位）
		Vec3 camPos;	//カメラの位置
		bool ok = false;
		Vec3 ToCamFrom(const Vec3& p) const { Vec3 d = camPos - p; d.Normalize(); return d; }
	};
	struct Line	//切る線
	{
		Vec3 start;		//レーザーが入る所
		Vec3 vec;		//start から反対の端まで
		Vec3 across;	//板の中で線に直角な向き（単位）。+ の側が「先」
		Vec3 normal;	//板の面の向き（単位。カメラと上の側）
		Vec3 beamFrom;	//ビームが出ている所（空の高い所。動かない）
		float Length() const { return vec.Length(); }
		Vec3 At(float u, float d = 0.0f) const { return start + vec * u + across * d; }
	};
	inline Vec3 PlateNormal(const LaneGeo& g)
	{
		Vec3 n = g.half.Cross(g.full);
		if (n.LengthSquared() < 1e-8f) n = g.toCam;
		n.Normalize();
		if (n.Dot(g.toCam + Vec3(0.0f, 0.6f, 0.0f)) < 0.0f) n = -n;
		return n;
	}
	//ビームが出ているところ：板の上の空。カメラより奥にして画面の上から差し込むように
	inline Vec3 MakeBeamFrom(const Line& L, const Vec3& toCam)
	{
		Vec3 back = -L.vec; back.Normalize();	//切り始めの端の向き
		Vec3 d = Vec3(0.0f, 1.0f, 0.0f) + back * 0.45f - toCam * 0.55f + L.normal * 0.3f;
		d.Normalize();
		return L.At(0.5f) + d * kBeamReach;
	}
	//sign（+1 = 画面の右の端から、-1 = 左の端から）を、half の向きに合わせた符号にする
	inline float ScreenSign(const LaneGeo& g, float at, float sign)
	{
		Vec3 right = g.ToCamFrom(g.judge + g.full * at).Cross(Vec3(0.0f, 1.0f, 0.0f));	//その場所から見た画面の右（左手系）
		return (g.half.Dot(right) >= 0.0f) ? sign : -sign;
	}
	inline Line CrossLine(const LaneGeo& g, float at, float screenSign)
	{
		const float sign = ScreenSign(g, at, screenSign);
		Line L;
		Vec3 c = g.judge + g.full * at;
		L.start = c + g.half * sign;
		L.vec = g.half * (-2.0f * sign);
		L.across = g.full; L.across.Normalize();
		L.normal = PlateNormal(g);
		L.beamFrom = MakeBeamFrom(L, g.ToCamFrom(c));
		return L;
	}
	inline Line SlitLine(const LaneGeo& g, float at)
	{
		Line L;
		L.start = g.judge + g.full * at;
		L.vec = -g.full * at;
		L.across = g.half; L.across.Normalize();
		L.normal = PlateNormal(g);
		L.beamFrom = MakeBeamFrom(L, g.toCam);
		return L;
	}

	//温度と色　シェーダーにも同じ式を用意
	//線をレーザーが通ってからtau秒、切り口の面からd離れたところの温度
	//qは入った熱の量　1=横に切る普通の速さ。速く切るほど熱が入らない
	inline float WakeK(float tau, float d, float q = 1.0f)
	{
		if (tau < 0.0f) return kRoomK;
		float s = kTau0 + tau;
		float amp = std::sqrt(kTau0 / s) * std::exp(-tau / kCoolSec);
		return kRoomK + (kPeakK - kRoomK) * q * amp * std::exp(-d * d / (4.0f * kDiffuse * s));
	}
	//その場所が一番熱くなった時の温度（焼け色を決める）
	inline float PeakK(float d, float q = 1.0f)
	{
		const float c = std::sqrt(2.0f * kDiffuse * kTau0 / 2.718282f);
		return kRoomK + (kPeakK - kRoomK) * q * std::min(1.0f, c / std::max(d, 1e-3f));
	}
	//切る速さで熱の量が変わる（レーザーの強さが同じなら、速いほど 1 か所に入る熱が少ない）
	constexpr float kRefSpeed = 300.0f;	//単位/秒。これで q = 1
	inline float HeatOf(float lineLength, float dur)
	{
		float speed = lineLength / std::max(dur, 1e-3f);
		return std::clamp(std::sqrt(kRefSpeed / std::max(speed, 1.0f)), 0.45f, 1.15f);
	}
	//熱で光る色（黒体放射）。返す色はそのまま加算で足せる明るさ
	inline Vec3 Glow(float kelvin)
	{
		if (kelvin < kGlowK * 0.9f) return Vec3::Zero;
		auto planck = [kelvin](float um) { return 1.0f / (um * um * um * um * um * (std::exp(std::min(80.0f, 14388.0f / (um * kelvin))) - 1.0f)); };
		float r = planck(0.610f), g = planck(0.549f), b = planck(0.465f);
		float m = std::max(r, std::max(g, b));
		float x = std::clamp((kelvin - kGlowK) / (kPeakK - kGlowK), 0.0f, 1.3f);
		float e = kGlowGain * std::pow(x, 1.7f);
		return Vec3(1.0f - std::exp(-e * r / m), 1.0f - std::exp(-e * g / m), 1.0f - std::exp(-e * b / m));
	}

	//板の動き
	struct Rigid	//from を中心に axis のまわりに angle 回して、中心を to へ動かす（ロドリゲスの回転）
	{
		Vec3 from, to;
		Vec3 axis = Vec3::UnitZ;
		float angle = 0.0f;
		Vec3 Rot(const Vec3& r) const
		{
			float c = std::cos(angle), s = std::sin(angle);
			return r * c + axis.Cross(r) * s + axis * (axis.Dot(r) * (1.0f - c));
		}
		Vec3 Apply(const Vec3& p) const { return to + Rot(p - from); }
	};
	struct Body	//切り離された板 1 枚（落ちる部分・幕の扉）
	{
		bool active = false;
		Rigid xf;			//切り離した時の位置 → 今の位置
		Vec3 omega;			//回る速さ（向き = 軸、長さ = rad/秒）
		Vec3 vel;			//重心の速さ
		Vec3 com;			//今の重心
		float alpha = 1.0f;	//濃さ
		Vec3 PointVel(const Vec3& movedP) const { return vel + omega.Cross(movedP - com); }
	};
	//H を軸の通る所にして、角加速度 alpha で回り始める。th 秒でちぎれて、そのあとは回りながら落ちる
	inline Body Hinged(const Vec3& H, const Vec3& C, const Vec3& axis, float alpha, float th, float t, const Vec3& kick)
	{
		Body b;
		b.active = true;
		if (t <= th)
		{
			b.xf.from = H; b.xf.to = H; b.xf.axis = axis; b.xf.angle = 0.5f * alpha * t * t;
			b.omega = axis * (alpha * t);
			b.com = b.xf.Apply(C);
			b.vel = b.omega.Cross(b.com - H);
			return b;
		}
		const float angTh = 0.5f * alpha * th * th, w = alpha * th;
		Rigid r0; r0.from = H; r0.to = H; r0.axis = axis; r0.angle = angTh;
		const Vec3 cTh = r0.Apply(C);
		const Vec3 vTh = (axis * w).Cross(cTh - H) + kick;
		const float s = t - th;
		const Vec3 g(0.0f, -kGravity, 0.0f);
		b.com = cTh + vTh * s + g * (0.5f * s * s);
		b.xf.from = C; b.xf.to = b.com; b.xf.axis = axis; b.xf.angle = angTh + w * s;
		b.omega = axis * w;
		b.vel = vTh + g * s;
		return b;
	}
	//ビームの向き（ビームの来る所 → 板）
	inline Vec3 BeamDir(const Line& L)
	{
		Vec3 d = L.At(0.5f) - L.beamFrom; d.Normalize();
		return d;
	}
	//横に切って落ちる部分。gRel は切り離した瞬間（c.time）のレーンの形、top は切る前の長さ（0〜1）
	inline Body PieceBody(const LaneShow::Lane& l, const LaneShow::Cut& c, float t, const LaneGeo& gRel, float top)
	{
		Body none;
		const float age = t - c.time;
		if (age < 0.0f || age > kPieceLife) return none;
		const float lenP = gRel.full.Length() * (top - c.at);
		if (lenP < 1.0f) return none;
		Line L = CrossLine(gRel, c.at, StartSign(l, c));
		const float W = L.Length();
		const Vec3 H = L.start + L.vec;						//レーザーが最後に通る所 = 最後までつながっている所
		const Vec3 C = L.At(0.5f) + L.across * (lenP * 0.5f);	//重心
		const Vec3 push = BeamDir(L);
		const Vec3 force = Vec3(0.0f, -kGravity, 0.0f) + push * (kGravity * 0.35f);
		const Vec3 r = C - H;
		const Vec3 tq = r.Cross(force) / (r.LengthSquared() + (W * W + lenP * lenP) / 12.0f);	//角加速度 = トルク ÷ 回りにくさ
		const float a = tq.Length();
		const Vec3 ax = (a > 1e-4f) ? tq / a : Vec3::UnitZ;
		Body b = Hinged(H, C, ax, a, kHingeSec, age, push * kGasKick);
		b.alpha = 1.0f - Smooth01((age - (kPieceLife - 0.35f)) / 0.35f);
		return b;
	}
	//幕の扉（side = -1 / +1）。外側の長い辺をちょうつがいにして開く
	inline float DoorStart(const LaneShow::Cut& c) { return SlitSweep(c).End(); }
	inline Body DoorBody(const LaneShow::Cut& c, float t, const LaneGeo& gRel, float side)
	{
		Body none;
		if (t < c.time || c.mode != LaneShow::CutMode::Curtain) return none;
		const float atLen = gRel.full.Length() * c.at;
		if (atLen < 1.0f) return none;
		Vec3 axisU = gRel.full; axisU.Normalize();
		const Vec3 H = gRel.judge + gRel.half * side + axisU * (atLen * 0.5f);			//ちょうつがいの真ん中
		const Vec3 C = gRel.judge + gRel.half * (side * 0.5f) + axisU * (atLen * 0.5f);	//扉の重心
		const float age = t - DoorStart(c);
		if (age <= 0.0f) { Body b; b.active = true; b.xf.from = H; b.xf.to = H; b.com = C; return b; }	//まだ動かない
		Line L = SlitLine(gRel, c.at);
		const Vec3 push = BeamDir(L);
		const Vec3 force = Vec3(0.0f, -kGravity, 0.0f) + push * (kGravity * 0.35f);
		const Vec3 r = C - H;
		float tq = r.Cross(force).Dot(axisU);
		const float a = std::max(8.0f, std::fabs(tq) / std::max(1.0f, r.LengthSquared() * 4.0f / 3.0f));	//扉の回りにくさ = 幅²/3
		const Vec3 ax = (tq >= 0.0f) ? axisU : -axisU;
		const float th = std::sqrt(2.0f * (kDoorOpenDeg * 0.01745329f) / a);
		Body b = Hinged(H, C, ax, a, th, age, push * (kGasKick * 0.5f));
		b.alpha = 1.0f - Smooth01((age - 0.8f) / 0.35f);
		if (age > 1.15f) b.active = false;
		return b;
	}

	//火花・溶けた玉
	struct Ballistic	//重力＋空気の抵抗（速さに比例）。式で解けるので時間を入れるだけで位置が出る
	{
		Vec3 p0, v0;
		float tauD = 0.3f;	//空気で速さが 1/e になる秒（小さい粒ほど短い）
		Vec3 Pos(float t) const
		{
			float e = 1.0f - std::exp(-t / tauD);
			return p0 + v0 * (tauD * e) + Vec3(0.0f, -kGravity, 0.0f) * (tauD * (t - tauD * e));
		}
		Vec3 Vel(float t) const
		{
			float x = std::exp(-t / tauD);
			return v0 * x + Vec3(0.0f, -kGravity, 0.0f) * (tauD * (1.0f - x));
		}
	};
	struct Spark { Vec3 head, tail; float kelvin = 0.0f; float size = 1.0f; };
	inline float CoolK(float T0, float tauT, float t) { return kRoomK + (T0 - kRoomK) * std::exp(-t / tauT); }
	inline float VisibleSec(float T0, float tauT) { return tauT * std::log(std::max(1.0001f, (T0 - kRoomK) / (kGlowK + 60.0f - kRoomK))); }

	//板にはね返る（板 = 点 P、向き n、u0〜u1・v0〜v1 の四角）。はね返ったら新しい飛び方を返す
	struct Plate { Vec3 o, eu, ev, n; };	//o + eu*u + ev*v（u, v は 0〜1）
	inline bool HitPlate(const Ballistic& b, float tEnd, const Plate& pl, float& tHit)
	{
		auto side = [&](float t) { return (b.Pos(t) - pl.o).Dot(pl.n); };
		const int kSteps = 12;
		float t0 = 0.0f, s0 = side(0.0f);
		for (int i = 1; i <= kSteps; i++)
		{
			float t1 = tEnd * (float)i / kSteps, s1 = side(t1);
			if (s0 > 0.0f && s1 <= 0.0f)
			{
				float a = t0, c = t1;
				for (int k = 0; k < 8; k++) { float m = 0.5f * (a + c); if (side(m) > 0.0f) a = m; else c = m; }
				Vec3 p = b.Pos(c) - pl.o;
				float u = p.Dot(pl.eu) / pl.eu.LengthSquared(), v = p.Dot(pl.ev) / pl.ev.LengthSquared();
				if (u >= 0.0f && u <= 1.0f && v >= 0.0f && v <= 1.0f) { tHit = c; return true; }
				return false;
			}
			t0 = t1; s0 = s1;
		}
		return false;
	}

	//1 本の線を切る間の火花を足す
	inline void SweepSparks(uint32_t seed, const Sweep& sw, const std::function<Line(float)>& lineAt, const Plate* plate, float now, std::vector<Spark>& out)
	{
		const int total = kSparkDwell + kSparkMain;
		for (int i = 0; i < total; i++)
		{
			const bool dwell = (i < kSparkDwell);
			float birth;
			if (dwell) birth = sw.on + sw.dwell * Rand(seed, i, 1);
			else { float k = ((float)(i - kSparkDwell) + Rand(seed, i, 1)) / (float)kSparkMain; birth = sw.PassTime(k); }
			if (now < birth) continue;
			const float age = now - birth;
			if (age > 2.5f) continue;

			const Line L = lineAt(birth);
			const float u = dwell ? 0.0f : std::clamp(sw.BeamU(birth), 0.0f, 1.0f);
			const Vec3 beam = BeamDir(L);
			Vec3 cutDir = L.vec; cutDir.Normalize();
			Vec3 dir;
			float speed;
			Ballistic b;
			if (dwell)	//溶かし始め：はね返って上へ
			{
				dir = -beam + RandDir(seed, i, 2) * 0.6f;
				speed = 700.0f + 1300.0f * Rand(seed, i, 4);
				b.p0 = L.At(u) + L.normal * 1.0f;
			}
			else		//切っている間：下へ抜けて、ビームより後ろへ流れる
			{
				dir = beam - cutDir * 0.45f + RandDir(seed, i, 2) * 0.35f;
				speed = 1300.0f + 1900.0f * std::pow(Rand(seed, i, 4), 0.7f);
				b.p0 = L.At(u) - L.normal * 1.0f;
			}
			dir.Normalize();
			const float size = 0.6f + 1.6f * Rand(seed, i, 5) * Rand(seed, i, 5);
			b.v0 = dir * speed;
			b.tauD = 0.12f + 0.35f * size / 2.2f;
			const float tauT = 0.18f + 0.45f * size / 2.2f;
			const float T0 = 2100.0f + 600.0f * Rand(seed, i, 6);
			float life = VisibleSec(T0, tauT);

			//空中ではじける（炭素が燃えて分かれる）
			const bool burst = !dwell && Rand(seed, i, 7) < 0.16f;
			const float tb = 0.05f + 0.2f * Rand(seed, i, 8);
			if (burst) life = std::min(life, tb);

			//板にはね返る（上へはねた火花が落ちてきた時）
			Ballistic cur = b;
			float tLocal = age, Tcur0 = T0, cool = 1.0f;
			bool bounced = false;
			if (dwell && plate)
			{
				float th;
				if (HitPlate(b, std::min(age, life), *plate, th))
				{
					Vec3 v = b.Vel(th), n = plate->n;
					float vn = v.Dot(n);
					cur.p0 = b.Pos(th) + n * 0.3f;
					cur.v0 = (v - n * vn) * 0.6f - n * (vn * 0.32f);
					tLocal = age - th;
					Tcur0 = CoolK(T0, tauT, th) * 0.92f;	//板にふれて少し冷える
					cool = 0.8f;
					bounced = true;
				}
			}
			if (age <= life)
			{
				Spark s;
				s.head = cur.Pos(tLocal);
				s.tail = cur.Pos(std::max(0.0f, tLocal - kExposure));
				s.kelvin = bounced ? CoolK(Tcur0, tauT * cool, tLocal) : CoolK(T0, tauT, age);
				s.size = size;
				out.push_back(s);
			}
			if (burst && age > tb)
			{
				const Vec3 pb = b.Pos(tb), vb = b.Vel(tb);
				const float Tb = std::min(2950.0f, CoolK(T0, tauT, tb) + 450.0f);	//はじける瞬間はまた熱くなる
				for (int k = 0; k < kSparkKids; k++)
				{
					Ballistic kid;
					kid.p0 = pb;
					kid.v0 = vb * 0.45f + RandDir(seed, i * 16 + k, 9) * (450.0f + 500.0f * Rand(seed, i * 16 + k, 10));
					kid.tauD = 0.08f;
					const float tk = age - tb, tauK = 0.10f + 0.05f * Rand(seed, i * 16 + k, 11);
					if (tk > VisibleSec(Tb, tauK)) continue;
					Spark s;
					s.head = kid.Pos(tk);
					s.tail = kid.Pos(std::max(0.0f, tk - kExposure));
					s.kelvin = CoolK(Tb, tauK, tk);
					s.size = 0.5f;
					out.push_back(s);
				}
			}
		}
	}

	//煙
	struct Puff { Vec3 pos; float radius = 1.0f; float alpha = 0.0f; float seed = 0.0f; float age = 0.0f; Vec3 light; };

	//一つの切るの今の様子をまとめて出す
	struct Scene
	{
		std::vector<Spark> sparks;
		std::vector<Puff> smoke;
	};
	//geoAt(t)：t 秒のレーンの形。topBefore：切る前の長さ（0〜1）
	inline void Particles(const LaneShow::Lane& l, const LaneShow::Cut& c, float now, const std::function<LaneGeo(float)>& geoAt, float topBefore, Scene& out)
	{
		const uint32_t seed = SeedOf(l, c);
		const float sign = StartSign(l, c);
		const Sweep cross = CrossSweep(c);
		if (now < cross.on) return;

		//横に切る火花（はね返る板 = 切っているレーン全体）
		{
			const LaneGeo g0 = geoAt(cross.on);
			Plate pl;
			pl.o = g0.judge - g0.half; pl.eu = g0.half * 2.0f; pl.ev = g0.full * std::max(topBefore, c.at); pl.n = PlateNormal(g0);
			SweepSparks(seed, cross, [&](float t) { return CrossLine(geoAt(t), c.at, sign); }, &pl, now, out.sparks);
		}
		//幕：縦に切る火花
		if (c.mode == LaneShow::CutMode::Curtain)
		{
			const Sweep slit = SlitSweep(c);
			SweepSparks(Mix(seed + 99), slit, [&](float) { return SlitLine(geoAt(c.time), c.at); }, nullptr, now, out.sparks);
		}

		//溶けた玉：切り離したあと、まだ熱い切り口からぽたぽた落ちる
		if (now >= c.time)
		{
			const LaneGeo gRel = geoAt(c.time);
			const Line Lrel = CrossLine(gRel, c.at, sign);
			for (int i = 0; i < kDrips; i++)
			{
				float birth = c.time + 0.7f * std::pow(Rand(seed, 500 + i, 1), 1.5f);
				if (now < birth) continue;
				float u = Rand(seed, 500 + i, 2);
				float T0 = WakeK(birth - cross.PassTime(u), 0.0f) * (0.95f + 0.1f * Rand(seed, 500 + i, 3));
				if (T0 < 1500.0f) continue;
				const bool onPiece = (i & 1) && c.mode == LaneShow::CutMode::Short;
				Ballistic b;
				b.tauD = 0.8f;
				Vec3 jitter = RandDir(seed, 500 + i, 4) * 40.0f;
				if (onPiece)
				{
					Body pb = PieceBody(l, c, birth, gRel, topBefore);
					if (!pb.active) continue;
					b.p0 = pb.xf.Apply(Lrel.At(u, kKerfHalf));
					b.v0 = pb.PointVel(b.p0) - Lrel.normal * 60.0f + jitter;
				}
				else
				{
					const Line Lb = CrossLine(geoAt(birth), c.at, sign);
					b.p0 = Lb.At(u, -kKerfHalf);
					b.v0 = -Lb.normal * 60.0f + jitter;
				}
				const float age = now - birth, tauT = 0.45f + 0.2f * Rand(seed, 500 + i, 5);
				if (age > VisibleSec(T0, tauT)) continue;
				Spark s;
				s.head = b.Pos(age);
				s.tail = b.Pos(std::max(0.0f, age - kExposure));
				s.kelvin = CoolK(T0, tauT, age);
				s.size = 1.8f + 1.2f * Rand(seed, 500 + i, 6);
				out.sparks.push_back(s);
			}
		}

		//煙：切っている所から立ちのぼる。切ったあとも熱い間は少し
		for (int i = 0; i < kSmoke; i++)
		{
			const bool during = (i < kSmoke * 2 / 3);
			float birth, u;
			if (during) { u = ((float)i + Rand(seed, 900 + i, 1)) / (float)(kSmoke * 2 / 3); birth = cross.PassTime(u); }
			else { u = Rand(seed, 900 + i, 1); birth = c.time + 2.5f * std::pow(Rand(seed, 900 + i, 2), 1.3f); }
			if (now < birth) continue;
			const float age = now - birth;
			if (age > 3.2f) continue;
			const Line L = CrossLine(geoAt(birth), c.at, sign);
			const float h = Rand(seed, 900 + i, 3);
			const float rise = 140.0f + 90.0f * h;
			const float up = rise * (age - 0.5f * (1.0f - std::exp(-age / 0.5f)));	//浮き上がる速さはだんだん上がる
			Vec3 sideU = L.vec; sideU.Normalize();
			Puff p;
			p.pos = L.At(u) + L.normal * (3.0f + 25.0f * age * std::exp(-age))
				+ Vec3(0.0f, up, 0.0f)
				+ sideU * (12.0f * std::sin(2.1f * age + h * 6.0f) + 18.0f * age)
				+ L.across * (8.0f * std::sin(1.7f * age + h * 11.0f));
			p.radius = 6.0f + 32.0f * std::sqrt(age) * (0.7f + 0.6f * h);
			float weight = during ? 1.0f : std::clamp((WakeK(birth - cross.PassTime(u), 0.0f) - 700.0f) / 900.0f, 0.0f, 1.0f) * 0.7f;
			p.alpha = 0.10f * (1.0f - std::exp(-age / 0.12f)) * std::exp(-age / 1.3f) * weight;
			if (p.alpha < 0.004f) continue;
			p.seed = h * 37.0f;
			p.age = age;
			//下の熱い所・ビームに照らされる
			float lit = std::exp(-age / 0.35f);
			p.light = (Glow(2200.0f) * 0.9f + Vec3(0.35f, 0.45f, 1.0f) * 0.4f) * (cross.BeamOn(now) ? lit : lit * 0.3f);
			out.smoke.push_back(p);
		}
	}
	//音を鳴らすタイミング
	enum Event { EvBeamOn = 1, EvRelease = 2 };
	inline int EventsBetween(const LaneShow::Lane& l, float t0, float t1)	//(t0, t1] の間に起きたこと
	{
		int ev = 0;
		for (const LaneShow::Cut& c : l.cuts)
		{
			float on = CrossSweep(c).on;
			if (on > t0 && on <= t1) ev |= EvBeamOn;
			if (c.time > t0 && c.time <= t1) ev |= EvRelease;
		}
		return ev;
	}
}

