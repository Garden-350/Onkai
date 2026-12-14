#include "TitleScene.h"
#include "Game.h"
#include "Input.h"
#include "Texture2D.h"
#include "Stage1Scene.h"
#include "Collision.h"
#include "ScreenFade.h"
#include "Oto.h"
#include "Kosenjou.h"	//古戦場のワンシーン（空・影・花）
#include "LightBars.h"	//光の柱
#include "PianoIO.h"	//ピアノの音と MIDI 鍵盤
#include "TextSprite.h"
#include "Application.h"
#include <algorithm>
#include <cmath>
#include "PetalStorm.h"
#include "SunBeams.h"

namespace
{
	float s_LogoAngle = 0.0f;	//ロゴのy角度

	// ---- 見た目を見ながら変える所 ----
	constexpr float kMeter = 55.0f;							//1m が何ユニットか（旅人の高さから）
	const Vector3 kCamXZ(-150.0f, 0.0f, -270.0f);			//カメラの場所（x, z）。y は地面の高さ + kCamHeight
	constexpr float kCamHeight = 80.0f;						//カメラの高さ（地面から。80 ≒ 1.5m）
	const Vector3 kLookOffset(0.0f, 10.0f, 0.0f);			//見る先：ピアノの真ん中からのずらし
	constexpr float kPianoTurn = 0.30f;						//ピアノの向き：カメラの方からずらす角度（ラジアン。ふたの開いた側が少し見える）
	constexpr float kMoonLift = 60.0f;						//月：ふたの一番高い所から、さらに上へ（ユニット。0 でふたのふちにかかる）
	constexpr float kTitleHour = 6.5f;	//時刻（昼）
	constexpr float kSunElev = 0.08f;	//太陽の高さ（ラジアン）。0.70 ≒ 40° で昼、0.15 ≒ 9° で夕方の金色の光
	constexpr float kSunSide = 1.4f;	//太陽を「カメラの方」から横へずらす角度。0 だと真正面からでのっぺりする
	const Vector3 kTitlePos(330.0f, 140.0f, 240.0f);		//タイトルの真ん中（画面の右上あたり）
	constexpr float kTitleScale = 10.0f;
	constexpr float kFadeInSec = 1.5f;						//黒から明けるまで
	constexpr float kSpotHeight = 6.0f;	//スポットライトの高さ（m）
	constexpr float kSpotPower = 2.5f;	//白い光の強さ
	constexpr float kSpotCone = 20.0f;	//光の円すいの半分の角度（度）。20 で、ピアノのまわり 2m くらいが丸く明るい

	//弾く人の目のカメラ：鍵盤を押すと近づき、しばらく弾かないと戻る
	constexpr float kPlayHold = 3.0f;		//最後に弾いて（離して）から何秒で、遠くのカメラへ戻り始めるか
	constexpr float kZoomInSpeed = 2.2f;	//近づく速さ（大きいほど速い）
	constexpr float kZoomOutSpeed = 0.7f;	//戻る速さ（ゆっくり）
	constexpr float kSeatBack = 0.45f;		//目：鍵盤の手前から、うしろへ何 m（椅子のあたり）
	constexpr float kEyeUp = 0.30f;			//目：鍵盤の上から、上へ何 m（座った人の目 ≒ 床から 1.3m）
	constexpr float kEyeSide = 0.1f;		//目：右へ何 m（＋で右、−で左。少し斜めから見ると立体的）
	constexpr float kLookIn = 0.40f;		//見る先：鍵盤から、奥へ何 m（譜面台のあたり）
	constexpr float kLookDown = 0.0f;		//見る先：鍵盤の高さから、下へ何 m
	constexpr float kFollowKeys = 0.0f;		//弾いている所へ、見る先をどれだけ寄せるか（0 で真ん中のまま、1 でぴったり）
	constexpr float kFollowSpeed = 0.0f;	//見る先が弾いている所へ寄る速さ
	constexpr float kArcUp = 0.35f;			//近づく・戻る途中で、少し上を通る（m）


	constexpr float kFillPower = 1.5f;	//ピアノを前から照らす明かりの強さ
	constexpr float kMenuY0 = 0.74f;			//「スタート」の高さ（画面の高さの何割）
	constexpr float kMenuStep = 54.0f;			//「ライセンス」までの間（ピクセル）

	//PC のキー 音（DAW と同じ並び）。下の段：Z〜M が C3〜B3（黒鍵は S D G H J）、上の段：Q〜P が C4〜E5（黒鍵は 2 3 5 6 7 9 0）

	struct KeyNote { int key; int note; };
	const KeyNote kKeyNotes[] =
	{
		{ 'Z', 48 }, { 'S', 49 }, { 'X', 50 }, { 'D', 51 }, { 'C', 52 }, { 'V', 53 }, { 'G', 54 },
		{ 'B', 55 }, { 'H', 56 }, { 'N', 57 }, { 'J', 58 }, { 'M', 59 },
		{ 'Q', 60 }, { '2', 61 }, { 'W', 62 }, { '3', 63 }, { 'E', 64 }, { 'R', 65 }, { '5', 66 },
		{ 'T', 67 }, { '6', 68 }, { 'Y', 69 }, { '7', 70 }, { 'U', 71 }, { 'I', 72 }, { '9', 73 },
		{ 'O', 74 }, { '0', 75 }, { 'P', 76 },
	};
	constexpr float kPcVelocity = 0.75f;	//PC のキーの強さ（MIDI 鍵盤は押した強さそのまま）

	constexpr bool  kArrowCamera = false;	//矢印キーでカメラをまわすか（メニューで ↑↓ を使うので切っておく）
	constexpr float kMenuHideOnPlay = 0.75f;	//ピアノを弾いている間、メニューをどれだけうすくするか（0 でそのまま）
	constexpr float kPetalSec = 1.6f;		//スタート：花吹雪だけを見せる秒（このあと暗転が始まる）
	constexpr float kLeaveFadeSec = 0.7f;	//スタート：暗転の秒
	constexpr float kLicenseFadeSec = 0.4f;	//ライセンス：暗転の秒（花吹雪なし）
	constexpr float kStormWind = 4.0f;		//花吹雪の間、花畑の風をここまで強くする（いつもは 1）
	constexpr float kBeamPower = 1.0f;		//朝日の光の筋の強さ（0 で消える）
	constexpr float kEnvProbeUp = 0.3f;		//空の映りこみを撮る場所：ピアノの真ん中から上へ何 m
	constexpr float kLogoLift = 0.5f;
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

void TitleScene::PlayPose(DirectX::SimpleMath::Vector3& eye, DirectX::SimpleMath::Vector3& target) const
{
	const Vector3 mid = m_Piano.KeyTop(60);	//真ん中のド
	Vector3 right = m_Piano.KeyTop(GrandPiano::kHighest) - m_Piano.KeyTop(GrandPiano::kLowest);	//低い音->高い音 ＝ 弾く人の右
	right.y = 0.0f; right.Normalize();
	Vector3 back = mid - m_Piano.Center();	//ピアノの胴->鍵盤 ＝ 弾く人の方
	back.y = 0.0f; back.Normalize();

	//弾いている所（なめらかに動く番号）が、真ん中のドから右へどれだけか
	const float n = std::clamp(m_FocusNote, 36.0f, 96.0f);	//はしまで行きすぎないように
	const int n0 = (int)std::floor(n);
	const float f = n - (float)n0;
	const float along = (1.0f - f) * (m_Piano.KeyTop(n0) - mid).Dot(right) + f * (m_Piano.KeyTop(n0 + 1) - mid).Dot(right);

	const Vector3 up(0.0f, 1.0f, 0.0f);
	const Vector3 eyeBase = mid + right * (along * kFollowKeys * 0.4f);	//目は少しだけついていく（首を向けるくらい）
	const Vector3 lookBase = mid + right * (along * kFollowKeys);
	eye = eyeBase + back * (kSeatBack * kMeter) + right * (kEyeSide * kMeter) + up * (kEyeUp * kMeter);
	target = lookBase - back * (kLookIn * kMeter) - up * (kLookDown * kMeter);
}

// 初期化
void TitleScene::Init()
{
	sound.Init();
	sound.Play(SOUND_NATURE_2);
	sound.SetVolume(SOUND_NATURE_2, 0.3f);

	Renderer::SetDepthEnable(true);
	Game* g = Game::GetInstance();
	g->GetCamera()->SetFixedPose(Vector3(0.0f, 0.0f, -10.0f), Vector3(0.0f, 0.0f, 0.0f));

	//古戦場（空・地面・影・花）。タイトルより先に描くので一番先に足す
	m_Kosenjou = Game::GetInstance()->AddObject<Kosenjou>();
	m_MySceneObjects.emplace_back(m_Kosenjou);
	m_Elapsed = 0.0f;
	m_Kosenjou->SetBuiltIn(Kosenjou::BuiltIn::Traveler, false);
	m_Kosenjou->SetBuiltIn(Kosenjou::BuiltIn::Weapons, false);	//剣（「戦いのあとの丘」にしたい時は true に）
	m_Kosenjou->SetBuiltIn(Kosenjou::BuiltIn::Ruins, false);
	m_Kosenjou->SetGroundTexture("assets/texture/ground.jpg", 1600.0f);	//地面の絵。1600 = 絵1枚が地面の1600四方

	//ピアノ
	{
		const Vector3 top = Kosenjou::HillTop();
		m_CamEye = Vector3(kCamXZ.x, Kosenjou::GroundHeight(kCamXZ.x, kCamXZ.z) + kCamHeight, kCamXZ.z);
		const float yaw = std::atan2(m_CamEye.x - top.x, m_CamEye.z - top.z) + kPianoTurn;	//鍵盤（+z）をカメラの方へ
		m_Piano.Init(top - Vector3(0.0f, 2.0f, 0.0f), yaw, kMeter);
		m_CamTarget = m_Piano.Center() + kLookOffset;
		m_Kosenjou->AddDrawHook([this]() { m_Piano.Draw(); });
		m_Kosenjou->AddShadowCaster([this]() { m_Piano.DrawShape(); });

		//月：カメラから見て、ふたの一番高い所の少し上
		Vector3 toMoon = (m_Piano.LidTip() + Vector3(0.0f, kMoonLift, 0.0f)) - m_CamEye;
		m_Kosenjou->SetMoonDir(toMoon);
	}

	const Vector3 c = m_Piano.Center();
	Oto::SetLogoPosition(Vector3(c.x, m_Piano.LidTip().y + kLogoLift * kMeter, c.z));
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
	addPart("assets/model/title/ennyo.fbx", Vector3(0.0f, 0.0f, 0.0f), nullptr);	//延繞
	addPart("assets/model/title/kai_soto.fbx", Vector3(0.0f, 0.0f, -0.6f), nullptr);	//廻の外の円：ゆっくり右回り
	addPart("assets/model/title/kai_uti.fbx", Vector3(0.0f, 0.0f, 1.2f), nullptr);	//廻の内の円：逆向きに少し速く

	//建物（城）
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
			const Vector3 kCastleTorches[] =
			{
				{ -2.20f, 6.80f, 2.22f }, { 7.33f, 1.48f, -2.27f }, { -0.45f, 1.34f, -3.10f },
				{ 3.33f, 1.56f, -1.03f }, { -3.05f, 3.20f, -0.39f }, { 0.30f, 2.92f, 0.37f },
				{ -3.92f, 1.33f, -3.08f }, { -0.85f, 4.27f, 2.53f }, { 5.85f, 2.23f, -0.13f },
				{ -3.33f, 4.81f, 1.31f }, { -2.13f, 2.16f, -2.11f }, { -0.11f, 2.39f, -1.46f },
				{ 1.59f, 2.35f, -0.80f }, { -1.32f, 3.69f, -0.25f },
			};
			//for (const Vector3& p : kCastleTorches)
			//{
			//	m_Kosenjou->AddModelLight(id, p, Color(1.0f, 0.55f, 0.22f, 1.0f), 260.0f);
			//}
		}
	}
	m_Kosenjou->SetBuiltIn(Kosenjou::BuiltIn::Lamps, false);

	//光の柱（Kosenjou とロゴのあとに描く）
	m_Bars = Game::GetInstance()->AddObject<LightBars>();
	m_Bars->SetMeter(kMeter);
	m_MySceneObjects.emplace_back(m_Bars);

	//ゴッドレイ
	m_Beams = Game::GetInstance()->AddObject<SunBeams>();
	m_Beams->Setup(m_Kosenjou, m_Piano.Center());
	m_Beams->SetPower(kBeamPower);
	m_Beams->SetViewFrom(m_CamEye);
	m_MySceneObjects.emplace_back(m_Beams);

	m_Kosenjou->SetEnvProbe(m_Piano.Center() + Vector3(0.0f, kEnvProbeUp * kMeter, 0.0f));

	//ピアノの音と MIDI 鍵盤（2 回目からは何もしない）
	PianoIO::Get().Init("assets/sound/piano.sf2");

	{
		TextTexture::Style st; st.size = 30; st.bold = true; st.color = 0xFFFFFF;
		m_MenuStart = Game::GetInstance()->AddObject<TextSprite>();
		m_MenuStart->SetText("スタート", st);
		m_MenuStart->SetAnchor(0.5f, 0.5f);
		m_MySceneObjects.emplace_back(m_MenuStart);
		m_MenuLicense = Game::GetInstance()->AddObject<TextSprite>();
		m_MenuLicense->SetText("ライセンス", st);
		m_MenuLicense->SetAnchor(0.5f, 0.5f);
		m_MySceneObjects.emplace_back(m_MenuLicense);
		TextTexture::Style cs = st; cs.size = 24; cs.color = 0x9FD0FF;
		m_MenuCursor = Game::GetInstance()->AddObject<TextSprite>();
		m_MenuCursor->SetText(reinterpret_cast<const char*>(u8"▶"), cs);
		m_MenuCursor->SetAnchor(1.0f, 0.5f);
		m_MySceneObjects.emplace_back(m_MenuCursor);
		TextTexture::Style hs; hs.size = 16; hs.color = 0xAEB8CC;
		m_KeyHint = Game::GetInstance()->AddObject<TextSprite>();
		m_KeyHint->SetText("↑↓：えらぶ　Enter：決定　　ZからM・QからP：ピアノ　Space：ペダル", hs);
		m_KeyHint->SetAnchor(0.5f, 0.5f);
		m_MySceneObjects.emplace_back(m_KeyHint);
	}

	PianoIO::Get().DrainMidi();
	PianoIO::Get().SetMidiThru(true);

	//花吹雪
	m_Petals = Game::GetInstance()->AddObject<PetalStorm>();
	m_MySceneObjects.emplace_back(m_Petals);

	//画面全体のフェード（黒：始まりと Enter）。一番最後に描く
	m_Fade = Game::GetInstance()->AddObject<ScreenFade>();
	m_MySceneObjects.emplace_back(m_Fade);
	m_Fade->SetColor(Vector3(0.0f, 0.0f, 0.0f));
	m_Fade->SetAlpha(1.0f);
}

void TitleScene::UpdateMenu(float dt)
{
	(void)dt;

	//並べる（画面の大きさが変わってもいいように毎回）
	const float sw = (float)Application::GetWidth(), sh = (float)Application::GetHeight();
	const float y0 = sh * kMenuY0, y1 = y0 + kMenuStep;
	m_MenuStart->SetPosition(sw * 0.5f, y0);
	m_MenuLicense->SetPosition(sw * 0.5f, y1);
	m_KeyHint->SetPosition(sw * 0.5f, sh - 26.0f);

	//えらんでいる方は白くはっきり、もう片方はうすく
	m_MenuStart->SetColor(1.0f, 1.0f, 1.0f, m_Menu == 0 ? 1.0f : 0.45f);
	m_MenuLicense->SetColor(1.0f, 1.0f, 1.0f, m_Menu == 1 ? 1.0f : 0.45f);
	TextSprite* sel = (m_Menu == 0) ? m_MenuStart : m_MenuLicense;
	const float half = sel->TextureWidth() * 0.5f;
	m_MenuCursor->SetPosition(sw * 0.5f - half - 14.0f, m_Menu == 0 ? y0 : y1);
	m_MenuCursor->SetAlpha(0.65f + 0.35f * std::sin(m_Elapsed * 4.0f));	//ゆっくり光る
}

void TitleScene::NoteOn(int note, float velocity01, bool playSound)
{
	if (note < GrandPiano::kLowest || note > GrandPiano::kHighest) return;
	if (playSound) PianoIO::Get().NoteOn(note, velocity01);	//MIDI 鍵盤の音は、音のスレッドがもう鳴らしている
	m_NoteDown[note] = true;			//カメラ：押している
	m_LastPlayTime = m_Elapsed;			//カメラ：弾いた時刻
	m_FocusGoal = (float)note;			//カメラ：弾いている所へ寄せる
	m_Piano.Press(note, velocity01);
	m_Bars->NoteOn(note, velocity01, m_Piano.KeyTop(note));
}

void TitleScene::NoteOff(int note, bool playSound)
{
	if (note < GrandPiano::kLowest || note > GrandPiano::kHighest) return;
	if (playSound) PianoIO::Get().NoteOff(note);
	m_NoteDown[note] = false;			//カメラ：離した
	m_LastPlayTime = m_Elapsed;			//カメラ：離した時から数える
	m_Piano.Release(note);
	m_Bars->NoteOff(note);
}

void TitleScene::UpdatePiano()
{
	PianoIO& io = PianoIO::Get();
	io.Update();

	//PC のキー
	for (const KeyNote& kn : kKeyNotes)
	{
		if (Input::GetKeyTrigger(kn.key)) { m_PcKeyDown[kn.key] = true; NoteOn(kn.note, kPcVelocity, true); }
		if (m_PcKeyDown[kn.key] && !Input::GetKeyPress(kn.key)) { m_PcKeyDown[kn.key] = false; NoteOff(kn.note, true); }
	}
	if (Input::GetKeyTrigger(VK_SPACE)) io.Pedal(true);
	if (Input::GetKeyRelease(VK_SPACE)) io.Pedal(false);

	//MIDI 鍵盤（音はもう鳴っているので、見た目だけ）
	MidiEvent e;
	while (io.PopMidi(e))
	{
		if (e.IsNoteOn()) NoteOn(e.data1, e.data2 / 127.0f, false);
		else if (e.IsNoteOff()) NoteOff(e.data1, false);
	}

	//光の柱の色で、ピアノと花を照らす
	std::vector<LightBars::Light> lights;
	m_Bars->GetLights(lights, 8);
	std::vector<Kosenjou::ExtraLight> extra;
	for (const LightBars::Light& l : lights) extra.push_back({ l.pos, l.color, l.radius });
	//ピアノを前から照らす明かり（カメラ側の斜め上から、うすい月の色）
	//{
	//	Vector3 toCam = m_CamEye - m_Piano.Center(); toCam.y = 0.0f; toCam.Normalize();
	//	Kosenjou::ExtraLight fill;
	//	fill.pos = m_Piano.Center() + toCam * (2.0f * kMeter) + Vector3(0.0f, 2.5f * kMeter, 0.0f);
	//	fill.color = Vector3(0.35f, 0.42f, 0.60f) * kFillPower;
	//	fill.radius = 6.0f * kMeter;
	//	extra.push_back(fill);
	//}
	
	//スポットライト：ピアノの真上から、白い光で照らす
	{
		Kosenjou::ExtraLight s;
		const Vector3 aim = m_Piano.Center() - Vector3(0.0f, 0.3f * kMeter, 0.0f);	//照らす所：ピアノの真ん中（少し下）
		s.pos = aim + Vector3(0.0f, kSpotHeight * kMeter, 0.0f);	//その真上
		s.dir = aim - s.pos;										//真下を向く
		s.color = Vector3(1.0f, 1.0f, 1.0f) * kSpotPower;			//白
		s.radius = kSpotHeight * 3.0f * kMeter;						//届く距離（高さの 3 倍。短いと地面まで届かない）
		s.coneDeg = kSpotCone;
		s.softDeg = 10.0f;
		extra.push_back(s);
	}


	//太陽：カメラの斜めうしろ・上に置いて、ピアノの正面を照らす
	{
		const float a = (kTitleHour - 6.0f) / 12.0f * DirectX::XM_PI;
		Vector3 base(std::cos(a), std::sin(a) * 0.85f, 0.45f); base.Normalize();	//Kosenjou が時刻から決める向き
		Vector3 toCam = m_CamEye - m_Piano.Center(); toCam.y = 0.0f; toCam.Normalize();
		const float wantAz = std::atan2(toCam.z, toCam.x) + kSunSide;	//ほしい向き（東西）
		const float baseAz = std::atan2(base.z, base.x);
		const float baseEl = std::asin(base.y);
		m_Kosenjou->SetSunOffset(wantAz - baseAz, kSunElev - baseEl);	//ほしい向き − 元の向き ＝ ずらす量
	}
	m_Kosenjou->SetExtraLights(extra);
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
	m_Elapsed += dt;

	// ---- カメラ：矢印キーで、見る先のまわりをまわる。Backspace で元の場所へ（R はピアノの鍵盤になったので） ----
	{
		const float kCamTurnSpeed = 0.6f;		//1 秒に何ラジアンまわすか
		const float kCamYawMax = 1.7f;			//横にまわせる最大
		const float kCamPitchMin = -0.08f;		//下げられる最大
		const float kCamPitchMax = 3.5f;		//上げられる最大
		const float kCamSmooth = 4.0f;			//追いつく速さ（大きいほどきびきび）

		const bool shift = Input::GetKeyPress(VK_SHIFT);
		if (Input::GetKeyPress(VK_LEFT))  m_CamYawGoal += kCamTurnSpeed * dt;
		if (Input::GetKeyPress(VK_RIGHT)) m_CamYawGoal -= kCamTurnSpeed * dt;
		if (shift && Input::GetKeyPress(VK_UP))   m_CamPitchGoal += kCamTurnSpeed * dt;
		if (shift && Input::GetKeyPress(VK_DOWN)) m_CamPitchGoal -= kCamTurnSpeed * dt;

		m_CamYawGoal = std::clamp(m_CamYawGoal, -kCamYawMax, kCamYawMax);
		m_CamPitchGoal = std::clamp(m_CamPitchGoal, kCamPitchMin, kCamPitchMax);
		const float follow = 1.0f - std::exp(-dt * kCamSmooth);
		m_CamYaw += (m_CamYawGoal - m_CamYaw) * follow;
		m_CamPitch += (m_CamPitchGoal - m_CamPitch) * follow;

		//ゆっくりしたゆれ（映画のカメラのように）
		const float driftYaw = 0.03f * std::sin(m_Elapsed * 0.11f);
		const float driftPitch = 0.010f * std::sin(m_Elapsed * 0.07f + 1.0f);

		const Vector3 offset = m_CamEye - m_CamTarget;
		const float dist = offset.Length();
		const float yaw = std::atan2(offset.x, offset.z) + m_CamYaw + driftYaw;
		const float pitch = std::asin(offset.y / dist) + m_CamPitch + driftPitch;
		Vector3 eye = m_CamTarget + Vector3(std::sin(yaw) * std::cos(pitch), std::sin(pitch), std::cos(yaw) * std::cos(pitch)) * dist;
		const float minY = Kosenjou::GroundHeight(eye.x, eye.z) + 25.0f;	//地面にもぐらないように
		if (eye.y < minY) eye.y = minY;
		//Game::GetInstance()->GetCamera()->SetFixedPose(eye, m_CamTarget);
		//弾いたら、弾く人の目へ近づく（しばらく弾かなければ戻る）
		bool anyDown = false;
		for (bool d : m_NoteDown) anyDown = anyDown || d;
		const bool playing = anyDown || (m_Elapsed - m_LastPlayTime) < kPlayHold;
		const float speed = playing ? kZoomInSpeed : kZoomOutSpeed;
		m_PlayBlend += ((playing ? 1.0f : 0.0f) - m_PlayBlend) * (1.0f - std::exp(-dt * speed));
		m_FocusNote += (m_FocusGoal - m_FocusNote) * (1.0f - std::exp(-dt * kFollowSpeed));
		const float s = m_PlayBlend * m_PlayBlend * (3.0f - 2.0f * m_PlayBlend);	//動き始めと終わりをなめらかに（smoothstep）
		Vector3 playEye, playTarget;
		PlayPose(playEye, playTarget);
		const Vector3 camEye = Vector3::Lerp(eye, playEye, s) + Vector3(0.0f, std::sin(s * DirectX::XM_PI) * kArcUp * kMeter, 0.0f);
		const Vector3 camTarget = Vector3::Lerp(m_CamTarget, playTarget, s);
		Game::GetInstance()->GetCamera()->SetFixedPose(camEye, camTarget);
	}

	// ---- 夜で固定 ----
	m_Kosenjou->SetHour(kTitleHour);
	m_Kosenjou->SetBloom(1.0f);
	m_Kosenjou->SetSwapped(false);
	m_Kosenjou->SetRim(0.0f);
	m_Kosenjou->SetWind(1.0f);
	m_Kosenjou->SetTime(m_Elapsed);

	// ---- ピアノ ----
	if (!m_Leaving) UpdatePiano();
	m_Piano.Update(dt);

	// ---- タイトル：ゆっくり回る ----
	s_LogoAngle += DirectX::XM_PIDIV2 * 0.5f * dt;
	Oto::SetLogoRotation(Vector3(0.0f, s_LogoAngle, 0.0f));


	if (!m_Leaving)
	{
		m_FadeAlpha -= dt / kFadeInSec;
		if (m_FadeAlpha < 0.0f) m_FadeAlpha = 0.0f;
		if (Input::GetKeyTrigger(VK_UP) || Input::GetKeyTrigger(VK_DOWN)) m_Menu = 1 - m_Menu;	//2つなので、どちらでも入れかわる
		const float s = m_PlayBlend * m_PlayBlend * (3.0f - 2.0f * m_PlayBlend);
		UpdateMenu((1.0f - m_FadeAlpha) * (1.0f - kMenuHideOnPlay * s));	//明けるにつれて出る・弾いている間はうすく
		if (Input::GetKeyTrigger(VK_RETURN))
		{
			m_Leaving = true;
			m_LeaveTime = 0.0f;
			m_NextScene = (m_Menu == 0) ? SELECT : LICENSE;	//スタート → 曲選び、ライセンス → ライセンスの画面
			for (int k = 0; k < 256; k++) m_PcKeyDown[k] = false;
			PianoIO::Get().AllNotesOff();	//ペダルを上げて、全部の音を止める
			m_Bars->AllOff();
			if (m_NextScene == SELECT) m_Petals->Start();	//花吹雪
		}
	}
	else
	{
		m_LeaveTime += dt;
		//メニューはすっと消す
		UpdateMenu(std::max(0.0f, 1.0f - m_LeaveTime / 0.3f) * (1.0f - m_FadeAlpha));
		if (m_NextScene == SELECT)
		{
			//花吹雪を kPetalSec 見せてから暗転
			const float t = (m_LeaveTime - kPetalSec) / kLeaveFadeSec;
			m_FadeAlpha = std::max(m_FadeAlpha, std::clamp(t, 0.0f, 1.0f));
		}
		else
		{
			m_FadeAlpha += dt / kLicenseFadeSec;
		}
		if (m_FadeAlpha >= 1.0f)
		{
			sound.Stop(SOUND_NATURE_2);
			Game::GetInstance()->ChangeScene((SceneName)m_NextScene);
			return;
		}
	}

	m_Fade->SetColor(Vector3(0.0f, 0.0f, 0.0f));
	m_Fade->SetAlpha(m_FadeAlpha);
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
	m_Bars = nullptr;
	kai_in = nullptr;
	kai_out = nullptr;
	m_Piano.Uninit();
}
