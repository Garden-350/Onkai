#include "MidiLanes.h"
#include "PianoIO.h"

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
	const int kLaneKeys[MidiLanes::kLanes] = { 'S','D','F','J','K','L' };	//レーンのキー

	bool s_Active = false;

	int s_Held[MidiLanes::kLanes] = {};	//そのレーンで押している鍵盤の数
	bool s_Tap[MidiLanes::kLanes] = {};	//このフレームで新しく押された
	bool s_NoteDown[128] = {};

	Range RangeOf(int lane)
	{
		Range r = (kSmallKeyboard ? kLayout24 : kLayout36)[lane];
		r.lo += kOctaveShift;
		r.hi += kOctaveShift;
		return r;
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
		const int vk = kLaneKeys[l];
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
	const Range r = RangeOf(lane);
	lo = r.lo;
	hi = r.hi;
}

int MidiLanes::LowestNote()
{
	return RangeOf(0).lo;
}

int MidiLanes::HighestNote()
{
	return RangeOf(kLanes - 1).hi;
}

bool MidiLanes::IsNoteDown(int note)
{
	return note >= 0 && note < 128 && s_NoteDown[note];
}

bool MidiLanes::IsLaneDown(int lane)
{
	return lane >= 0 && lane < kLanes && s_Held[lane] > 0;
}
