#include "PianoIO.h"

#pragma comment(lib, "xaudio2.lib")

PianoIO& PianoIO::Get()
{
	static PianoIO s;
	return s;
}

bool PianoIO::Init(const char* sf2Path)
{
	if (m_Init) return m_SoundOk;
	m_Init = true;
	m_LastPoll = std::chrono::steady_clock::now() - std::chrono::seconds(2);	//最初のUpdateですぐ鍵盤探索開始

	//COM　初期化が済んでいれば何もしない
	HRESULT hr = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
	m_ComInit = SUCCEEDED(hr);

	m_Synth.Connect(&m_Midi);	//鍵盤の音は音のスレッドで直接鳴らす
	if (SUCCEEDED(XAudio2Create(&m_XAudio, 0, XAUDIO2_DEFAULT_PROCESSOR)) &&
		SUCCEEDED(m_XAudio->CreateMasteringVoice(&m_Master)))
	{
		//SF2は裏で読む
		const std::string path = sf2Path;
		m_Loader = std::thread([this, path]()
			{
				m_Midi.ForSound().Clear();	//読んでいる間に押された分は破棄
				const bool ok = m_Synth.Init(m_XAudio, m_Master, path.c_str());
				if (!ok) OutputDebugStringA("[PianoIO] ピアノの音のファイルが読めません（assets/sound/piano.sf2）\n");
				m_SoundOk = ok;
			});
	}
	return true;
}

void PianoIO::Uninit()
{
	if (!m_Init) return;
	if (m_Loader.joinable()) m_Loader.join();	//読んでいる途中なら読み終わるのを待つ
	m_Midi.Close();
	m_Synth.Connect(nullptr);
	m_Synth.Uninit();
	if (m_Master) { m_Master->DestroyVoice(); m_Master = nullptr; }
	if (m_XAudio) { m_XAudio->Release(); m_XAudio = nullptr; }
	if (m_ComInit) { CoUninitialize(); m_ComInit = false; }
	m_SoundOk = false;
	//m_Init = false;
}

void PianoIO::Update()
{
	if (!m_Init) return;
	auto now = std::chrono::steady_clock::now();
	if (now - m_LastPoll < std::chrono::seconds(1)) return;
	m_LastPoll = now;

	if (m_Midi.IsOpen())
	{
		if (!m_Midi.StillConnected())
		{
			m_Midi.Close();
			if (m_SoundOk) m_Synth.Post(0xB0, 123, 0);	//鳴りっぱなしにならないように全止め
			OutputDebugStringA("[PianoIO] MIDI 鍵盤が抜けました\n");
		}
	}
	else if (!MidiIn::ListDevices().empty())
	{
		if (m_Midi.Open("")) OutputDebugStringA(("[PianoIO] MIDI 鍵盤：" + m_Midi.Name() + "\n").c_str());
	}
}

void PianoIO::AllNotesOff()
{
	if (!m_SoundOk) return;
	m_Synth.Post(0xB0, 64, 0);		//ペダルを上げる
	m_Synth.Post(0xB0, 123, 0);	//全部の音を止める（All Notes Off）
}