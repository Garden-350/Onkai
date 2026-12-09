#include "LicenseScene.h"
#include "Game.h"
#include "Input.h"
#include "Application.h"
#include "ScreenFade.h"
#include "TextSprite.h"
#include <algorithm>
#include <cmath>
#include <fstream>
#include <sstream>
#undef max
#undef min

using namespace DirectX::SimpleMath;

namespace
{
	// ---- 見ながら変える所 ----
	const char* kLicenseFile = "assets/license/licenses.txt";	//表示する文（UTF-8）
	constexpr int kBodyWidth = 1040;		//本文の折り返しの幅（ピクセル。1280 の画面のとき）
	constexpr int kBodyFontSize = 22;		//本文の文字の大きさ
	constexpr float kMarginX = 120.0f;		//左右の余白
	constexpr float kTop = 104.0f;			//本文の始まり（上から）
	constexpr float kBottom = 64.0f;		//本文の終わり（下から）
	constexpr float kScrollSpeed = 900.0f;	//↑↓を押し続けた時の速さ（ピクセル / 秒）
	const Vector3 kBackColor(0.035f, 0.045f, 0.085f);	//背景の色

	std::string ReadAll(const char* path)
	{
		std::ifstream f(path, std::ios::binary);
		if (!f) return "";
		std::stringstream ss;
		ss << f.rdbuf();
		return ss.str();
	}
}

LicenseScene::LicenseScene()
{
	Init();
}

LicenseScene::~LicenseScene()
{
	Uninit();
}

void LicenseScene::Init()
{
	Game* g = Game::GetInstance();
	g->GetCamera()->SetFixedPose(Vector3(0.0f, 0.0f, -10.0f), Vector3(0.0f, 0.0f, 0.0f));

	//背景（一番うしろ）
	m_Back = g->AddObject<ScreenFade>();
	m_Back->SetColor(kBackColor);
	m_Back->SetAlpha(1.0f);
	m_MySceneObjects.push_back(m_Back);

	//見出し
	{
		TextTexture::Style st; st.size = 34; st.bold = true; st.color = 0xEAF0FF;
		m_Title = g->AddObject<TextSprite>();
		m_Title->SetText("ライセンス・クレジット", st);
		m_MySceneObjects.push_back(m_Title);
	}

	//本文：ファイルが無い時は、そのことを出す
	{
		std::string text = ReadAll(kLicenseFile);
		if (text.empty())
			text = "# ファイルが見つかりません\nassets/license/licenses.txt を置いてください。";
		TextTexture::Style st; st.size = kBodyFontSize; st.color = 0xE6EAF2;
		m_Body = g->AddObject<TextSprite>();
		m_Body->SetDocument(text, kBodyWidth, st);
		m_MySceneObjects.push_back(m_Body);
	}

	//スクロールバー
	m_BarBack = g->AddObject<TextSprite>();
	m_BarBack->SetSolid();
	m_BarBack->SetColor(1.0f, 1.0f, 1.0f, 0.10f);
	m_MySceneObjects.push_back(m_BarBack);
	m_Bar = g->AddObject<TextSprite>();
	m_Bar->SetSolid();
	m_Bar->SetColor(0.62f, 0.80f, 1.0f, 0.65f);
	m_MySceneObjects.push_back(m_Bar);

	//下の操作の説明
	{
		TextTexture::Style st; st.size = 18; st.color = 0x9AA6BE;
		m_Hint = g->AddObject<TextSprite>();
		m_Hint->SetText("↑↓：スクロール　　PageUp / PageDown：1 画面ぶん　　Enter：タイトルへもどる", st);
		m_MySceneObjects.push_back(m_Hint);
	}

	//黒のフェード（一番手前）
	m_Fade = g->AddObject<ScreenFade>();
	m_Fade->SetColor(Vector3(0.0f, 0.0f, 0.0f));
	m_Fade->SetAlpha(1.0f);
	m_MySceneObjects.push_back(m_Fade);

	Layout();
}

void LicenseScene::Layout()
{
	const float sw = (float)Application::GetWidth(), sh = (float)Application::GetHeight();
	//本文：画面が狭い時は小さくする（大きい時はそのまま）
	m_BodyScale = std::min(1.0f, (sw - kMarginX * 2.0f) / (float)kBodyWidth);
	const float bodyW = kBodyWidth * m_BodyScale;
	const float left = (sw - bodyW) * 0.5f;
	const float viewPx = std::max(100.0f, sh - kTop - kBottom);	//画面の上の高さ
	m_ViewH = viewPx / m_BodyScale;									//絵の上の高さ

	m_Title->SetPosition(left, 40.0f);
	m_Body->SetPosition(left, kTop);
	m_Body->SetScale(m_BodyScale);
	m_Body->SetView(m_Scroll, m_ViewH);
	m_Hint->SetPosition(sw * 0.5f, sh - 30.0f);
	m_Hint->SetAnchor(0.5f, 0.5f);

	//スクロールバー（全部見えている時は出さない）
	const float texH = (float)m_Body->TextureHeight();
	const bool need = texH > m_ViewH + 1.0f;
	m_BarBack->SetVisible(need);
	m_Bar->SetVisible(need);
	if (need)
	{
		const float x = left + bodyW + 24.0f;
		m_BarBack->SetPosition(x, kTop);
		m_BarBack->SetSize(4.0f, viewPx);
		const float knobH = std::max(30.0f, viewPx * m_ViewH / texH);
		const float t = m_Scroll / std::max(1.0f, texH - m_ViewH);
		m_Bar->SetPosition(x - 1.0f, kTop + (viewPx - knobH) * t);
		m_Bar->SetSize(6.0f, knobH);
	}
}

void LicenseScene::Update()
{
	auto now = std::chrono::steady_clock::now();
	if (!m_ClockStarted) { m_LastClock = now; m_ClockStarted = true; }
	float dt = std::chrono::duration<float>(now - m_LastClock).count();
	m_LastClock = now;
	if (dt > 0.1f) dt = 0.1f;

	//スクロール
	const float maxScroll = std::max(0.0f, (float)m_Body->TextureHeight() - m_ViewH);
	if (!m_Leaving)
	{
		if (Input::GetKeyPress(VK_DOWN)) m_ScrollGoal += kScrollSpeed * dt;
		if (Input::GetKeyPress(VK_UP))   m_ScrollGoal -= kScrollSpeed * dt;
		if (Input::GetKeyTrigger(VK_NEXT))  m_ScrollGoal += m_ViewH * 0.9f;	//PageDown
		if (Input::GetKeyTrigger(VK_PRIOR)) m_ScrollGoal -= m_ViewH * 0.9f;	//PageUp
		if (Input::GetKeyTrigger(VK_HOME)) m_ScrollGoal = 0.0f;
		if (Input::GetKeyTrigger(VK_END))  m_ScrollGoal = maxScroll;
	}
	m_ScrollGoal = std::clamp(m_ScrollGoal, 0.0f, maxScroll);
	m_Scroll += (m_ScrollGoal - m_Scroll) * (1.0f - std::exp(-dt * 14.0f));
	Layout();

	//フェード：入る時に明ける、Enter で暗くしてタイトルへ
	if (!m_Leaving)
	{
		m_FadeAlpha = std::max(0.0f, m_FadeAlpha - dt / 0.35f);
		if (Input::GetKeyTrigger(VK_RETURN) || Input::GetKeyTrigger(VK_ESCAPE) || Input::GetKeyTrigger(VK_BACK))
			m_Leaving = true;
	}
	else
	{
		m_FadeAlpha += dt / 0.35f;
		if (m_FadeAlpha >= 1.0f)
		{
			Game::GetInstance()->ChangeScene(TITLE);
			return;
		}
	}
	m_Fade->SetAlpha(m_FadeAlpha);
}

void LicenseScene::Uninit()
{
	for (Object* o : m_MySceneObjects) Game::GetInstance()->DeleteObject(o);
	m_MySceneObjects.clear();
}
