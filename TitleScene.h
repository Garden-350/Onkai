#pragma once
#include "Scene.h"
#include "Object.h"
#include "sound.h"
#include "TitleLake.h"
#include "GrandPiano.h"	//丘の上のピアノ
#include "PetalStorm.h"
#include "SunBeams.h"

class Texture2D;
class TitleLake;
class ScreenFade;
class Kosenjou;
class LightBars;
class Sound;
class TextSprite;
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
	float m_CamYaw = 0.0f, m_CamPitch = 0.0f;			//カメラを矢印キーでまわした角度（今）
	float m_CamYawGoal = 0.0f, m_CamPitchGoal = 0.0f;	//（目標。今の角度がなめらかに追いつく）
	std::vector<Texture2D*>m_Logo;	//タイトルのパーツ

	GrandPiano m_Piano;					//ピアノ（Kosenjou の中で描く）
	LightBars* m_Bars = nullptr;		//鍵盤から空へ伸びる光の柱
	DirectX::SimpleMath::Vector3 m_CamEye, m_CamTarget;	//カメラ（丘の高さから決める）
	bool m_PcKeyDown[256] = {};			//PC のキーで押している音（離した時に止めるため）
	void UpdatePiano();					//PC のキーと MIDI 鍵盤 → 音・鍵盤・光の柱
	void NoteOn(int note, float velocity01, bool playSound);
	void NoteOff(int note, bool playSound);
	//弾く人の目のカメラ
	float m_PlayBlend = 0.0f;				//0 = 遠くから見る、1 = 弾く人の目
	float m_LastPlayTime = -100.0f;			//最後に押した・離した時刻（m_Elapsed）
	float m_FocusNote = 60.0f, m_FocusGoal = 60.0f;	//見る先を寄せる鍵盤（今・目標）
	bool m_NoteDown[128] = {};				//今押している鍵盤
	void PlayPose(DirectX::SimpleMath::Vector3& eye, DirectX::SimpleMath::Vector3& target) const;	//弾く人の目の場所と見る先

	SunBeams* m_Beams = nullptr;			//朝日の光の筋
	PetalStorm* m_Petals = nullptr;		//Enter（スタート）の花吹雪
	TextSprite* m_MenuStart = nullptr;		//メニュー「スタート」
	TextSprite* m_MenuLicense = nullptr;	//メニュー「ライセンス」
	TextSprite* m_MenuCursor = nullptr;	//えらんでいる方の左の印
	TextSprite* m_KeyHint = nullptr;		//下の操作の説明
	int m_Menu = 0;						//0 = スタート、1 = ライセンス
	int m_NextScene = 0;				//Enter のあとに行くシーン（SceneName）
	float m_LeaveTime = 0.0f;			//Enter を押してからの秒
	void UpdateMenu(float alpha);		//メニューを並べる（alpha：全体の濃さ）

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
