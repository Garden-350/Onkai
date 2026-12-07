#pragma once

//ピアノの音とMIDI鍵盤をゲームの中で1つだけ持つ係

#include <chrono>
#include <string>
#include <xaudio2.h>
#include "MidiIn.h"
#include "PianoSynth.h"

class PianoIO
{
public:
	static PianoIO& Get();

	bool Init(const char* sf2Path);	//2回目からは何もしない。音のファイルがなくてもfalse
	void Uninit();	//Game::Uninitで呼ぶ
	void Update();

	bool PopMidi(MidiEvent& e) { return m_Midi.ForGame().Pop(e); }	//鍵盤から届いた分

	void NoteOn(int note, float velocity01) { if (m_SoundOk) m_Synth.NoteOn(note, velocity01); }
	void NoteOff(int note) { if (m_SoundOk) m_Synth.NoteOff(note); }
	void Pedal(bool down) { if (m_SoundOk)m_Synth.Pedal(down); }
	void AllNotesOff();
	void SetVolume(float v) { if (m_SoundOk)m_Synth.SetVolume(v); }

	bool HasSound() const { return m_SoundOk; }
	bool MidiConnected() const { return m_Midi.IsOpen(); }
	const std::string& MidiName() const { return m_Midi.Name(); }
private:
	PianoIO() = default;
	IXAudio2* m_XAudio = nullptr;
	IXAudio2MasteringVoice* m_Master = nullptr;
	PianoSynth m_Synth;
	MidiIn m_Midi;
	bool m_Init = false;
	bool m_SoundOk = false;
	bool m_ComInit = false;
	std::chrono::steady_clock::time_point m_LastPoll;
};

