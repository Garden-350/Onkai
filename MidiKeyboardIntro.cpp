#include "MidiKeyboardIntro.h"
#include "MidiLanes.h"
#include "Camera.h"
#include "Application.h"
#include <algorithm>
#include <cmath>
#undef max
#undef min

using namespace DirectX::SimpleMath;

namespace
{
	//調整用
	constexpr float kWhiteW = 30.0f;		//白鍵の幅（すき間込み）
	constexpr float kWhiteH = 130.0f;		//白鍵の長さ
	constexpr float kBlackW = 18.0f;		//黒鍵の幅
	constexpr float kBlackH = 80.0f;		//黒鍵の長さ
	constexpr float kGap = 2.0f;			//白鍵どうしのすき間
	constexpr float kIntroBottom = 150.0f;	//最初：画面の下から、鍵盤の下のはしまで
	constexpr float kStagger = 0.035f;		//となりの鍵盤が浮かぶまでの間（秒）。36 鍵で約 1.3 秒
	constexpr float kRiseSec = 0.40f;		//1 本が浮かび上がるのにかける秒
	constexpr float kRisePx = 70.0f;		//どれだけ下から上がってくるか
	constexpr float kHoldSec = 1.2f;		//出そろってから、すみへ動くまでkklddsssss
	constexpr float kMoveSec = 0.6f;		//すみへ動くのにかける秒
	constexpr bool  kStayAsGuide = true;	//true：すみに小さく残す　false：消す
	constexpr float kGuideScale = 0.45f;	//すみに残す時の大きさ
	constexpr float kGuideRight = 30.0f;	//すみに残す時：画面の右から
	constexpr float kGuideBottom = 24.0f;	//　　　　　　　画面の下から
	constexpr float kGuideAlpha = 0.85f;

	//レーンの色
	const Vector3 kLaneColorsOld[MidiLanes::kLanes] =
	{
		{ 0.35f, 0.65f, 1.00f }, { 0.40f, 0.90f, 0.75f }, { 0.75f, 0.90f, 0.35f },
		{ 1.00f, 0.80f, 0.30f }, { 1.00f, 0.50f, 0.40f }, { 0.90f, 0.45f, 0.95f },
	};
	//レーンの色
	Vector3 LaneColorOf(int lane) { return Layout::IsLegacy() ? kLaneColorsOld[std::clamp(lane, 0, 5)] : Layout::Color(lane); }

	bool IsBlack(int note) { const int pc = note % 12; return pc == 1 || pc == 3 || pc == 6 || pc == 8 || pc == 10; }
	float Clamp01(float v) { return std::clamp(v, 0.0f, 1.0f); }
	float Smooth(float v) { v = Clamp01(v); return v * v * (3.0f - 2.0f * v); }
	float EaseOutBack(float t)	//少し行きすぎて戻る。いるなら
	{
		const float c1 = 1.70158f, c3 = c1 + 1.0f;
		const float u = t - 1.0f;
		return 1.0f + c3 * u * u * u + c1 * u * u;
	}
	Vector3 Lerp3(const Vector3& a, const Vector3& b, float t) { return a + (b - a) * t; }
}

void MidiKeyboardIntro::Init()
{
	Layout();
	m_MaxQuads = (int)m_Keys.size() * 2 + MidiLanes::kLanes * 2 + 8;
	m_Verts.resize((size_t)m_MaxQuads * 4);
	for (VERTEX_3D& v : m_Verts) { v.position = Vector3(0, 0, 0); v.normal = Vector3(0, 0, -1); v.color = Color(1, 1, 1, 1); v.uv = Vector2(0, 0); }
	m_VB.Create(m_Verts);	//書きかえられる頂点バッファ（毎フレーム Modify）
	std::vector<unsigned int> idx;
	idx.reserve((size_t)m_MaxQuads * 6);
	for (unsigned int q = 0; q < (unsigned int)m_MaxQuads; q++)
	{
		const unsigned int b = q * 4;
		idx.insert(idx.end(), { b, b + 1, b + 2, b + 2, b + 1, b + 3 });
	}
	m_IB.Create(idx);
	m_Verts.clear();
	m_Shader.Create("shader/unlitTextureVS.hlsl", "shader/flatColorPS.hlsl");
}

void MidiKeyboardIntro::Draw(Camera* cam)
{
	if (!m_Playing || m_Keys.empty()) return;
	const float t = std::chrono::duration<float>(std::chrono::steady_clock::now() - m_Start).count();
	const int n = (int)m_Keys.size();
	const float allUp = (n - 1) * kStagger + kRiseSec;	//全部が出そろう秒
	const float sw = (float)Application::GetWidth(), sh = (float)Application::GetHeight();
	m_Scale = 1.0f;
	m_OK = (sw - m_TotalW) * 0.5f;				//横：真ん中
	m_OY = sh - kGuideBottom - kWhiteH;			//縦：画面の下（下から kGuideBottom の所に鍵盤の下のはし）
	const float allAlpha = kGuideAlpha;			//濃さ

	m_Verts.clear();
	//1 本ずつの「浮かび」：左（低い音）から順に
	auto rise = [&](int i, float& dy, float& a)
		{
			const float u = Clamp01((t - i * kStagger) / kRiseSec);
			dy = (1.0f - EaseOutBack(u)) * kRisePx;
			a = Smooth(u * 2.5f) * allAlpha;
		};
	const Vector3 white(0.97f, 0.97f, 0.95f), black(0.07f, 0.07f, 0.09f);

	//白鍵
	for (int i = 0; i < n; i++)
	{
		const KeyRect& k = m_Keys[i];
		if (k.block) continue;
		float dy, a; rise(i, dy, a);
		if (a <= 0.001f) continue;
		const Vector3 lc = k.lane >= 0 ? LaneColorOf(k.lane) : white;
		const bool down = MidiLanes::IsNoteDown(k.note);
		const Vector3 c = Lerp3(white, lc, down ? 0.85f : 0.22f);
		const float sink = down ? 3.0f : 0.0f;	//押すと少し沈む
		AddQuad(k.x, dy + sink, k.x + k.w, dy + kWhiteH, Vector4(c.x, c.y, c.z, a));
	}
	//黒鍵
	for (int i = 0; i < n; i++)
	{
		const KeyRect& k = m_Keys[i];
		if (!k.block) continue;
		float dy, a; rise(i, dy, a);
		if (a <= 0.001f) continue;
		const Vector3 lc = k.lane >= 0 ? LaneColorOf(k.lane) : black;
		const bool down = MidiLanes::IsNoteDown(k.note);
		const Vector3 c = down ? lc * 0.95f : Lerp3(black, lc, 0.18f);
		AddQuad(k.x, dy + (down ? 2.0f : 0.0f), k.x + k.w, dy + kBlackH, Vector4(c.x, c.y, c.z, a));
	}
	//レーンの帯
	for (int l = 0; l < Layout::Count(); l++)
	{
		int lo, hi; MidiLanes::LaneRange(l, lo, hi);
		float x0 = 1e9f, x1 = -1e9f; int last = 0;
		for (int i = 0; i < n; i++)
		{
			const KeyRect& k = m_Keys[i];
			if (k.note < lo || k.note > hi) continue;
			x0 = std::min(x0, k.x); x1 = std::max(x1, k.x + k.w); last = i;
		}
		if (x0 > x1) continue;
		float dy, a; rise(last, dy, a);
		if (a <= 0.001f) continue;
		const bool down = MidiLanes::IsLaneDown(l);
		const Vector3 lc = LaneColorOf(l);
		const float h = down ? 9.0f : 6.0f;
		const Vector3 c = down ? Lerp3(lc, Vector3(1, 1, 1), 0.4f) : lc;
		AddQuad(x0 + 2.0f, dy - 8.0f - h, x1 - 2.0f, dy - 8.0f, Vector4(c.x, c.y, c.z, a));
	}
	if (m_Verts.empty()) return;

	const size_t quads = std::min(m_Verts.size() / 4, (size_t)m_MaxQuads);
	m_VB.Modify(m_Verts.data(), (unsigned int)(quads * 4));

	cam->SetCamera(1);	//2D（TextSprite・ScreenFade と同じ）
	Matrix world = Matrix::Identity;
	Renderer::SetWorldMatrix(&world);
	Renderer::SetBlendState(BS_ALPHABLEND);
	Renderer::SetDepthOverlayEnable(true);
	Renderer::SetCullMode(CULL_NONE);
	m_Shader.SetGPU();
	ID3D11DeviceContext* dc = Renderer::GetDeviceContext();
	m_VB.SetGPU();
	m_IB.SetGPU();
	dc->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
	dc->DrawIndexed((UINT)(quads * 6), 0, 0);
	Renderer::SetCullMode(CULL_BACK);
	Renderer::SetDepthOverlayEnable(false);
	Renderer::SetBlendState(BS_NONE);
	cam->SetCamera(0);
}

void MidiKeyboardIntro::Play()
{
	m_Start = std::chrono::steady_clock::now();
	m_Playing = true;
}

void MidiKeyboardIntro::Layout()
{
	m_Keys.clear();
	float x = 0.0f;
	for (int n = MidiLanes::LowestNote(); n <= MidiLanes::HighestNote(); n++)
	{
		KeyRect k;
		k.note = n;
		k.block = IsBlack(n);
		k.lane = MidiLanes::LaneOf(n);
		if (k.block) { k.x = x - kBlackW * 0.5f; k.w = kBlackW; }	//左隣の白鍵との間
		else { k.x = x; k.w = kWhiteW - kGap; x += kWhiteW; }
		m_Keys.push_back(k);
	}
	m_TotalW = x - kGap;
}

void MidiKeyboardIntro::AddQuad(float x0, float y0, float x1, float y1, const DirectX::SimpleMath::Vector4& color)
{
	if ((int)(m_Verts.size() / 4) >= m_MaxQuads) return;
	//並びの中のピクセル->画面のピクセル->2Dカメラ
	const float sw = (float)Application::GetWidth(), sh = (float)Application::GetHeight();
	const float X0 = m_OK + x0 * m_Scale - sw * 0.5f, X1 = m_OK + x1 * m_Scale - sw * 0.5f;
	const float Y0 = sh * 0.5f - (m_OY + y0 * m_Scale), Y1 = sh * 0.5f - (m_OY + y1 * m_Scale);
	const Vector3 p[4] = { { X0, Y0, 0.0f }, { X1, Y0, 0.0f }, { X0, Y1, 0.0f }, { X1, Y1, 0.0f } };
	for (int i = 0; i < 4; i++)
	{
		VERTEX_3D v;
		v.position = p[i];
		v.normal = Vector3(0.0f, 0.0f, -1.0f);
		v.color = Color(color.x, color.y, color.z, color.w);
		v.uv = Vector2(0.0f, 0.0f);
		m_Verts.push_back(v);
	}
}
