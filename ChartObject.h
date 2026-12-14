#pragma once
#include "Object.h"
#include "StaticMesh.h"
#include "MeshRenderer.h"
#include "Material.h"
#include "Texture.h"
#include "RingQuad.h"
#include "Texture2D.h"
#include "ParticleQuad.h"
#include "sound.h"
#include <string>
#include <vector>
#include <memory>
#include <chrono>
#include <cmath>
#include "Particle.h"
#include "MagicCircleQuad.h"
#include "BarrierQuad.h"
#include "ChartHomingBeam.h"
#include "ScreenEffects.h"
#include "HomingBeamSystem.h"
#include "JudgeSystem.h"
#include "ComboHud.h"
#include "ClosingRingGuide.h"
#include "HitPillarEffect.h"
#include "BarrierPlate.h"
#include "JudgeLineGuide.h"
#include "LongBeamRibbon.h"
#include "HexHpGauge.h"
#include "SpecialMove.h"
#include "SpecialGaugeHud.h"
#include "NumberDisplay.h"
#include "SpecialBeam.h"
#include "WeakPoint.h"
#include "AttackOrbs.h"
#include "ImpactFx.h"
#include "LongShield.h"
#include "HypeMeter.h"
#include "KeyTexture.h"
#include "Layout.h"	//レーンの形（白・黒の本数・キー・場所）（12/14 白黒レーン）
#include "LaneTrack.h"
#include "CameraTrack.h"
#include "LaneStrips.h"
#include "KeySound.h"

class Player;
class Enemy;

// ============================================================
// ノーツ種別
// ※ エディター(Game.cpp)側の NoteType enum と数値を必ず一致させること！
//    TAP=0, LONGNOTE=1, FLICK_RIGHT=2, FLICK_LEFT=3
// ============================================================
enum class ChartNoteType
{
	TAP = 0,
	LONGNOTE = 1,
	FLICK_RIGHT = 2,
	FLICK_LEFT = 3,
	TRACE = 4,
};

struct LaneTurn
{
	float time = 0.0f;
	int lane = 0;
};

// ============================================================
// 1つのノーツが持つデータ
// エディターが吐き出す JSON の1要素をそのまま格納する入れ物
// ============================================================
struct ChartNote
{
	int lane = 0;			// レーン番号(0〜5 = S,D,F,J,K,L)。白黒の形では 白 0〜、そのあと黒の左・右（12/14 白黒レーン）
	int width = 1;			// 幅：白レーン何本分か（1〜）。黒レーンは 1（12/14 白黒レーン）
	int type = 0;			// ノーツ種別。ChartNoteType のint値を入れる
	float time = 0.0f;		// 終了/判定時刻（TAPなら判定時刻、LONGなら終端が判定ラインに着く時刻）
	float spawnTime = -1.0f;	// 出現時刻。-1なら GetSpawnTime() が自動計算する
	float arrivalTime = 0.0f;	// LONGNOTE専用：先端が判定ラインに到達する時刻
	float holdDuration = 0.0f;	// LONGNOTE専用：保持時間（エディタUI入力補助用。実描画では time-arrivalTime を都度計算するので必須ではない）
	float nextHoldSeTime = -1.0f;	// LONG専用：次に押している間の音を鳴らす時刻（-1なら未設定）
	int flickLaneTo = -1;		// FLICK専用：フリックの着地先レーン。-1なら「lane と同じ」扱い

	DirectX::SimpleMath::Vector3 spawnPos{};	// 出現位置（ワールド座標）
	DirectX::SimpleMath::Vector3 judgePos{};	// 判定位置（ワールド座標）
	std::vector<DirectX::SimpleMath::Vector3> controlPoints;	// ベジェ曲線の制御点。0個=直線 1個=2次ベジェ 2個=3次ベジェ
	std::vector<LaneTurn> turns;	//LONG専用の曲がる点

	//フィナーレ演出用：ロングノーツを螺旋状に描画するオプション（無指定なら従来通り直線）──
	float spiralTurns = 0.0f;		// 螺旋の回転数（例:2.0で2回転）。0なら螺旋なし
	float spiralRadius = 0.0f;		// 螺旋の半径(spawn時が最大、判定時刻に向けて0へ収束)
	LaneDir flowDir = LaneDir::Back;	//どっちから流れてくるか　ApplyLaneDurationsで決定

	//判定の進行状態
	bool judged = false;			// true になったら以後描画・判定の対象から外す（Update末尾で一括削除される）
	bool approcachPlayed = false;	// 接近時の効果音を一度だけ鳴らすためのフラグ
	bool chargeShot = false;		//必殺技のチャージノーツ？　発動した瞬間にオン

	//LONGNOTE専用の状態 
	float nextTickTime = 0.0f;	// 次に「継続判定(tick)」を加算すべき時刻

	int nextTurnIndex = 0;		//次に音を鳴らす曲がり点

	//盾用
	bool shieldStarted = false;	//始まった
	bool shieldDone = false;	//終わった
	bool shieldLastHeld = false;	//前のフレームで押せてたか
	int shieldTurnIndex = 0;	//次に成否を調べる曲がり角


	//t秒の時点で線があるレーン
	int LaneAt(float t) const
	{
		int ln = lane;
		for (const auto& tr : turns) { if (t >= tr.time) ln = tr.lane; else break; }
		return ln;
	}
	//t秒にそのレーンのキーで受けてよいか
	bool AcceptsLane(int keyLane, float t, float grace) const
	{
		if (LaneAt(t) == keyLane) return true;
		int prev = lane;
		for (const auto& tr : turns)
		{
			if (std::fabs(t - tr.time) <= grace && (keyLane == prev || keyLane == tr.lane)) return true;
			prev = tr.lane;
		}
		return false;
	}

	// 出現時刻を取得。未設定なら「判定時刻の1秒前」をデフォルトとする
	float GetSpawnTime() const
	{
		if (spawnTime >= 0.0f) return spawnTime;
		return time - 1.0f;
	}

	// ── 種別判定ヘルパー（type番号を直接比較しないためのラッパー）──
	bool IsTap()    const { return type == (int)ChartNoteType::TAP; }
	bool IsLong()   const { return type == (int)ChartNoteType::LONGNOTE; }
	bool IsFlick()  const { return type == (int)ChartNoteType::FLICK_RIGHT || type == (int)ChartNoteType::FLICK_LEFT; }
	bool IsFlickRight() const { return type == (int)ChartNoteType::FLICK_RIGHT; }
};


// ============================================================
// 判定円の1キーフレーム（time秒時点でのxyz座標）
// ============================================================
struct ChartCircleKeyframe
{
	float time = 0.0f;
	float x = 0.0f, y = 0.0f, z = 0.0f;
};

// ============================================================
// 判定円1個分のアニメーションデータ（レーン0〜5、各1個）
// ============================================================
struct ChartJudgeCircle
{
	int lane = 0;
	std::vector<ChartCircleKeyframe> keyframe;

	// now(秒)時点の位置を、前後のキーフレーム間で線形補間して返す
	DirectX::SimpleMath::Vector3 GetPosition(float now) const;
};

// ChartHomingBeam / BeamShaderParms は ChartHomingBeam.h に切り出し済み

struct ChartKeyLightEffect
{
	int lane = 0;
	float startTime = 0.0f;
	float duration = 0.0f;
	float intensity = 1.2f;	// 1.0f=通常 2.0f=2倍明るい 3.0f=3倍明るい
	DirectX::SimpleMath::Vector3 origin;
};

// ============================================================
// ChartObject : エディターが吐き出した .json 譜面を読み込んで
//               実際にノーツ/ビームを流し、判定するプレイ専用オブジェクト。
//
// 対応ノーツ：TAP / LONGNOTE(sentan・dou・oの3パーツ) / FLICK(左右) / ホーミングビーム
// ============================================================
class ChartObject : public Object
{
public:
	//判定円6個の中心位置にカメラ
	DirectX::SimpleMath::Vector3 GetJudgeLineCenter() const;

	void Init() override;
	void Update() override;
	void Draw(Camera* cam) override;
	void Uninit() override;

	// Stage1Scene::Init() から呼ぶ：charts/<name>.json を読み込んで再生準備する
	bool LoadChart(const std::string& name);

	// ビームの発射元座標として Enemy を紐付ける（Stage1Sceneから呼ぶ）
	void SetEnemyRef(Enemy* enemy) { m_EnemyRef = enemy; SetupEnemyEvents(); }
	bool IsEnemyDefeated() const;	//結果画面に渡す用

	void SetPlayerRef(Player* player) { m_PlayerRef = player; }

	// 判定結果の参照用
	int GetPerfectCount() const { return m_JudgeSystem.GetPerfectCount(); }
	int GetGreatCount()   const { return m_JudgeSystem.GetGreatCount(); }
	int GetGoodCount()    const { return m_JudgeSystem.GetGoodCount(); }
	int GetMissCount()    const { return m_JudgeSystem.GetMissCount(); }
	int GetMaxComboCount() const { return m_JudgeSystem.GetMaxComboCount(); }
	int GetTotalNoteCount() const { return m_TotalNote; }
	// フルコンボ判定：ミスなく最後まで叩けていれば MaxCombo == 総ノーツ数 になる
	bool IsFullCombo() const { return m_TotalNote > 0 && m_JudgeSystem.GetMissCount() == 0; }
	float GetFlashAlpha()
	{
		return m_ScreenEffects.GetFlashAlpha();
	}
	float GetMusicTime() const { return m_MusicTime; }	// 曲の再生時刻(秒)
	const std::vector<DirectX::SimpleMath::Vector4>& GetHeatSpots() const { return m_HeatSpots; }
	float GetBpm() const { return m_Bpm; }
	float GetCountInTime() const { return m_CountInTime; }	//カウントイン一小節の秒数
	float GetHype01() const { return m_Hype.Get01(); }
	//曲が最後まで再生したか
	bool IsAudioFinish() const
	{
		if (m_AudioFile.empty()) return false;
		float duration = sound.GetDynamicDurationSeconds();
		if (duration <= 0.0f) return false;
		return m_MusicTime >= duration;
	}
	//全部のノーツを判定し終わってから、after秒たったか
	bool IsChartDone(float after) const { return m_FinishChecked && m_MusicTime >= m_FinishTime + after; }

	void DrawLaneGuideLines(Camera* cam);
	void AddPauseOffset(std::chrono::steady_clock::duration offset);
	void PauseMusic();	//ポーズ
	void ResumeMusic(std::chrono::steady_clock::duration paused);
	void StopLongSounds();					// ポーズ時に Game から呼ぶ
	void SetStartDelay(float seconds) { m_StartDelay = seconds; }	//曲名の表示が終わるまで譜面の時計を止めておく秒数
	void SetPlayFrom(float sec);	//テストプレイ時に何秒から始めるか

	Camera::Layer GetLayer() const override { return Camera::Layer::Playfield; }
	//今の曲の時刻のカメラ
	CameraPose GetCameraPose(const CameraPose& defaultPose) const;

private:
	// ===================
	// TAPノーツ本体の3Dモデル・エフェクト一式
	// ===================
	ClosingRingGuide m_ClosingRingGuide;	// 判定円の外枠が閉じるやつ
	HitPillarEffect m_HitPillar;			//判定時に判定円から伸びる光の柱
	JudgeLineGuide m_JudgeGuide;			//ストライクライン・判定パッド・レーンのトラック・拍の線
	float m_LaneGlow[Layout::kMaxLanes] = { 0,0,0,0,0,0 };	//レーンバッドの光具合。押している間、判定した直後に上がる
	DirectX::SimpleMath::Vector3 m_LaneTrackOffset[Layout::kMaxLanes];	// 判定円→ノーツが飛んでくる奥の端 までの平均ベクトル（LoadChartで計算）
	DirectX::SimpleMath::Vector3 LongPointAt(const ChartNote& n, float tau) const;
	float m_TrackApproachSeconds = 1.0f;	// ノーツが出現してから判定までの平均秒数（拍の線の流れる速さに使う）
	BarrierPlate m_BarrierPlate;
	JudgeSystem m_JudgeSystem;	// 判定結果の集計・参照用
	Sound sound;
	Shader m_Shader;
	MeshRenderer m_MeshRenderer;
	MagicCircleQuad m_MagicCircleQuad;
	RingQuad m_ApproachRing;		// 接近リング（判定ラインに近づくほど大きく濃くなる）
	ParticleQuad m_ParticleQuad;	// 判定ヒット時の花びらパーティクル
	Texture2D m_LaneIcons[Layout::kMaxLanes];		// S/D/F/J/K/Lアイコン（画面固定2D）
	bool m_ShowLaneKeyIcons = false;	// レーンキーアイコン(S/D/F/J/K/L)を表示するか。視認性改善のためデフォルトOFF
	Texture2D m_LaneFrame[Layout::kMaxLanes];		// 判定円の外枠
	bool m_ShowLaneFrame = false;		// 判定円の外枠(sotohako)を表示するか。デフォルトOFF
	Texture2D m_LaneFill[Layout::kMaxLanes];		//判定円の内側（接近度に応じて育つ・フェードイン）
	std::vector<SUBSET> m_Subsets;
	std::vector<Particle> m_Particle;
	std::vector<Particle> m_LongAmbientParticles;
	std::vector<Particle> m_TapAuraParticles;
	ParticleQuad m_TapAuraParticleQuad;
	float m_TapAuraTimer[Layout::kMaxLanes] = { 0,0,0,0,0,0 };
	ParticleQuad m_LongParticleQuad;
	ParticleQuad m_TapOrbAuraQuad;
	LongBeamRibbon m_LongBeam;	//ロングの光の帯
	SpecialMove m_Special;
	SpecialGaugeHud m_SpGauge;
	std::vector<std::unique_ptr<Material>> m_Materials;
	std::vector<std::unique_ptr<Texture>> m_Textures;
	std::vector<ChartKeyLightEffect> m_LightEffects;	//判定時のキーライト点滅エフェクト
	std::chrono::steady_clock::time_point m_LastUpdateClock;
	std::vector<LongBeamRibbon::Point> m_LongPoints; //帯の点（毎フレーム作り直す）
	std::vector<LaneShow::Lane> m_Lanes;	//譜面の"lanes"
	std::vector<KeyEvent> keys;	//キー音。いつから何調か。なければ何も鳴らさない
	std::vector<ChartJudgeCircle> m_BaseCircles;	//ずらす前の判定円（増やしたレーンの場所に使う）
	std::string m_AudioFile;

	LaneStrips m_LaneStrips;	//増やしたレーン・切る演出を描画
	const LaneMirror* m_DrawMirror = nullptr;	//増やしたレーンにノーツを描いている間だけ
	LaneShow::State MainLaneState(int key, float t) const;
	void ApplyLaneShow(float bpm, int beatsPerBar);
	LaneShowFrame MakeLaneShowFrame(Camera* cam) const;

	void ApplyLaneRestores(float bpm, int beatsPerBar);	//レーザー
	std::vector<DirectX::SimpleMath::Vector4> m_HeatSpots;	//陽炎：xy = 画面の場所、z = 大きさ　w = 強さ

	float m_NoteScale = 40.0f;	// TAPモデルの表示スケール
	float m_BarrierSparkleTimer[Layout::kMaxLanes] = { 0,0,0,0,0,0 };	//レーンごとのキラキラパーティクル生成タイマー
	float m_LongAmbientParticleTimer[Layout::kMaxLanes] = { 0,0,0,0,0,0 };

	static constexpr float kSpecialBaseDamage = 15.0f;	//必殺技の基礎ダメージ
	static constexpr float kSpecialCritMul = 2.0f;		//必殺技が弱点に当たった時のダメージ倍率
	static constexpr float kSpecialBlockedMul = 0.3f;	//必殺技が防がれた時のダメージ倍率

	void DrawHighwayLongNotes(Camera* cam);
	void DrawSpawnMagicCircle(Camera* cam, const ChartNote& note);
	bool IsNoteVisible(const ChartNote& note)const;

	bool m_HoldSePlaying = false;			// 押している間のループ音が鳴っているか
	bool IsHoldingLong(const ChartNote& n) const;
	void UpdateLongSounds();

	// ===================
	// ロングノーツ用モデル（sentan=先端／dou=本体(鎖)／o=終端の輪）
	// エディター(Game.cpp)の m_Long_Sentan_Model 等に対応する3パーツ構成。
	// ロード失敗時は個別に「TAPモデルで代用」にフォールバックする。
	// ===================
	bool m_LongSentanLoaded = false;
	MeshRenderer m_LongSentanRenderer;
	Shader m_LongSentanShader;
	std::vector<SUBSET> m_LongSentanSubsets;
	std::vector<std::unique_ptr<Material>> m_LongSentanMaterials;
	std::vector<std::unique_ptr<Texture>> m_LongSentanTextures;

	bool m_LongDouLoaded = false;
	MeshRenderer m_LongDouRenderer;
	Shader m_LongDouShader;
	std::vector<SUBSET> m_LongDouSubsets;
	std::vector<std::unique_ptr<Material>> m_LongDouMaterials;
	std::vector<std::unique_ptr<Texture>> m_LongDouTextures;
	Texture m_LongDouGlowTexture;	//Douの発光テクスチャ
	Shader m_LongDouGlowShader;

	bool m_LongOLoaded = false;
	MeshRenderer m_LongORenderer;
	Shader m_LongOShader;
	std::vector<SUBSET> m_LongOSubsets;
	std::vector<std::unique_ptr<Material>> m_LongOMaterials;
	std::vector<std::unique_ptr<Texture>> m_LongOTextures;

	// ===================
	// フリック用モデル（無ければTAPモデルで代用）
	// ===================
	bool m_FlickModelLoaded = false;
	MeshRenderer m_FlickMeshRenderer;
	Shader m_FlickShader;
	std::vector<SUBSET> m_FlickSubsets;
	std::vector<std::unique_ptr<Material>> m_FlickMaterials;
	std::vector<std::unique_ptr<Texture>> m_FlickTextures;

	DirectX::SimpleMath::Vector3 GetPlayerSideAnchor(int side)const;
	ScreenEffects m_ScreenEffects;
	HomingBeamSystem m_BeamSystem;

	bool m_AutoMode = false;
	bool m_NoiseMode = false;


	// ===================
	// 譜面データ本体
	// ===================
	std::vector<ChartNote> m_Notes;
	std::vector<ChartJudgeCircle> m_JudgeCircles;	// レーン0〜5に対応

	Enemy* m_EnemyRef = nullptr;	// ビームの発射元座標を取得するための参照

	// ── プレイヤーの左右移動（S/D/F=右, J/K/L=左）──
	Player* m_PlayerRef = nullptr;
	//int   m_PlayerSide = 0;			// 現在の入力サイド(-1/0/1)
	//float m_PlayerVisualX = 0.0f;		// 見た目上のX座標（補間で追従させる）
	//DirectX::SimpleMath::Vector3 m_PlayerBasePos{ 0.0f, -55.0f, -260.0f }; // プレイヤーの基準座標。実際の見た目に合わせて要調整
	//float m_PlayerMoveRange = 100.0f;	// 左右移動時のX方向の振れ幅。要調整
	//float m_PlayerMoveSpeed = 800.0f;	// 移動の補間速度。要調整

	// ── 再生時間管理（BGM同期はスコープ外。経過時間ベースで進める）──
	std::chrono::steady_clock::time_point m_StartClock;
	KeySound m_KeySound;	//キー音
	bool m_Started = false;
	bool m_isBattle = false;	//バトルのもろもろを消すかどうか
	bool m_AudioStarted = false;	//音楽再生をスタートしたか
	float m_MusicTime = 0.0f;		// 現在の楽曲内時刻（カウントイン中は負の値）
	float m_Bpm = 120.0f;			// メタデータから読み込むBPM
	float m_CountInTime = 0.0f;	// カウントインの長さ（1小節分の秒数）
	float m_StartDelay = 0.0f;	//カウントインの前に待つ秒数
	float m_PlayFrom = 0.0f;	//何秒から始めるか　0が最初
	int m_CountInNextBeat = 0;		// 次に鳴らすべきカウントインの拍番号

	int m_BeatsPerBar = 4;	// 拍子（メタデータから読み込み）
	float m_FrameSize = 150.0f;			// 判定円の外枠の表示サイズ
	int m_TotalNote = 0;	//譜面のノーツ数
	bool m_FullCombo = false;	//フルコンボ達成したかどうか

	bool m_PrevLaneKeyDown[Layout::kMaxLanes] = { false,false,false,false,false,false };

	// ── ロングノーツ描画（sentan/dou/oの3パーツ） ──
	void DrawLongNotes(Camera* cam);
	// ── フリックノーツ描画 ──
	void DrawFlickNotes(Camera* cam);

	// ── 判定ヒット時のフック：コンボ加算＋パーティクル生成 ──
	void OnJudge(int laneIndex, int rank, bool isLong); // rank: 0=PERFECT; 1=GREAT 2=GOOD
	void OnEmptyLanePress(int laneIndex);  // 空押し時のライトエフェクト（元JudgeLane内の処理）
	void UpdateLightEffects(float deltaTime);
	void DrawLightEffects(Camera* cam);

	static DirectX::SimpleMath::Vector3 GetLaneColor(int lane)
	{
		if (!Layout::IsLegacy()) return Layout::Color(lane);	//白黒の形の色（12/14 白黒レーン）
		switch (lane)
		{
		case 0: case 3: return DirectX::SimpleMath::Vector3(1.0f, 0.15f, 0.15f); // S, J = 赤
		case 1: case 4: return DirectX::SimpleMath::Vector3(0.2f, 1.0f, 0.3f);   // F, L = 緑
		case 2: case 5: return DirectX::SimpleMath::Vector3(0.2f, 0.4f, 1.0f);  // D, K = 青
		default: return DirectX::SimpleMath::Vector3(1.0f, 1.0f, 1.0f);
		}
	}

	//ハイウェイにするやつ
	static constexpr bool kHighwayMode = true;	//falseにするとエディターのやつ
	float m_HighwayDepth = 1800.0f;	//判定円から出現位置までの奥行
	float m_HighwayApproach = 1.2f;	//出現から判定までの秒数

	//直前にロングを押しきった曲時間を記録
	float m_GazeKickTime = -1000.0f;

	ComboHud m_ComboHud;
	KeyTexture m_keyt;

	HexHpGauge m_EnemyHp;	//敵ゲージ
	int m_LongCount = 0;	//ロングの本数(カウンターのダメージ計算に使用する)

	//スコア表示
	NumberDisplay m_ScoreDisplay;

	//必殺技描画
	SpecialBeam m_SpecialBeam;

	WeakPoint  m_WeakPoint;		//敵の弱点部位
	AttackOrbs m_AttackOrbs;	//普段の攻撃（判定円から敵へ飛ぶ光）
	ImpactFx   m_ImpactFx;		//着弾の演出
	int m_LastPressedLane = 2;	//最後に押したレーン（必殺技の狙いに使う）
	float m_LastOrbTime[6] = { -100.0f, -100.0f, -100.0f, -100.0f, -100.0f, -100.0f };	//レーンごとに最後に光を飛ばした時刻
	static constexpr float kOrbMinInterval = 0.12f;	//同じレーンから光を飛ばす最短の間隔

	//盾用
	LongShield m_LongShield;	//ロング中に敵が張る盾
	void UpdateLongShield();	//盾に知らせる

	//敵死亡時
	void SetupEnemyEvents();	//敵の状態
	bool m_FinishChecked = false;	//最後のノーツの後のとどめを済ませたか

	float m_FinishTime = 0.0f;	//全部のノーツを判定し終わった曲の時刻
	//全部のノーツを判定し終わってから、after秒たったか

	//音楽用
	HypeMeter m_Hype;				//コンボから作る盛り上がり
	float m_LastLowPass = -100.0f;	//最後に送ったフィルターの値
	bool m_NoisePlaying = false;	//ノイズを鳴らすか
	static constexpr float kNoiseVolume = 0.35f;	//盛り上がり時に消す
	static constexpr float kLowPassMinHz = 300.0f;	//盛り上がり０の時、これより高い音を削る
	static constexpr float kLowPassOpenHz = 7000.0f;	//最大の少し手前でここまで開く（最大でフィルターなし）
	static constexpr bool kUseLowPass = false;	//trueの場合籠るも実行

	std::vector<LaneTrack> m_Tracks;	//レーンの区切り
	float m_Offset = 0.0f;
	void LinkTopCameraToTracks(float bpm, int beatsPerBar);	//カメラ「上から」の間、全レーンを上から降らせる
	void ApplyLaneDirections(float bpm, int beatsPerBar);	//方向に合わせてノーツの出現位置を決め直す
	void ApplyTrackJudgePositions(float bpm, int beatsPerBar);	//区切りに合わせて判定円を動かす

	LaneDir LaneDirAt(int lane, float time) const;	//その時刻のレーンの向き

	long long m_LastBeatIndex = -1;	//最後に知らせた拍

	std::vector<CameraKey> m_CameraKeys;

	int m_AttackHitSub = 0;	//攻撃が当たったかを聞いている登録番号

	//タップを叩いたときの演出の切替
	static constexpr bool kTapRankText = false;	//判定の文字
	static constexpr bool kTapBarrier = false;	//判定円のバリアの光
	static constexpr bool kTapKeyLight = false;	//判定円から伸びる光
	static constexpr bool kTapAttackOrbs = false;//今までの攻撃の光
};