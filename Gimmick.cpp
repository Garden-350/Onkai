#include "Gimmick.h"
#include <algorithm>
#include <cmath>
#undef min
#undef max

namespace
{
	constexpr float kStep = 1.0f / 240.0f;	//速さの表の細かさ

	std::vector<GimmickEvent> s_Events;

	struct Peak { float time; float scroll; };	//進んだ量が一番大きくなるところ。逆走が始まるところでも

	//表はレーンごと：s_Scroll[lane][i] = Scroll(lane, i*kStep)。そのレーンに速さの演出が無ければ空
	std::vector<float> s_Scroll[Gimmick::kLanes];
	std::vector<Peak> s_Peaks[Gimmick::kLanes];

	//レーンの番号を 0?5 におさめる（範囲の外の番号で配列の外を読まないように）
	int LaneIndex(int lane) { return std::clamp(lane, 0, Gimmick::kLanes - 1); }

	float Smooth(float x)
	{
		x = std::clamp(x, 0.0f, 1.0f);
		return x * x * (3.0f - 2.0f * x);
	}
}

float GimmickEvent::Weight(float t) const
{
	if (t <= start || t >= end) return 0.0f;
	float in = (easeIn > 0.0f) ? Smooth((t - start) / easeIn) : 1.0f;
	float out = (easeOut > 0.0f) ? Smooth((end - t) / easeOut) : 1.0f;
	return std::min(in, out);
}

namespace Gimmick
{
	float SpeedAt(int lane, float t)
	{
		float v = 1.0f;
		for (const auto& e : s_Events)
		{
			if (e.type != GimmickType::Speed) continue;
			if (!e.Affects(lane)) continue;	//このレーンにかからない演出は見ない
			v *= 1.0f + (e.speed - 1.0f) * e.Weight(t);	//1からe.speedへなめらか
		}
		return v;
	}

	void Load(const std::vector<GimmickEvent>& events, float songLength)
	{
		Clear();
		s_Events = events;

		if (songLength < 1.0f) songLength = 1.0f;
		const int n = (int)(songLength / kStep) + 2;

		for (int lane = 0; lane < kLanes; lane++)
		{
			bool any = false;
			for (const auto& e : s_Events)
				if (e.type == GimmickType::Speed && e.Affects(lane)) any = true;
			if (!any) continue;	//このレーンに速さの演出がなければ表はいらない(Scroll = t)

			std::vector<float>& table = s_Scroll[lane];
			table.assign(n, 0.0f);
			double s = 0.0;
			for (int i = 1; i < n; i++)
			{
				s += (double)SpeedAt(lane, (i - 0.5f) * kStep) * kStep;	//1マスの真ん中の速さ＊1マスの長さ
				table[i] = (float)s;
			}

			//逆走が始まるところ(進んだ量が増える->減るに変わるところ)を覚えておく
			for (int i = 1; i + 1 < n; i++)
			{
				if (table[i] > table[i - 1] && table[i] >= table[i + 1]
					&& table[i + 1] < table[i] - 0.00001f)
				{
					s_Peaks[lane].push_back({ i * kStep, table[i] });
				}
			}
		}
	}

	void Clear()
	{
		s_Events.clear();
		for (int lane = 0; lane < kLanes; lane++)
		{
			s_Scroll[lane].clear();
			s_Peaks[lane].clear();
		}
	}

	float Scroll(int lane, float t)
	{
		const std::vector<float>& table = s_Scroll[LaneIndex(lane)];
		if (table.empty() || t <= 0.0f) return t;	//演出なし
		float f = t / kStep;
		int i = (int)f;
		if (i + 1 >= (int)table.size())
		{
			//表の後ろは普通の速さで
			return table.back() + (t - (float)(table.size() - 1) * kStep);
		}
		return table[i] + (table[i + 1] - table[i]) * (f - (float)i);
	}

	float Progress(int lane, float spawnTime, float arriveTime, float now)
	{
		float duration = arriveTime - spawnTime;
		if (duration < 0.0001f) duration = 0.0001f;
		if (s_Scroll[LaneIndex(lane)].empty()) return (now - spawnTime) / duration;	//このレーンは速さの演出なし
		return 1.0f - (Scroll(lane, arriveTime) - Scroll(lane, now)) / duration;
	}

	//下から戻るの演出のうち、lane のレーンで noteTime に叩くノーツが入っているもの（無ければ nullptr）
	const GimmickEvent* FindRise(int lane, float noteTime)
	{
		for (const auto& e : s_Events)
		{
			if (e.type != GimmickType::Rise) continue;
			if (!e.Affects(lane)) continue;
			if (noteTime >= e.start - 0.001f && noteTime <= e.end + 0.001f) return &e;	//始まり?終わりの中（両端も入れる）
		}
		return nullptr;
	}

	float DisplayProgress(int lane, float spawnTime, float arriveTime, float now)
	{
		const GimmickEvent* e = FindRise(lane, arriveTime);
		if (!e) return Progress(lane, spawnTime, arriveTime, now);	//下から戻るの範囲の外：普通

		const float fallStart = arriveTime - e->height;		//普通に落ちる
		const float waitStart = fallStart - e->wait;		//待つ
		const float riseStart = waitStart - e->riseSec;		//下から上がる

		if (now >= fallStart) return Progress(lane, spawnTime, arriveTime, now);	//落ちている所：普通

		//待つ高さ：「あと height 秒」の時の進み具合（出てくる所より奥には行かない）
		const float top = std::max(0.0f, Progress(lane, spawnTime, arriveTime, fallStart));
		if (now >= waitStart) return top;	//待っている所：止まる

		//上がっている所：判定円の下（見える一番下）から top へ。最初が一番速く、だんだんゆっくり
		const float bottom = 1.0f + kBelowLimit;
		float u = (e->riseSec > 0.0001f) ? std::clamp((now - riseStart) / e->riseSec, 0.0f, 1.0f) : 1.0f;
		float k = 1.0f - (1.0f - u) * (1.0f - u) * (1.0f - u);
		return bottom + (top - bottom) * k;
	}

	bool RiseView(int lane, float noteTime, float now, bool& outVisible)
	{
		const GimmickEvent* e = FindRise(lane, noteTime);
		if (!e) return false;
		const float riseStart = noteTime - e->height - e->wait - e->riseSec;
		outVisible = (now >= riseStart && now <= noteTime);	//上がり始めてから、叩く時刻まで
		return true;
	}

	bool PointVisible(int lane, float tau, float now, float approach)
	{
		if (approach < 0.0001f) approach = 0.0001f;
		float sTau = Scroll(lane, tau);
		float frac = (sTau - Scroll(lane, now)) / approach;	//0=判定円 1=奥の端 マイナス=判定円より手前
		if (frac > 1.0f || frac < -kBelowLimit) return false;
		if (frac < 0.0f) return SpeedAt(lane, now) < 0.0f;	//手前は、逆走で上がってきている間だけ
		for (const auto& pk : s_Peaks[LaneIndex(lane)])	//この先の逆走で、一度判定円を通り過ぎてしまうなら隠す
			if (pk.time > now && pk.time < tau && pk.scroll > sTau) return false;
		return true;
	}

	bool InView(int lane, float spawnTime, float arriveTime, float now)
	{
		if (now > arriveTime) return false;	//判定の時刻を過ぎたら今まで通り描かない
		if (s_Scroll[LaneIndex(lane)].empty()) return now >= spawnTime;	//このレーンは速さの演出なし：今までと同じ
		return PointVisible(lane, arriveTime, now, arriveTime - spawnTime);
	}

	bool HasSpeed()
	{
		for (int lane = 0; lane < kLanes; lane++)
			if (!s_Scroll[lane].empty()) return true;
		return false;
	}

	const std::vector<GimmickEvent>& Events() { return s_Events; }
}
