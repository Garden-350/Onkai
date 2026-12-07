#pragma once

//MIDI鍵盤の入力
//Windowsのwinmm(midiInopen)を使用。
//必要ライブラリ：winmm.lib cppで設定はしてるので変更はなくてもいい

#include <windows.h>
#include <mmsystem.h>
#include <cstdint>
#include <string>
#include <vector>
#include <atomic>

struct MidiEvent
{
	uint8_t status = 0;	//0x90 押した /0x80 離した /0x60 つまみ・ペダル
	uint8_t data1 = 0;	//鍵盤の番号(60=真ん中ド)ペダルの時は64=右ペダル
	uint8_t data2 = 0;	//強さ
	uint8_t qpc = 0;	//鍵盤から届いた時刻

	bool IsNoteOn() const { return (status & 0xF0) == 0x90 && data2 > 0; }
	//強さ0の「押した」は「離した」と同じ意味
	bool IsNoteOff() const { return (status & 0xF0) == 0x80 || ((status & 0xF0) == 0x90 && data2 == 0); }
	bool IsControl(uint8_t number) const { return (status & 0xF0) == 0xB0 && data1 == number; }
};

//書く人・読む人の鍵なしの輪。Nは二のべき乗
template <size_t N>
class SpscRing
{
public:
	bool Push(const MidiEvent& e)
	{
		const size_t w = m_W.load(std::memory_order_relaxed);
		const size_t next = (w + 1) & (N - 1);
		if (next == m_R.load(std::memory_order_acquire)) return false;	//いっぱい（読む人が止まっている）-> 捨てる
		m_Buf[w] = e;
		m_W.store(next, std::memory_order_release);
		return true;
	}
	bool Pop(MidiEvent& e)
	{
		const size_t r = m_R.load(std::memory_order_relaxed);
		if (r == m_W.load(std::memory_order_acquire)) return false;
		e = m_Buf[r];
		m_R.store((r + 1) & (N - 1), std::memory_order_release);
		return true;
	}
	void Clear() { m_R.store(m_W.load(std::memory_order_acquire), std::memory_order_release); }

private:
	static_assert((N& (N - 1)) == 0, "N は 2 のべき");
	MidiEvent m_Buf[N];
	std::atomic<size_t> m_W{ 0 }, m_R{ 0 };
};

class MidiIn
{
public:
	~MidiIn() { Close(); }

	//つながっている鍵盤の名前（番号は抜き差しで変わるので、覚えるのは名前）
	static std::vector<std::string> ListDevices();

	bool Open(const std::string& name);	//名前で開く。空なら 1 つ目
	void Close();
	bool IsOpen() const { return m_H != nullptr; }
	bool Lost() const { return m_Lost.load(); }	//抜かれた（開き直しが要る）
	//抜かれても知らせが来ない鍵盤があるので、1 秒に 1 回くらい名前がまだあるか見る
	bool StillConnected() const;
	const std::string& Name() const { return m_Name; }
	const std::string& LastError() const { return m_Error; }

	SpscRing<1024>& ForSound() { return m_Sound; }	//PianoSynth が音のスレッドで読む
	SpscRing<1024>& ForGame() { return m_Game; }	//ゲームが毎フレーム読む

	//届いた時刻を「今から何秒前か」に直す（判定で使う）
	static double SecondsAgo(int64_t qpc);

private:
	static void CALLBACK Proc(HMIDIIN h, UINT msg, DWORD_PTR instance, DWORD_PTR param1, DWORD_PTR param2);

	HMIDIIN m_H = nullptr;
	std::string m_Name, m_Error;
	int64_t m_StartQpc = 0, m_Freq = 1;
	std::atomic<bool> m_Lost{ false }, m_Closing{ false };
	SpscRing<1024> m_Sound, m_Game;
};


