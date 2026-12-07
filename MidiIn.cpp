#include "MidiIn.h"

#pragma comment(lib, "winmm.lib")

static std::string ToUtf8(const wchar_t* w)
{
	const int n = WideCharToMultiByte(CP_UTF8, 0, w, -1, nullptr, 0, nullptr, nullptr);
	std::string s(n > 0 ? n - 1 : 0, '\0');
	if (n > 1)WideCharToMultiByte(CP_UTF8, 0, w, -1, &s[0], n, nullptr, nullptr);
	return s;
}

std::vector<std::string> MidiIn::ListDevices()
{
	std::vector<std::string> out;
	const UINT n = midiInGetNumDevs();	//MIDIから入力が何個あるかを返す
	for (UINT i = 0; i < n; i++)
	{
		MIDIINCAPSW caps{};
		if (midiInGetDevCapsW(i, &caps, sizeof(caps)) == MMSYSERR_NOERROR) out.push_back(ToUtf8(caps.szPname));
		else out.push_back("");
	}
	return out;	//つながれてるmidiの名前
}

bool MidiIn::Open(const std::string& name)
{
	Close();
	const std::vector<std::string> list = ListDevices();
	int id = -1;
	for (int i = 0; i < (int)list.size(); i++) if (name.empty() || list[i] == name) { id = i; break; }
	if (id < 0) { m_Error = "鍵盤が見つかりませんでした"; return false; }

	m_Lost = false;
	m_Closing = false;
	//輪はここで空にはしない。音のスレッドが読んでいることがあるから
	LARGE_INTEGER f;
	QueryPerformanceFrequency(&f);	//パソコンの時計が1秒に何目盛り進むか。目盛りの差/1秒の目盛り数で秒に変換
	m_Freq = f.QuadPart;

	const MMRESULT r = midiInOpen(&m_H, (UINT)id, (DWORD_PTR)&MidiIn::Proc, (DWORD_PTR)this, CALLBACK_FUNCTION);
	if (r != MMSYSERR_NOERROR)
	{
		m_H = nullptr;
		m_Error = (r == MMSYSERR_ALLOCATED) ? "ほかのアプリがこの鍵盤を使っています" : "鍵盤を開けませんでした";
		return false;
	}
	midiInStart(m_H);	//ここから時刻0ms
	LARGE_INTEGER c;
	QueryPerformanceCounter(&c);	//パソコンの一番細かい時計の今の目盛り
	m_StartQpc = c.QuadPart;
	m_Name = list[id];
	m_Error.clear();
	return true;
}

void MidiIn::Close()
{
	if (!m_H) return;
	m_Closing = true;	//自分で閉じるときのMIDI_CLOSEは抜かれたにしない
	midiInStop(m_H);
	midiInReset(m_H);
	midiInClose(m_H);
	m_H = nullptr;
}

bool MidiIn::StillConnected() const
{
	if (!m_H || m_Lost) return false;
	for (const std::string& n : ListDevices()) if (n == m_Name) return true;
	return false;
}

double MidiIn::SecondsAgo(int64_t qpc)
{
	LARGE_INTEGER c, f;
	QueryPerformanceCounter(&c);
	QueryPerformanceFrequency(&f);
	return (double)(c.QuadPart - qpc) / (double)f.QuadPart;
}

//Windows の別のスレッドから呼ばれる。ここでは「ためる」だけ。midiIn○○ など MIDI の関数は呼ばない（止まることがある）
void CALLBACK MidiIn::Proc(HMIDIIN, UINT msg, DWORD_PTR instance, DWORD_PTR param1, DWORD_PTR param2)
{
	MidiIn* self = reinterpret_cast<MidiIn*>(instance);
	if (msg == MIM_DATA)
	{
		const uint8_t status = (uint8_t)(param1 & 0xFF);
		if (status >= 0xF8) return;	//時計（0xF8）・生きている合図（0xFE）などは使わない
		MidiEvent e;
		e.status = status;
		e.data1 = (uint8_t)((param1 >> 8) & 0x7F);
		e.data2 = (uint8_t)((param1 >> 16) & 0x7F);
		//param2 は midiInStart からのミリ秒（鍵盤から届いた時刻）。フレームを待たずに正確な時刻がわかる
		e.qpc = self->m_StartQpc + (int64_t)param2 * self->m_Freq / 1000;
		self->m_Sound.Push(e);
		self->m_Game.Push(e);
	}
	else if (msg == MIM_CLOSE)
	{
		if (!self->m_Closing) self->m_Lost = true;	//ケーブルが抜けた
	}
}
