#pragma once

//ピアノの音
//TinySoundFont（tsf.h、MIT ライセンス、1 ファイル）で SF2 のピアノの音を作り、XAudio2 で鳴らす
//tsfはスレッドをまたいで触らないこと！触るのは音のスレッドだけ

#include <xaudio2.h>
#include <vector>
#include <atomic>
#include "MidiIn.h"

struct tsf;

class PianoSynth : public IXAudio2VoiceCallback
{
public:
	//sf2:ピアノのSF2ファイル。
	//block:1回に作るサンプル数(256で約5ms)
	bool Init(IXAudio2* xaudio, IXAudio2Voice* sendTo, const char* sf2, int sampleRate = 48000, int block = 256);
	void Uninit();

	void Connect(MidiIn* in) { m_In = in; }	//MIDI鍵盤の音を直接鳴らす
	void Post(uint8_t status, uint8_t key, uint8_t value);	//PC のキー・花吹雪のグリッサンドなど（ゲームのスレッドから）
	void NoteOn(int key, float velocity01) { Post(0x90, (uint8_t)key, (uint8_t)(velocity01 * 127.0f)); }
	void NoteOff(int key) { Post(0x80, (uint8_t)key, 0); }
	void Pedal(bool down) { Post(0x80, 64, down ? 127 : 0); }
	void SetVolume(float v) { if (m_Voice) m_Voice->SetVolume(v); }
	void SetThru(bool on) { m_Thru.store(on); }	//MIDIの音を鳴らすか

	//IXAudio2VoiceCallBack
	void STDMETHODCALLTYPE OnBufferEnd(void* context) override;
	void STDMETHODCALLTYPE OnVoiceProcessingPassStart(UINT32) override {}
	void STDMETHODCALLTYPE OnVoiceProcessingPassEnd() override {}
	void STDMETHODCALLTYPE OnStreamEnd() override {}
	void STDMETHODCALLTYPE OnBufferStart(void*) override {}
	void STDMETHODCALLTYPE OnLoopEnd(void*) override {}
	void STDMETHODCALLTYPE OnVoiceError(void*, HRESULT) override {}
private:
	void Apply(const MidiEvent& e);
	void RenderAndSubmit(int index);

	tsf* m_Tsf = nullptr;
	IXAudio2SourceVoice* m_Voice = nullptr;
	static const int kBuffers = 3;	//3つを順番に使う　1つ鳴らしてる間に次を作成
	std::vector<float> m_Buf[kBuffers];
	int m_Block = 256;
	MidiIn* m_In = nullptr;
	std::atomic<bool> m_Thru{ true };
	SpscRing<256> m_Posted;	//ゲームのスレッド->音のスレッド
};

