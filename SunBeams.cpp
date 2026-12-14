#include "SunBeams.h"
#include "Kosenjou.h"
#include "Camera.h"
#include <algorithm>
#include <cmath>
#undef max
#undef min

using namespace DirectX::SimpleMath;

namespace
{
	//調整用
	constexpr bool  kUseSunDir = false;		//true：本当の太陽の向き（朝日の低い光）　false：ピアノのうしろの空の高い所から
	constexpr float kRayElev = 0.95f;		//光の来る高さ（ラジアン。0.95 ≒ 54°。大きいほど真上から）
	constexpr float kRayTurn = 0.45f;		//光の来る向き：ピアノの真うしろから横へずらす角度（0 で真うしろ。筋が少し斜めに見える）
	constexpr int   kBeamCount = 13;		//筋の本数
	constexpr float kLength = 2400.0f;		//筋の長さ（空の高い所からピアノまで）
	constexpr float kSpreadSide = 330.0f;	//筋をばらまく広さ（横）
	constexpr float kSpreadDepth = 220.0f;	//　　　　　　　　（奥行き）
	constexpr float kWidthMin = 22.0f, kWidthMax = 95.0f;	//筋の太さ（上の細い所）
	constexpr float kSpreadBottom = 2.2f;	//下の太さ ＝ 上の太さ * これ（下へいくほど広がる）
	constexpr float kPower = 0.32f;			//明るさ
	constexpr float kWhite = 0.55f;			//色：太陽の色にどれだけ白を混ぜるか（1 で真っ白）
	constexpr float kNearFade = 200.0f;		//カメラにこれより近い筋は、うすくする
	constexpr float kMinElev = -0.02f, kFullElev = 0.06f;	//太陽がこれより低い（夜）時は出さない

	//光るちり
	constexpr int   kMoteCount = 220;		//数
	constexpr float kMoteSizeMin = 1.6f, kMoteSizeMax = 1.6f;	//大きさ
	constexpr float kMotePower = 0.9f;		//明るさ
	constexpr float kMoteArea = 260.0f;		//ピアノのまわりのどこまでに舞うか（半径）
	constexpr float kMoteHeight = 320.0f;	//高さ
}

float SunBeams::Rand()
{
	m_Seed = m_Seed * 1664525u + 1013904223u;
	return (float)((m_Seed >> 8) & 0xFFFFFF) / 16777216.0f;
}

void SunBeams::Init()
{
	m_Start = m_Last = std::chrono::steady_clock::now();
	m_Beams.clear();
	for (int i = 0; i < kBeamCount; i++)
	{
		Beam b;
		//真ん中に多く、はしに少なく（2 つの乱数の平均）
		b.side = ((Rand() + Rand()) - 1.0f) * kSpreadSide;
		b.up = ((Rand() + Rand()) - 1.0f) * kSpreadDepth;
		b.width = kWidthMin + (kWidthMax - kWidthMin) * Rand() * Rand();	//細い筋を多めに
		b.power = 0.45f + 0.55f * Rand();
		b.seed = Rand();
		m_Beams.push_back(b);
	}
	m_Motes.clear();
	for (int i = 0; i < kMoteCount; i++)
	{
		Mote m;
		const float r = kMoteArea * std::sqrt(Rand()), a = Rand() * 6.283f;
		m.pos = Vector3(std::cos(a) * r, Rand() * kMoteHeight, std::sin(a) * r);	//m_Center からのずれ
		m.vel = Vector3((Rand() - 0.5f) * 8.0f, (Rand() - 0.3f) * 6.0f, (Rand() - 0.5f) * 8.0f);
		m.size = kMoteSizeMin + (kMoteSizeMax - kMoteSizeMin) * Rand();
		m.phase = Rand() * 6.283f;
		m.speed = 0.6f + Rand() * 1.6f;
		m_Motes.push_back(m);
	}

	const int quads = kBeamCount + kMoteCount;
	std::vector<VERTEX_3D> v((size_t)quads * 4);
	for (VERTEX_3D& x : v) { x.position = Vector3(0, 0, 0); x.normal = Vector3(0, 0, 1); x.color = Color(1, 1, 1, 1); x.uv = Vector2(0, 0); }
	m_VB.Create(v);	//書きかえられる頂点バッファ（毎フレーム Modify）
	std::vector<unsigned int> idx;
	for (unsigned int q = 0; q < (unsigned int)quads; q++)
	{
		const unsigned int b = q * 4;
		idx.insert(idx.end(), { b, b + 1, b + 2, b + 2, b + 1, b + 3 });
	}
	m_IB.Create(idx);
	m_Shader.Create("shader/unlitTextureVS.hlsl", "shader/sunBeamPS.hlsl");
	m_Shader.CreatePSConstantBuffer(sizeof(Vector4));	//x：時間　y：0 ＝ 筋、1 ＝ ちり（b6）
}

Vector3 SunBeams::RayDir() const
{
	if (kUseSunDir && m_Kosenjou)
	{
		Vector3 d = -m_Kosenjou->GetSunDir();
		d.y = std::min(d.y, -0.1f);
		d.Normalize();
		return d;
	}
	Vector3 toView = m_ViewFrom - m_Center;
	toView.y = 0.0f;
	if (toView.LengthSquared() < 1e-6f) toView = Vector3(0.0f, 0.0f, -1.0f);
	toView.Normalize();
	toView = Vector3::TransformNormal(toView, Matrix::CreateRotationY(kRayTurn));
	Vector3 d = toView * std::cos(kRayElev) - Vector3(0.0f, std::sin(kRayElev), 0.0f);
	d.Normalize();
	return d;
}

void SunBeams::AddBeamQuad(const Vector3& a, const Vector3& b, const Vector3& camPos, float widthTop, float widthBottom, const Color& color)
{
	//帯の軸（a → b）のまわりで、カメラの方を向ける
	Vector3 axis = b - a; axis.Normalize();
	Vector3 toCam = camPos - (a + b) * 0.5f;
	Vector3 side = axis.Cross(toCam);
	if (side.LengthSquared() < 1e-6f) side = axis.Cross(Vector3::UnitY);
	side.Normalize();
	//上（a）は細く、下（b）は広く。uv：x ＝ 横（−1〜1）、y ＝ 長さ（0 ＝ 空の側 → 1 ＝ ピアノの側）
	const Vector3 p[4] = { a - side * widthTop, a + side * widthTop, b - side * widthBottom, b + side * widthBottom };
	const Vector2 uv[4] = { { -1.0f, 0.0f }, { 1.0f, 0.0f }, { -1.0f, 1.0f }, { 1.0f, 1.0f } };
	for (int k = 0; k < 4; k++)
	{
		VERTEX_3D v;
		v.position = p[k];
		v.normal = Vector3(0.0f, 0.0f, 1.0f);
		v.color = color;	//a に筋ごとの乱数が入っている
		v.uv = uv[k];
		m_Verts.push_back(v);
	}
}

void SunBeams::AddDot(const Vector3& p, const Vector3& right, const Vector3& up, float size, const Color& color)
{
	const Vector3 c[4] = { p - right * size + up * size, p + right * size + up * size, p - right * size - up * size, p + right * size - up * size };
	const Vector2 uv[4] = { { -1.0f, -1.0f }, { 1.0f, -1.0f }, { -1.0f, 1.0f }, { 1.0f, 1.0f } };
	for (int k = 0; k < 4; k++)
	{
		VERTEX_3D v;
		v.position = c[k];
		v.normal = Vector3(0.0f, 0.0f, 1.0f);
		v.color = color;
		v.uv = uv[k];
		m_Verts.push_back(v);
	}
}

void SunBeams::Draw(Camera* cam)
{
	if (!m_Kosenjou || m_Power <= 0.001f) return;
	const auto now = std::chrono::steady_clock::now();
	const float dt = std::clamp(std::chrono::duration<float>(now - m_Last).count(), 0.0f, 0.05f);
	m_Last = now;
	const float time = std::chrono::duration<float>(now - m_Start).count();
	if (!m_HasView) { m_ViewFrom = cam->GetPosition(); m_HasView = true; }

	//夜は出さない（太陽の高さ）
	Vector3 toSun = m_Kosenjou->GetSunDir();
	if (toSun.LengthSquared() < 1e-6f) return;
	toSun.Normalize();
	const float k = std::clamp((toSun.y - kMinElev) / (kFullElev - kMinElev), 0.0f, 1.0f);
	if (k <= 0.001f) return;

	const Vector3 dir = RayDir();
	Vector3 sideAxis = dir.Cross(Vector3::UnitY);
	if (sideAxis.LengthSquared() < 1e-6f) sideAxis = Vector3::UnitX;
	sideAxis.Normalize();
	Vector3 depthAxis = sideAxis.Cross(dir); depthAxis.Normalize();

	//色：太陽のまわりの色に白を混ぜる
	const Vector3 glow = m_Kosenjou->GetSunGlow();
	const Vector3 base = Vector3(1.0f, 0.96f, 0.86f) * kWhite + glow * (1.0f - kWhite);
	const Vector3 camPos = cam->GetPosition();

	m_Verts.clear();
	//---- 筋 ----
	for (const Beam& b : m_Beams)
	{
		const Vector3 foot = m_Center + sideAxis * b.side + depthAxis * b.up;	//ピアノのあたりの、筋の下のはし
		const Vector3 top = foot - dir * kLength;								//空の高い所
		const Vector3 bottom = foot + dir * 60.0f;								//少しだけ地面へ
		//カメラに近い筋はうすく（軸とカメラの距離）
		const float t = std::clamp((camPos - top).Dot(dir), 0.0f, kLength);
		const float distToAxis = (camPos - (top + dir * t)).Length();
		const float nearK = std::clamp((distToAxis - b.width * kSpreadBottom) / kNearFade, 0.0f, 1.0f);
		const float power = kPower * m_Power * k * b.power * nearK;
		if (power <= 0.0005f) continue;
		const Vector3 c = base * power;
		AddBeamQuad(top, bottom, camPos, b.width, b.width * kSpreadBottom, Color(c.x, c.y, c.z, b.seed));	//a に筋ごとの乱数
	}
	const size_t beamQuads = m_Verts.size() / 4;

	//---- 光るちり：ふわふわ漂って、ときどききらっと光る ----
	const Matrix& view = cam->GetViewMatrix();
	const Vector3 right(view._11, view._21, view._31), up(view._12, view._22, view._32);
	for (Mote& m : m_Motes)
	{
		m.pos += (m.vel + Vector3(std::sin(time * 0.5f + m.phase) * 6.0f, 0.0f, std::cos(time * 0.4f + m.phase) * 6.0f)) * dt;
		//範囲の外へ出たら反対側から
		if (m.pos.y > kMoteHeight) m.pos.y -= kMoteHeight;
		if (m.pos.y < 0.0f) m.pos.y += kMoteHeight;
		Vector2 h(m.pos.x, m.pos.z);
		if (h.Length() > kMoteArea) { m.pos.x = -m.pos.x * 0.95f; m.pos.z = -m.pos.z * 0.95f; }

		const float twinkle = 0.35f + 0.65f * std::pow(0.5f + 0.5f * std::sin(time * m.speed + m.phase), 3.0f);
		const float fadeY = std::min(1.0f, m.pos.y / 40.0f) * std::min(1.0f, (kMoteHeight - m.pos.y) / 60.0f);	//上と下のはしはうすく
		const float a = kMotePower * m_Power * k * twinkle * fadeY;
		if (a <= 0.003f) continue;
		AddDot(m_Center + m.pos, right, up, m.size, Color(base.x, base.y, base.z, a));
	}
	if (m_Verts.empty()) return;
	const size_t quads = m_Verts.size() / 4;
	m_VB.Modify(m_Verts.data(), quads * 4);

	cam->SetCamera(0);
	Matrix world = Matrix::Identity;
	Renderer::SetWorldMatrix(&world);
	m_Shader.SetGPU();
	Renderer::SetBlendState(BS_ADDITIVE);
	Renderer::SetDepthEnable(false);	//比べるだけで書かない（ピアノや城の前後がちゃんと分かる）
	Renderer::SetCullMode(CULL_NONE);
	ID3D11DeviceContext* dc = Renderer::GetDeviceContext();
	dc->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
	m_VB.SetGPU();
	m_IB.SetGPU();
	if (beamQuads > 0)
	{
		const Vector4 params(time, 0.0f, 0.0f, 0.0f);	//筋
		m_Shader.UpdatePSConstantBuffer(&params, sizeof(params));
		dc->DrawIndexed((UINT)(beamQuads * 6), 0, 0);
	}
	if (quads > beamQuads)
	{
		const Vector4 params(time, 1.0f, 0.0f, 0.0f);	//ちり
		m_Shader.UpdatePSConstantBuffer(&params, sizeof(params));
		dc->DrawIndexed((UINT)((quads - beamQuads) * 6), (UINT)(beamQuads * 6), 0);
	}
	Renderer::SetDepthEnable(true);
	Renderer::SetBlendState(BS_NONE);
	Renderer::SetCullMode(CULL_BACK);
}