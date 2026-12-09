#define _CRT_SECURE_NO_WARNINGS	//tsf.hのfopenで止まらないように
#define TSF_IMPLEMENTATION
#include "tsf.h"
#include "PianoSynth.h"

bool PianoSynth::Init(IXAudio2* xaudio, IXAudio2Voice* sendTo, const char* sf2, int sampleRate, int block)
{
	m_Tsf = tsf_load_filename(sf2);
	if (!m_Tsf) return false;
	tsf_set_output(m_Tsf, TSF_STEREO_INTERLEAVED, sampleRate, 0.0f);
	tsf_set_max_voices(m_Tsf, 96);	//同時に鳴る数　ペダル踏むと増える
	tsf_channel_set_presetnumber(m_Tsf, 0, 0, 0);	//チャンネル0にピアノ
	m_Block = block;

	WAVEFORMATEX wf{};
	wf.wFormatTag = WAVE_FORMAT_IEEE_FLOAT;
	wf.nChannels = 2;
	wf.nSamplesPerSec = (DWORD)sampleRate;
	wf.wBitsPerSample = 32;
	wf.nBlockAlign = (WORD)(wf.nChannels * wf.wBitsPerSample / 8);
	wf.nAvgBytesPerSec = wf.nSamplesPerSec * wf.nBlockAlign;

	XAUDIO2_SEND_DESCRIPTOR sd{ 0,sendTo };
	XAUDIO2_VOICE_SENDS sends{ 1, &sd };
	if (FAILED(xaudio->CreateSourceVoice(&m_Voice, &wf, 0, 2.0f, this, sendTo ? &sends : nullptr))) { Uninit(); return false; }

	for (int i = 0; i < kBuffers; i++) { m_Buf[i].assign((size_t)m_Block * 2, 0.0f); RenderAndSubmit(i); }
	m_Voice->Start();
	return true;
}

void PianoSynth::Uninit()
{
	if (m_Voice) { m_Voice->Stop(); m_Voice->FlushSourceBuffers(); m_Voice->DestroyVoice(); m_Voice = nullptr; }
	if (m_Tsf) { tsf_close(m_Tsf); m_Tsf = nullptr; }
}

void PianoSynth::Post(uint8_t status, uint8_t key, uint8_t value)
{
	MidiEvent e;
	e.status = status;
	e.data1 = key;
	e.data2 = value;
	m_Posted.Push(e);
}

void PianoSynth::Apply(const MidiEvent& e)
{
	const float vel = e.data2 / 127.0f;
	if (e.IsNoteOn()) tsf_channel_note_on(m_Tsf, 0, e.data1, vel);
	else if (e.IsNoteOff()) tsf_channel_note_off(m_Tsf, 0, e.data1);
	else if ((e.status & 0xF0) == 0xB0) tsf_channel_midi_control(m_Tsf, 0, e.data1, e.data2);
}

//音のスレッド：1 つ鳴り終わったら、次の分を作って渡す
void STDMETHODCALLTYPE PianoSynth::OnBufferEnd(void* context)
{
	RenderAndSubmit((int)(intptr_t)context);
}

void PianoSynth::RenderAndSubmit(int index)
{
	MidiEvent e;
	if (m_In) while (m_In->ForSound().Pop(e)) { if (m_Thru.load() || !e.IsNoteOn()) Apply(e); }	//鍵盤から届いた分（ブロックの頭でまとめて。ずれは最大 1 ブロック）
	while (m_Posted.Pop(e)) Apply(e);

	std::vector<float>& buf = m_Buf[index];
	tsf_render_float(m_Tsf, buf.data(), m_Block, 0);

	XAUDIO2_BUFFER xb{};
	xb.AudioBytes = (UINT32)(buf.size() * sizeof(float));
	xb.pAudioData = reinterpret_cast<const BYTE*>(buf.data());
	xb.pContext = (void*)(intptr_t)index;
	m_Voice->SubmitSourceBuffer(&xb);
}