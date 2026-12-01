#pragma once
#include "Scene.h"
#include "Object.h"
#include "sound.h"
#include "TitleLake.h"

class Texture2D;
class TitleLake;
class ScreenFade;
class Kosenjou;
class Sound;
class TitleScene : public Scene
{
private:
	Sound sound;

	std::vector<Object*> m_MySceneObjects; // このシーンのオブジェクト
	std::chrono::steady_clock::time_point m_LastClock;
	bool  m_ClockStarted = false;
	float m_FadeAlpha = 1.0f;   // 1 = 真っ黒
	bool  m_Leaving = false;    // Enter を押して暗転中か

	TitleLake* m_Lake = nullptr;	//背景の湖
	ScreenFade* m_Fade = nullptr;	//画面全体へのフェード
	Kosenjou* m_Kosenjou = nullptr;	//古戦場のワンシーン（空・影・花）
	float m_Elapsed = 0.0f;	//タイトルが始まってからの秒数
	float m_SunYaw = 0.0f;		//太陽を手で動かした角度（A / D）
	float m_SunPitch = 0.0f;	//（W / S）
	float m_CamYaw = 0.0f, m_CamPitch = 0.0f;			//カメラを矢印キーでまわした角度（今）
	float m_CamYawGoal = 0.0f, m_CamPitchGoal = 0.0f;	//（目標。今の角度がなめらかに追いつく）
	std::vector<Texture2D*>m_Logo;	//タイトルのパーツ

	Texture2D* kai_in = nullptr;
	Texture2D* kai_out = nullptr;

	void Init(); // 初期化
	void Uninit(); // 終了処理

	float m_kai_in_z = 0.0f;
	float m_kai_out_z = 0.0f;
public:
	TitleScene(); // コンストラクタ
	~TitleScene(); // デストラクタ

	void Update(); // 更新
};

