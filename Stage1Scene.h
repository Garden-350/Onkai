#pragma once
#include "Scene.h"
#include "Object.h"
#include "sound.h"
#include <chrono>
#include "ChartObject.h"
#include "CameraTrack.h"

// Stage1Scenクラス
class Stage1Scene : public Scene
{
private:
	static constexpr float kAfterLastNote = 2.0f;	//最後のノーツが来てから何秒で待つか
	static constexpr float kResultDelaySeconds = 2.0f;	//kAfterLastNote秒が過ぎてから何秒経過で遷移するか
	static constexpr float kIntroShowTime = 1.8f;		//曲名を見せておく秒数
	static constexpr float kIntroGap = 0.15f;			//消え終わってからメトロノームの音までの間隔

	Sound sound;
	std::vector<Object*> m_MySceneObjects; // このシーンのオブジェクト
	std::chrono::steady_clock::time_point m_LastUpdateClock;
	bool m_ClockInitialized = false;

	void Init(); // 初期化
	void Uninit(); // 終了処理
	void SendResult();
	void ApplyCamera();

	ChartObject* m_Chart = nullptr;
	class SpotlightRow* m_Spotlights = nullptr;	//ランウェイ風なスポットライトを追加
	class OuterEdge* m_OuterEdge = nullptr;		//観客のペンライト
	class WireShapeSpawner* m_Spawner = nullptr;	//流れてくる四角

	bool m_AudioFinished = false;
	float m_FinishWaitTimer = 0.0f;

	//カメラの位置を直接決める
	static constexpr bool kUseFixedEye = true;
	DirectX::SimpleMath::Vector3 m_FixedEye = { 0.0,630.0f,-880.0f };

	//元のカメラの座標(0,-535,-210)これをそれぞれ計算する
	float m_CamHeight = 1165.0f;	//判定ラインからの高さ     (デバッグログの2つめの数値)-(-535)
	float m_CamBack = 1090.0f;	//判定ラインから手前への距離	-210-(でばっブログの3つめの数値)
	float m_CamLookAhead = 500.0f;	//判定ラインよりどれだけ奥を見るか

	//今のカメラ
	CameraPose DefaultCameraPose();

	bool m_OpenMenu;
	int nowNumber = 0;	//メニューを開いてるときの矢印かなにかの画像の位置
	int kCount = 3;
public:
	Stage1Scene(); // コンストラクタ
	~Stage1Scene(); // デストラクタ

	void Update(); // 更新
};