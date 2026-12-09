#pragma once

//MIDI鍵盤でゲームのレーンを叩けるようにするためのコード
//使うのはStage1Scene
#include <cstdint>

namespace MidiLanes
{
	constexpr int kLanes = 6;

	void SetActive(bool on);	//ステージの始まりでtrue。終わりでfalse
	bool IsActive();

	//Inputの更新でGetKeyboardStateのすぐ後に呼ぶ
	void Apply(uint8_t* now, uint8_t* old);

	int LaneOf(int note);	//その鍵盤のレーン
	void LaneRange(int lane, int& lo, int& hi);	//レーンの鍵盤の範囲(lo ~ hi)
	int LowestNote();	//レーンに使う一番低い鍵盤
	int HighestNote();	//一番高い鍵盤
	bool IsNoteDown(int note);	//その鍵盤を今押しているか
	bool IsLaneDown(int lane);	//そのレーンのどれを押しているか
}

