#pragma once

//============================================================
// LicenseScene（12/7）：ライセンス・クレジットの画面
//   assets\license\licenses.txt を読んで、そのまま画面に出す（文を変える時はこのファイルだけ書きかえればいい）
//   ↑↓：スクロール　PageUp / PageDown：1 画面ぶん　Home / End：最初・最後
//   Enter（Esc・Backspace も）：タイトルに戻る
//============================================================

#include <chrono>
#include <vector>
#include "Scene.h"

class Object;
class ScreenFade;
class TextSprite;

class LicenseScene : public Scene
{
public:
	LicenseScene();
	~LicenseScene();
	void Update();

private:
	void Init();
	void Uninit();
	void Layout();	//画面の大きさに合わせて並べる

	std::vector<Object*> m_MySceneObjects;
	ScreenFade* m_Back = nullptr;		//背景（暗い色）
	TextSprite* m_Title = nullptr;		//「ライセンス・クレジット」
	TextSprite* m_Body = nullptr;		//本文（licenses.txt）
	TextSprite* m_Hint = nullptr;		//下の操作の説明
	TextSprite* m_BarBack = nullptr;	//スクロールバー（溝）
	TextSprite* m_Bar = nullptr;		//スクロールバー（つまみ）
	ScreenFade* m_Fade = nullptr;		//黒のフェード

	float m_Scroll = 0.0f;			//本文の何ピクセル目から見せているか
	float m_ScrollGoal = 0.0f;		//（目標。なめらかに追いつく）
	float m_ViewH = 400.0f;			//本文を見せる高さ（ピクセル、絵の大きさで）
	float m_BodyScale = 1.0f;
	float m_FadeAlpha = 1.0f;
	bool m_Leaving = false;
	std::chrono::steady_clock::time_point m_LastClock;
	bool m_ClockStarted = false;
};
