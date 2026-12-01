#include "TitleScene.h"
#include "Game.h"
#include "Input.h"
#include "Texture2D.h"
#include "Stage1Scene.h"
#include "Collision.h"
#include "ScreenFade.h"
#include "Oto.h"
#include "Kosenjou.h"	//古戦場のワンシーン（空・影・花）
#include <algorithm>
#include <cmath>

namespace
{
	float s_LogoAngle = 0.0f;	//ロゴのy角度

	// ---- カメラとタイトルの場所（見た目を見ながら変える） ----
	const Vector3 kCamEye(0.0f, -45.0f, -760.0f);		//カメラ：地面（y = -120）の少し上
	const Vector3 kCamTarget(0.0f, 20.0f, 300.0f);		//少し上を見る（空が画面の上半分に入る）
	const Vector3 kTitlePos(0.0f, 70.0f, -80.0f);		//タイトルの真ん中
	constexpr float kTitleScale = 26.0f;

	// ---- 時間の流れ（何秒目に何時か）。朝日と夕日はゆっくり、昼と夜はさっと ----
	//   影の動きが速い・遅い時は、ここの秒を変える（間が長いほど、その間の太陽はゆっくり動く）
	//   全体をまとめて遅くしたい時は kTimeScale を小さく（0.5 で全部 2 倍の長さ）
	struct HourKey { float sec; float hour; };
	const HourKey kHourKeys[] =
	{
		//12/1：朝から始める・昼を長く・夜を短く
		{   0.0f,  6.3f },	//日の出の直後（金色の朝）
		{  22.0f,  7.4f },	//朝日：影が長い（ゆっくり）
		{  36.0f, 10.2f },	//朝 → 昼
		{  66.0f, 14.5f },	//昼：30 秒（影が短い）
		{  80.0f, 16.6f },	//午後 → 夕方の入り口（ここでホワイトアウト）
		{ 104.0f, 18.0f },	//夕日：影が長い（ゆっくり）
		{ 110.0f, 19.0f },	//日暮れ（篝火・たいまつが灯る）
		{ 115.0f, 20.5f },	//夜（月と星）
		{ 127.5f, 26.0f },	//夜の終わり：ここで暗転
		{ 127.6f, 30.0f },	//真っ暗な間に、次の日の 6 時まで進める
		{ 130.0f, 30.3f },	//1 周（= 6.3 時。最初に戻る）
	};
	constexpr float kLoopSec = 130.0f;		//1 周の長さ（kHourKeys の最後と同じにする）
	constexpr float kTimeScale = 1.0f;		//全体の速さ（0.5 = 半分の速さ）
	constexpr float kSwapSec = 80.0f;		//夕方の入り口：ホワイトアウトして、旅人と魔法都市の左右を入れかえる
	constexpr float kResetSec = 127.5f;		//夜の終わり：暗転して元に戻す（花もつぼみに戻る）
	constexpr float kBloomStart = 2.0f;		//花が咲き始める
	constexpr float kBloomEnd = 40.0f;		//満開になる

	//地面の絵（クレーターなど）。このファイルを置けば貼られる（無ければ今の土の色）
	const char* kGroundTexture = "assets/texture/kosenjou_ground.png";
	constexpr float kGroundTextureSize = 1600.0f;	//絵 1 枚が何ユニット四方にかかるか

	float HourAt(float sec)
	{
		const int n = (int)(sizeof(kHourKeys) / sizeof(kHourKeys[0]));
		for (int i = 0; i + 1 < n; i++)
		{
			if (sec <= kHourKeys[i + 1].sec)
			{
				float t = (sec - kHourKeys[i].sec) / (kHourKeys[i + 1].sec - kHourKeys[i].sec);
				return kHourKeys[i].hour + (kHourKeys[i + 1].hour - kHourKeys[i].hour) * std::clamp(t, 0.0f, 1.0f);
			}
		}
		return kHourKeys[n - 1].hour;
	}

	float Smooth(float a, float b, float x)
	{
		float t = std::clamp((x - a) / (b - a), 0.0f, 1.0f);
		return t * t * (3.0f - 2.0f * t);
	}

	// 一瞬の光：d = その時刻から何秒たったか。rise 秒で 0→1、hold 秒そのまま、fall 秒で 1→0
	float Flash(float d, float rise, float hold, float fall)
	{
		if (d < -rise || d > hold + fall) return 0.0f;
		if (d < 0.0f) return 1.0f + d / rise;
		if (d < hold) return 1.0f;
		return 1.0f - (d - hold) / fall;
	}
}

// コンストラクタ
TitleScene::TitleScene()
{
	Init();
}

// デストラクタ
TitleScene::~TitleScene()
{
	Uninit();
}

// 初期化
void TitleScene::Init()
{
	Renderer::SetDepthEnable(true);

	//古戦場（空・地面・影・花）。タイトルより先に描くので、一番先に足す
	m_Kosenjou = Game::GetInstance()->AddObject<Kosenjou>();
	m_MySceneObjects.emplace_back(m_Kosenjou);
	m_Elapsed = 0.0f;

	Oto::SetLogoPosition(kTitlePos);
	Oto::SetLogoScale(kTitleScale);
	Oto::SetLogoAxis(Vector3(0.0f, 0.0f, 0.0f));
	Oto::SetLogoRotation(Vector3(0.0f, 0.0f, 0.0f));
	s_LogoAngle = 0.0f;
	auto addPart = [&](const char* file, const Vector3& spin, const char* tex)
		{
			auto* part = Game::GetInstance()->AddObject<Oto>();
			part->Load(file, "assets/model/title");
			if (tex) part->SetTexture(tex);
			else part->SetMatcap("assets/texture/matcap_gold.png");
			part->SetSpinSpeed(spin);
			m_MySceneObjects.emplace_back(part);
			m_Kosenjou->AddShadowCaster([part]() { part->DrawShape(); });	//タイトルの影を地面に落とす
		};
	addPart("assets/model/title/oto.fbx", Vector3(0.0f, 0.0f, 0.0f), nullptr);	//音
	addPart("assets/model/title/ennyo.fbx", Vector3(0.0f, 0.0f, 0.0f),nullptr);	//延繞
	addPart("assets/model/title/kai_soto.fbx", Vector3(0.0f, 0.0f, -0.6f),nullptr);	//廻の外の円：ゆっくり右回り
	addPart("assets/model/title/kai_uti.fbx", Vector3(0.0f, 0.0f, 1.2f),nullptr);	//廻の内の円：逆向きに少し速く


	//地面の絵
	m_Kosenjou->SetGroundTexture(kGroundTexture, kGroundTextureSize);

	//---- 差し替え：モデルを用意したら、ここで読む（読めたら、箱で作った方を消す） ----
	//  大きさ（scale）と向き（rotation）は、モデルによって違うので、見ながら合わせる
	//
	//  旅人
	//	{
	//		Kosenjou::ModelDesc d;
	//		d.file = "assets/model/Player/player.fbx";
	//		d.texDir = "assets/model/Player";
	//		d.rim = 1.0f;				//逆光の縁を光らせる
	//		int id = m_Kosenjou->AddModel(d);
	//		if (id >= 0)
	//		{
	//			Vector3 p = Kosenjou::TravelerPos();
	//			m_Kosenjou->PlaceModel(id, Vector3(p.x, 0.0f, p.z), Vector3(0.0f, DirectX::XM_PI, 0.0f), 1.0f);
	//			m_Kosenjou->SetBuiltIn(Kosenjou::BuiltIn::Traveler, false);
	//		}
	//	}
	//  武器（剣を旅人のまわりに 20 本ばらまく）
	//	{
	//		Kosenjou::ModelDesc d;
	//		d.file = "assets/model/sord/Ssord.fbx";
	//		d.texDir = "assets/model/sord";
	//		int id = m_Kosenjou->AddModel(d);
	//		if (id >= 0)
	//		{
	//			m_Kosenjou->ScatterModel(id, 20, 70.0f, 420.0f, 0.8f, 1.2f, 0.45f, 2024);
	//			m_Kosenjou->SetBuiltIn(Kosenjou::BuiltIn::Weapons, false);
	//		}
	//	}
	//  建物（魔法都市）：塔のモデルを何本か置く
		{
			Kosenjou::ModelDesc d;
			d.file = "assets/model/siro/cassle.obj";
			d.texDir = "assets/model/siro";
			d.texture = "assets/model/siro/texture_chateau_plus_claire_uv_conserve.png";
			d.texBright = 1.0f;	// 暗ければ 1.3、明るすぎれば 0.8
			int id = m_Kosenjou->AddModel(d);
			if (id >= 0)
			{
				m_Kosenjou->PlaceModel(id, Vector3(-380.0f, 0.0f, 560.0f), Vector3(0, 0, 0), 130.0f);
				m_Kosenjou->SetBuiltIn(Kosenjou::BuiltIn::City, false);

				//夜の明かり（12/1）：城の正面の壁にたいまつ。場所はモデルの中の座標（読んだままの大きさ）
				//  色は (1, 0.55, 0.22) = 炎の色。最後の数字は光の届く距離
				const Vector3 kCastleTorches[] =
				{
					{ -2.20f, 6.80f, 2.22f }, { 7.33f, 1.48f, -2.27f }, { -0.45f, 1.34f, -3.10f },
					{ 3.33f, 1.56f, -1.03f }, { -3.05f, 3.20f, -0.39f }, { 0.30f, 2.92f, 0.37f },
					{ -3.92f, 1.33f, -3.08f }, { -0.85f, 4.27f, 2.53f }, { 5.85f, 2.23f, -0.13f },
					{ -3.33f, 4.81f, 1.31f }, { -2.13f, 2.16f, -2.11f }, { -0.11f, 2.39f, -1.46f },
					{ 1.59f, 2.35f, -0.80f }, { -1.32f, 3.69f, -0.25f },
				};
				for (const Vector3& p : kCastleTorches)
				{
					m_Kosenjou->AddModelLight(id, p, Color(1.0f, 0.55f, 0.22f, 1.0f), 260.0f);
				}
			}
		}

		m_Kosenjou->SetBuiltIn(Kosenjou::BuiltIn::Lamps, false);

	//画面全体のフェード（黒：始まりと Enter。白：夕方の入れかえ）
	m_Fade = Game::GetInstance()->AddObject<ScreenFade>();
	m_MySceneObjects.emplace_back(m_Fade);
	m_Fade->SetColor(Vector3(0.0f, 0.0f, 0.0f));
	m_Fade->SetAlpha(1.0f);
}

// 更新
void TitleScene::Update()
{
	// 経過時間（Game::GetDeltaTime は 0 のままなので自分で測る）
	auto now = std::chrono::steady_clock::now();
	if (!m_ClockStarted) { m_LastClock = now; m_ClockStarted = true; }
	float dt = std::chrono::duration<float>(now - m_LastClock).count();
	m_LastClock = now;
	if (dt > 0.1f) dt = 0.1f;   // 読み込み直後などで大きく飛ばないように

	// ---- カメラ（12/1）：矢印キーで、見る先（kCamTarget）のまわりをまわる ----
	//   ← → で横にまわる、↑ ↓ で高く・低く。キーを離すとなめらかに止まる。R で元の場所へ
	//   何もしていない時も、映画のカメラのようにゆっくり少しだけゆれる
	{
		const float kCamTurnSpeed = 0.6f;		//1 秒に何ラジアンまわすか
		const float kCamYawMax = 0.7f;			//横にまわせる最大（ラジアン。地面の端が見えないくらい）
		const float kCamPitchMin = -0.08f;		//下げられる最大
		const float kCamPitchMax = 0.5f;		//上げられる最大
		const float kCamSmooth = 4.0f;			//追いつく速さ（大きいほどきびきび）
		if (Input::GetKeyPress(VK_LEFT))  m_CamYawGoal += kCamTurnSpeed * dt;
		if (Input::GetKeyPress(VK_RIGHT)) m_CamYawGoal -= kCamTurnSpeed * dt;
		if (Input::GetKeyPress(VK_UP))    m_CamPitchGoal += kCamTurnSpeed * dt;
		if (Input::GetKeyPress(VK_DOWN))  m_CamPitchGoal -= kCamTurnSpeed * dt;
		if (Input::GetKeyTrigger('R')) { m_CamYawGoal = 0.0f; m_CamPitchGoal = 0.0f; }
		//m_CamYawGoal = std::clamp(m_CamYawGoal, -kCamYawMax, kCamYawMax);
		m_CamPitchGoal = std::clamp(m_CamPitchGoal, kCamPitchMin, kCamPitchMax);
		const float follow = 1.0f - std::exp(-dt * kCamSmooth);
		m_CamYaw += (m_CamYawGoal - m_CamYaw) * follow;
		m_CamPitch += (m_CamPitchGoal - m_CamPitch) * follow;

		//ゆっくりしたゆれ（横に ±0.05、縦に ±0.015 ラジアン）
		const float driftYaw = 0.05f * std::sin(m_Elapsed * 0.11f);
		const float driftPitch = 0.015f * std::sin(m_Elapsed * 0.07f + 1.0f);

		//今のカメラの場所を「見る先からの距離・横の角度・高さの角度」に直して、角度を足して戻す
		const Vector3 offset = kCamEye - kCamTarget;
		const float dist = offset.Length();
		const float yaw = std::atan2(offset.x, offset.z) + m_CamYaw + driftYaw;
		const float pitch = std::asin(offset.y / dist) + m_CamPitch + driftPitch;
		Vector3 eye = kCamTarget + Vector3(std::sin(yaw) * std::cos(pitch), std::sin(pitch), std::cos(yaw) * std::cos(pitch)) * dist;
		//地面にもぐらないように
		const float minY = Kosenjou::GroundHeight(eye.x, eye.z) + 25.0f;
		if (eye.y < minY) eye.y = minY;
		Game::GetInstance()->GetCamera()->SetFixedPose(eye, kCamTarget);
	}

	// ---- 古戦場の時間 ----
	m_Elapsed += dt * kTimeScale;
	const float sec = std::fmod(m_Elapsed, kLoopSec);	//1 周の中で何秒目か
	const float hour = HourAt(sec);
	const float hour24 = std::fmod(hour, 24.0f);
	const bool swapped = (sec >= kSwapSec && sec < kResetSec);	//夕方〜夜は、旅人と魔法都市が入れかわっている
	const float bloom = (sec < kResetSec) ? Smooth(kBloomStart, kBloomEnd, sec) : 0.0f;
	// 逆光：入れかえたあとの夕日の間だけ、旅人の縁を光らせる
	const float rim = swapped ? Smooth(16.6f, 17.4f, hour24) * (1.0f - Smooth(18.6f, 19.3f, hour24)) : 0.0f;
	// 風：入れかえた瞬間に強く吹いて、だんだん弱まる
	const float wind = 1.0f + (swapped ? 2.5f * std::exp(-(sec - kSwapSec) * 0.8f) : 0.0f);

	// 太陽を手で動かす（12/1）：A / D で東西、W / S で高さ、R で元に戻す。時間はそのまま流れる
	{
		const float kSunTurnSpeed = 0.9f;	// 1 秒に何ラジアンまわすか
		if (Input::GetKeyPress('A')) m_SunYaw += kSunTurnSpeed * dt;
		if (Input::GetKeyPress('D')) m_SunYaw -= kSunTurnSpeed * dt;
		if (Input::GetKeyPress('W')) m_SunPitch += kSunTurnSpeed * dt;
		if (Input::GetKeyPress('S')) m_SunPitch -= kSunTurnSpeed * dt;
		if (Input::GetKeyTrigger('R')) { m_SunYaw = 0.0f; m_SunPitch = 0.0f; }
		m_SunPitch = std::clamp(m_SunPitch, -1.6f, 1.6f);
		m_Kosenjou->SetSunOffset(m_SunYaw, m_SunPitch);
	}

	m_Kosenjou->SetHour(hour24);
	m_Kosenjou->SetBloom(bloom);
	m_Kosenjou->SetSwapped(swapped);
	m_Kosenjou->SetRim(rim);
	m_Kosenjou->SetWind(wind);
	m_Kosenjou->SetTime(m_Elapsed);

	// ---- タイトル：いつもはゆっくり、入れかえの前後だけくるくる速く回る ----
	const float spinBoost = 10.0f * std::exp(-std::fabs(sec - kSwapSec) * 3.0f);
	s_LogoAngle += (DirectX::XM_PIDIV2 + spinBoost) * dt;
	Oto::SetLogoRotation(Vector3(0.0f, s_LogoAngle, 0.0f));

	// ---- Enter で曲選びへ ----
	if (!m_Leaving)
	{
		// 黒から 0.8 秒で明ける
		m_FadeAlpha -= dt / 0.8f;
		if (m_FadeAlpha < 0.0f) m_FadeAlpha = 0.0f;

		if (Input::GetKeyTrigger(VK_RETURN)) m_Leaving = true;
	}
	else
	{
		// 0.5 秒で暗転してから曲選択へ
		m_FadeAlpha += dt / 0.5f;
		if (m_FadeAlpha >= 1.0f)
		{
			Game::GetInstance()->ChangeScene(SELECT);
			return;
		}
	}

	// ---- 画面全体のフェード：一番濃いものを使う ----
	float alpha = 0.0f;
	Vector3 color(1.0f, 1.0f, 1.0f);
	float white = Flash(sec - kSwapSec, 0.3f, 0.15f, 1.0f);		//夕方：ホワイトアウト（真っ白の間に入れかわる）
	if (white > alpha) { alpha = white; color = Vector3(1.0f, 1.0f, 1.0f); }
	float black = Flash(sec - kResetSec, 0.6f, 0.3f, 1.0f);		//夜の終わり：暗転（真っ暗の間に元に戻る）
	if (black > alpha) { alpha = black; color = Vector3(0.0f, 0.0f, 0.0f); }
	if (m_FadeAlpha >= alpha) { alpha = m_FadeAlpha; color = Vector3(0.0f, 0.0f, 0.0f); }	//始まりと Enter の黒
	m_Fade->SetColor(color);
	m_Fade->SetAlpha(alpha);
}


// 終了処理
void TitleScene::Uninit()
{
	for (auto& o : m_MySceneObjects) {
		Game::GetInstance()->DeleteObject(o);
	}
	m_MySceneObjects.clear();
	m_Logo.clear();
	m_Lake = nullptr;
	m_Fade = nullptr;
	m_Kosenjou = nullptr;
	kai_in = nullptr;
	kai_out = nullptr;
}
