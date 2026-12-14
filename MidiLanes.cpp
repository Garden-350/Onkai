#include "MidiLanes.h"
#include "PianoIO.h"
#include <algorithm>
#undef max
#undef min

namespace
{
	//調整用
	struct Range { int lo, hi; };
	//黒鍵のまとまりがそのままレーンの区切りになる
	const Range kLayout36[MidiLanes::kLanes] = { {48,52},{53,59},{60,64},{65,71},{72,76},{77,83} };
	//小さい鍵盤用(25鍵)
	const Range kLayout24[MidiLanes::kLanes] = { {48,51},{52,55},{56,59},{60,63},{64,67},{68,71} };
	constexpr bool kSmallKeyboard = false;	//trueで24鍵の並び
	constexpr int kOctaveShift = 0;	//鍵盤が足りないとき：-12で1オクターブ下、+12で上
	constexpr bool kPianoSoundInGame = false;	//ゲーム中に押した鍵盤のピアノの音を鳴らすか

	bool s_Active = false;

	int s_Held[MidiLanes::kLanes] = {};	//そのレーンで押している鍵盤の数
	bool s_Tap[MidiLanes::kLanes] = {};	//このフレームで新しく押された
	bool s_NoteDown[128] = {};

	//6本の時の範囲
	Range RangeOf(int lane)
	{
		Range r = (kSmallKeyboard ? kLayout24 : kLayout36)[lane];
		r.lo += kOctaveShift;
		r.hi += kOctaveShift;
		return r;
	}

	//白黒の形：使う鍵盤の範囲
	int s_Lo = 48, s_Hi = 83;
	bool IsBlackKey(int note) { const int pc = ((note % 12) + 12) % 12; return pc == 1 || pc == 3 || pc == 6 || pc == 8 || pc == 10; }
	//鍵盤->レーン白鍵は白の本数に均等に分ける。黒鍵は真ん中で左右に。ただ4と5になるから設定で変えれるようにしてもいいかも
	int NewLaneOf(int note)
	{
		if (note < s_Lo || note > s_Hi) return -1;
		int whiteTotal = 0, blackTotal = 0, whiteIndex = -1, blackIndex = -1;
		for (int n = s_Lo; n <= s_Hi; n++)
		{
			if (IsBlackKey(n)) { if (n == note)blackIndex = blackTotal;  blackTotal++; }
			else { if (n == note)whiteIndex = whiteTotal; whiteTotal++; }
		}
		if (whiteIndex >= 0)
		{
			const int w = Layout::White();
			return std::clamp(whiteIndex * w / std::max(1, whiteTotal), 0, w - 1);
		}
		if (blackIndex >= 0) return Layout::White() + ((blackIndex < blackTotal / 2) ? 0 : 1);
		return -1;
	}

	void ClearState()
	{
		for (int& h : s_Held) h = 0;
		for (bool& t : s_Tap) t = false;
		for (bool& d : s_NoteDown) d = false;
	}
	void DrainMidi()
	{
		MidiEvent e;
		while (PianoIO::Get().PopMidi(e)) {}	//前の場面で溜まった分を破棄
	}
}

void MidiLanes::SetActive(bool on)
{
	if (on) PianoIO::Get().Init("assets/sound/piano.sf2");	//始める時だけ（終わる時に準備し直さない）
	DrainMidi();
	ClearState();
	s_Active = on;
	PianoIO::Get().SetMidiThru(on ? kPianoSoundInGame : true);	//ステージの外（タイトル）では、鍵盤の音を鳴らす
	if (!on) PianoIO::Get().AllNotesOff();
}

bool MidiLanes::IsActive()
{
	return s_Active;
}

void MidiLanes::Apply(uint8_t* now, uint8_t* old)
{
	if (!s_Active) return;
	PianoIO& io = PianoIO::Get();
	io.Update();	//鍵盤の抜き差し

	for (bool& t : s_Tap) t = false;
	MidiEvent e;
	while (io.PopMidi(e))
	{
		const int note = e.data1 & 0x7F;
		if (e.IsNoteOn())
		{
			if (s_NoteDown[note]) continue;	//離さずにもう一度押したが来たら数えない
			s_NoteDown[note] = true;
			const int lane = LaneOf(note);
			if (lane >= 0) { s_Held[lane]++; s_Tap[lane] = true; }
		}
		else if (e.IsNoteOff())
		{
			if (!s_NoteDown[note]) continue;
			s_NoteDown[note] = false;
			const int lane = LaneOf(note);
			if (lane >= 0 && s_Held[lane] > 0) s_Held[lane]--;
		}
	}

	for (int l = 0; l < kLanes; l++)
	{
		const int vk = Layout::Key(l);
		if (s_Tap[l])
		{
			now[vk]  |= 0x80;	//押してる
			old[vk] &= 0x7F;	//前のフレームは押していないことにする
		}
		else if (s_Held[l] > 0)
		{
			now[vk] |= 0x80;	//押し続けている
		}
	}
}

int MidiLanes::LaneOf(int note)
{
	for (int l = 0; l < kLanes; l++)
	{
		const Range r = RangeOf(l);
		if (note >= r.lo && note <= r.hi) return l;
	}
	return -1;
}

void MidiLanes::LaneRange(int lane, int& lo, int& hi)
{
	if (!Layout::IsLegacy())
	{
		lo = 999; hi = -1;
		for (int n = s_Lo; n <= s_Hi; n++)
		{
			if (NewLaneOf(n) == lane)
			{
				lo = std::min(lo, n);
				hi = std::max(hi, n);
			}
		}
		if (hi < 0) { lo = hi = s_Lo; }
		return;
	}
	const Range r = RangeOf(lane);
	lo = r.lo;
	hi = r.hi;
}

int MidiLanes::LowestNote()
{
	if (!Layout::IsLegacy()) return s_Lo;
	return RangeOf(0).lo;
}

int MidiLanes::HighestNote()
{
	if (!Layout::IsLegacy()) return s_Hi;
	return RangeOf(5).hi;
}

bool MidiLanes::IsNoteDown(int note)
{
	return note >= 0 && note < 128 && s_NoteDown[note];
}

bool MidiLanes::IsLaneDown(int lane)
{
	return lane >= 0 && lane < Layout::Count() && s_Held[lane] > 0;
}
