#pragma once

//ピアノの音とMIDI鍵盤をゲームの中で1つだけ持つ係

#include <chrono>
#include <string>
#include <xaudio2.h>
#include <atomic>
#include <thread>
#include "MidiIn.h"
#include "PianoSynth.h"

class PianoIO
{
public:
	static PianoIO& Get();

	bool Init(const char* sf2Path);	//2 回目からは何もしない。音のファイルが無くても false を返すだけ（MIDI は使える）
	void Uninit();					//Game::Uninit で呼ぶ
	void Update();					//毎フレーム（鍵盤の抜き差しを見る）

	bool PopMidi(MidiEvent& e) { return m_Midi.ForGame().Pop(e); }	//鍵盤から届いた分（ゲーム用）
	void DrainMidi() { MidiEvent e; while (m_Midi.ForGame().Pop(e)) {} }	//ゲーム用の輪を空にする（場面が変わった時。12/8）
	void SetMidiThru(bool on) { m_Synth.SetThru(on); }	//MIDI 鍵盤の音を鳴らすか（12/8：タイトル true、MIDI のステージ false）

	void NoteOn(int note, float velocity01) { if (m_SoundOk) m_Synth.NoteOn(note, velocity01); }
	void NoteOff(int note) { if (m_SoundOk) m_Synth.NoteOff(note); }
	void Pedal(bool down) { if (m_SoundOk) m_Synth.Pedal(down); }
	void AllNotesOff();
	void SetVolume(float v) { if (m_SoundOk) m_Synth.SetVolume(v); }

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
	std::atomic<bool> m_SoundOk{ false };
	std::thread m_Loader;
	bool m_ComInit = false;
	std::chrono::steady_clock::time_point m_LastPoll;
};

