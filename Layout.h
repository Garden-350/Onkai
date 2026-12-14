#pragma once

//レーンの形を一か所にまとめる
//AからLまでの上のキーを使うものを黒レーンと呼称。
//ZからMまでの下のキーは白レーン

#include <SimpleMath.h>
#include <string>
#include <cstdint>

namespace Layout
{
	constexpr int kMaxLanes = 9;	//白7 黒2

	enum class Kind
	{
		Legacy6,	//黒レーンなし
		W7B2,		//黒レーンありのキー多いやつ
		W4B2,		//黒レーンありのキー少ないやつ
	};
	inline Kind g_Kind = Kind::Legacy6;
	inline bool g_InputActive = false;	//ステージの間だけtrue(黒レーンのキーをまとめる)

	//調整用
	constexpr float kWhiteSpan7 = 918.0f;	//白7本の全幅
	constexpr float kWhiteSpan4 = 612.0f;	//白4の時の全幅
	constexpr float kBlackGap = 100.0f;		//白レーンのふちから黒レーンまでの距離
	constexpr float kBlackLift = 60.0f;		//黒レーンを白より少し上げる
	constexpr float kJudgeY = -480.0f;
	constexpr float kJudgeZ = -210.0f;	//今の譜面の判定円の高さ。奥行と同じにしてる

	inline void Set(Kind k) { g_Kind = k; }
	inline void SetFromName(const std::string& s)
	{
		if (s == "w7b2") g_Kind = Kind::W7B2;
		else if (s == "w4b2") g_Kind = Kind::W4B2;
		else g_Kind = Kind::Legacy6;
	}

	inline Kind Get() { return g_Kind; }
	inline bool IsLegacy() { return g_Kind == Kind::Legacy6; }
	inline int White() { return g_Kind == Kind::W7B2 ? 7 : g_Kind == Kind::W4B2 ? 4 : 6; }
	inline int Black() { return IsLegacy() ? 0 : 2; }
	inline int Count() { return White() + Black(); }
	inline bool IsBlack(int lane) { return lane >= White() && lane < Count(); }
	inline int BlackSide(int lane) { return lane - White(); }	//0=左、1=右

	//キー
	inline int Key(int lane)
	{
		static const int legacy[6] = { 'S','D','F','J','K','L' };
		static const int w7[9] = { 'Z','X','C','V','B','N','M','A','H' };
		static const int w4[6] = { 'D','F','J','K','C','M' };
		if (lane < 0 || lane >= Count()) return 0;
		if (g_Kind == Kind::W7B2) return w7[lane];
		if (g_Kind == Kind::W4B2) return w4[lane];
		return legacy[lane];
	}
	//黒レーンの区切り。先頭が代表
	inline const int* BlackGroup(int side)
	{
		static const int left[] = { 'A','S','D','F','G',0 };
		static const int right[] = { 'H','J','K','L',0 };
		return side == 0 ? left : right;
	}
	inline void SetInputActive(bool on) { g_InputActive = on; }

	//Input::UpdateでGetKeyboardStateのすぐあとで呼ぶ
	//区間のどれかを押していたら代表のキーを押したことにする。新しく別のキーを押したら更新
	inline void MergeKeyGroups(uint8_t* now, uint8_t* old)
	{
		if (!g_InputActive || g_Kind != Kind::W7B2) return;
		for (int side = 0; side < 2; side++)
		{
			const int* g = BlackGroup(side);
			const int rep = g[0];
			bool anyNow = false, anyOld = false, newTap = false;
			for (const int* k = g; *k; ++k)	//kが0になるまで
			{
				const bool n = (now[*k] & 0x80) != 0, o = (old[*k] & 0x80) != 0;
				anyNow = anyNow || n; anyOld = anyOld || o; newTap = newTap || (n && !o);
			}
			if (anyNow) now[rep] |= 0x80; else now[rep] &= 0x7F;
			if (newTap) old[rep] &= 0x7F; else if (anyOld) old[rep] |= 0x80; else old[rep] &= 0x7F;
		}
	}

	//判定円の場所
	inline DirectX::SimpleMath::Vector3 JudgePos(int lane)
	{
		using DirectX::SimpleMath::Vector3;
		if (IsLegacy()) return Vector3(-382.5f + 153.0f * (float)lane, kJudgeY, kJudgeZ);
		const int w = White();
		const float span = (w == 7) ? kWhiteSpan7 : kWhiteSpan4;
		const float step = span / (float)w;
		if (lane < w) return Vector3(-span * 0.5f + step * ((float)lane + 0.5f), kJudgeY, kJudgeZ);
		const float side = (BlackSide(lane) == 0 ? -1.0f : 1.0f);	//左＝白の0番と同じ側
		return Vector3(side * (span * 0.5f + kBlackGap), kJudgeY + kBlackLift, kJudgeZ);
	}

	//色
	inline DirectX::SimpleMath::Vector3 Color(int lane)
	{
		using DirectX::SimpleMath::Vector3;
		if (IsBlack(lane)) return Vector3(1.0f, 0.58f, 0.18f);	//黒レーン：オレンジ
		return (lane % 2 == 0) ? Vector3(0.95f, 0.96f, 1.0f) : Vector3(0.78f, 0.85f, 1.0f);	//白レーン：白と少し青い白を交互に
	}

	//キーが出てくるアニメーション。最初だけ
	inline const char* KeyImage(int lane)
	{
		static const char* legacy[6] = { "assets/texture/S.png","assets/texture/D.png","assets/texture/F.png","assets/texture/J.png","assets/texture/K.png","assets/texture/L.png" };
		static const char* w7[9] = { "assets/texture/keys/Z.png","assets/texture/keys/X.png","assets/texture/keys/C.png","assets/texture/keys/V.png",
			"assets/texture/keys/B.png","assets/texture/keys/N.png","assets/texture/keys/M.png","assets/texture/keys/AG.png","assets/texture/keys/HL.png" };
		static const char* w4[6] = { "assets/texture/keys/BTA.png","assets/texture/keys/BTB.png","assets/texture/keys/BTC.png","assets/texture/keys/BTD.png",
			"assets/texture/keys/FXL.png","assets/texture/keys/FXR.png" };
		if (lane < 0 || lane >= Count()) return legacy[0];
		if (g_Kind == Kind::W7B2) return w7[lane];
		if (g_Kind == Kind::W4B2) return w4[lane];
		return legacy[lane];
	}
	inline bool KeyImageWide(int lane) { return !IsLegacy() && IsBlack(lane); }	//黒レーンの絵は横長（2:1）
}
