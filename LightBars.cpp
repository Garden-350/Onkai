#include "LightBars.h"
#include "Camera.h"
#include <algorithm>
#include <cmath>
#undef max
#undef min

using namespace DirectX::SimpleMath;

namespace
{
	//調整用
	constexpr float kRiseSpeed = 1.4f;	//光が伸びたり流れたりする速さ
	constexpr float kStarHeight = 6.0f;	//離した柱の上の端がこの高さを超えたら星を残す
	constexpr float kGoneHeight = 9.0f;	//柱の下の端がこの高さを超えたら消す
	constexpr float kMaxHeight = 12.0f;	//押し続けてもここより上には出さない
	constexpr float kWidthMin = 0.006f, kWidthMax = 0.012f;	//柱の太さ
	constexpr float kGlowScale = 8.0f;	//板の幅　＝　太さ　＊　これ
	constexpr float kLightPower = 1.5f;	//まわりを照らす強さ
	constexpr float kLightRadius = 3.5f;	//まわりを照らす距離
	constexpr int kMaxBars = 64;
	constexpr int kMaxSparks = 600;
	constexpr int kMaxQuads = kMaxBars * 2 + kMaxSparks + 16;
}

void LightBars::GetLights(std::vector<Light>& out, int maxCount) const
{
	out.clear();
	const float t = Now();
	//新しい物ほど明るい（押している物を優先）
	for (int i = (int)m_Bars.size() - 1; i >= 0 && (int)out.size() < maxCount; i--)
	{
		const Bar& b = m_Bars[i];
		float k = 1.0f;
		if (b.tOff >= 0.0f) k = std::exp(-(t - b.tOff) * 3.0f);	//離すと根元の光はすぐ弱まる
		if (k < 0.05f) continue;
		Light l;
		l.pos = b.base + Vector3(0.0f, 0.35f * m_Meter, 0.0f);
		l.color = b.color * (kLightPower * b.bright * k);
		l.radius = kLightRadius * m_Meter;
		out.push_back(l);
	}
}

Vector3 LightBars::NoteColor(int note)
{
	//5度ずつ色相を回す
	const float h = (float)((note % 12) * 7 % 12) / 12.0f;
	auto ch = [h](float off)
		{
			float t = std::fabs(std::fmod(h * 6.0f + off, 6.0f) - 3.0f) - 1.0f;
			return std::clamp(t, 0.0f, 1.0f);
		};
	Vector3 c(ch(0.0f), ch(4.0f), ch(2.0f));
	return c * 0.75f + Vector3(0.25f, 0.25f, 0.25f);	//少し白に寄せる
}

float LightBars::Now() const
{
	return std::chrono::duration<float>(std::chrono::steady_clock::now() - m_Start).count();
}

float LightBars::Rand()
{
	m_Seed = m_Seed * 1664525u + 1013904223u;
	return (float)((m_Seed >> 8) & 0xFFFFFF) / 16777216.0f;
}

void LightBars::AddQuad(const Vector3& c0, const Vector3& c1, const Vector3& side, const Vector3& color, float kind)
{
	const Vector3 p[4] = { c0 - side, c0 + side, c1 + side, c1 - side };
	const Vector2 uv[4] = { { -1.0f, 0.0f }, { 1.0f, 0.0f }, { 1.0f, 1.0f }, { -1.0f, 1.0f } };
	for (int k = 0; k < 4; k++)
	{
		VERTEX_3D v;
		v.position = p[k];
		v.normal = Vector3(kind, 0.0f, 0.0f);
		v.color = Color(color.x, color.y, color.z, 1.0f);
		v.uv = uv[k];
		m_Verts.push_back(v);
	}
}

void LightBars::AddSprite(const Vector3& c, float radius, const Vector3& right, const Vector3& up, const Vector3& color, float twinkleSeed)
{
	const Vector3 p[4] = { c - right * radius - up * radius, c + right * radius - up * radius, c + right * radius + up * radius, c - right * radius + up * radius };
	const Vector2 uv[4] = { { -1.0f, -1.0f }, { 1.0f, -1.0f }, { 1.0f, 1.0f }, { -1.0f, 1.0f } };
	for (int k = 0; k < 4; k++)
	{
		VERTEX_3D v;
		v.position = p[k];
		v.normal = Vector3(1.0f, twinkleSeed, 0.0f);
		v.color = Color(color.x, color.y, color.z, 1.0f);
		v.uv = uv[k];
		m_Verts.push_back(v);
	}
}

void LightBars::Init()
{
	m_Start = std::chrono::steady_clock::now();
	m_Shader.Create("shader/lightBarVS.hlsl", "shader/lightBarPS.hlsl");
	m_Verts.resize(kMaxQuads * 4);
	m_VB.Create(m_Verts);	//書きかえられる頂点バッファ（毎フレーム Modify）
	std::vector<unsigned int> idx;
	idx.reserve(kMaxQuads * 6);
	for (unsigned int q = 0; q < (unsigned int)kMaxQuads; q++)
	{
		unsigned int b = q * 4;
		idx.insert(idx.end(), { b, b + 1, b + 2, b, b + 2, b + 3 });
	}
	m_IB.Create(idx);
	m_Verts.clear();
}

void LightBars::Update()
{
	const float t = Now();
	const float m = m_Meter;
	for (Bar& b : m_Bars)
	{
		const float top = std::min((t - b.tOn) * kRiseSpeed, kMaxHeight);
		//押している間：上のはしから小さな光の粒がこぼれる
		if (b.tOff < 0.0f && t >= b.nextSpark && (int)m_Sparks.size() < kMaxSparks)
		{
			Spark s;
			s.pos = b.base + Vector3((Rand() - 0.5f) * 0.10f, top + Rand() * 0.3f, (Rand() - 0.5f) * 0.10f) * m;
			s.color = b.color;
			s.t0 = t; s.life = 2.0f + Rand() * 2.0f; s.size = 0.025f + Rand() * 0.02f; s.seed = Rand() * 100.0f;
			m_Sparks.push_back(s);
			b.nextSpark = t + 0.12f;
		}
		//離した柱が高くなったら、星を残す
		if (b.tOff >= 0.0f && !b.starred && top > kStarHeight)
		{
			b.starred = true;
			for (int k = 0; k < 6 && (int)m_Sparks.size() < kMaxSparks; k++)
			{
				Spark s;
				s.pos = b.base + Vector3((Rand() - 0.5f) * 0.6f, top + Rand() * 1.5f, (Rand() - 0.5f) * 0.6f) * m;
				s.color = b.color * 0.6f + Vector3(0.4f, 0.4f, 0.4f);
				s.t0 = t; s.life = 6.0f + Rand() * 3.0f; s.size = 0.04f + Rand() * 0.04f; s.seed = Rand() * 100.0f;
				m_Sparks.push_back(s);
			}
		}
	}
	//消す
	m_Bars.erase(std::remove_if(m_Bars.begin(), m_Bars.end(), [&](const Bar& b)
		{
			if (b.tOff < 0.0f) return false;
			return (t - b.tOff) * kRiseSpeed > kGoneHeight;
		}), m_Bars.end());
	m_Sparks.erase(std::remove_if(m_Sparks.begin(), m_Sparks.end(), [&](const Spark& s) { return t - s.t0 > s.life; }), m_Sparks.end());
}

void LightBars::Draw(Camera* cam)
{
	if (m_Bars.empty() && m_Sparks.empty()) return;
	const float t = Now();
	const float m = m_Meter;
	const Vector3 camPos = cam->GetPosition();
	m_Verts.clear();

	for (const Bar& b : m_Bars)
	{
		const float top = std::min((t - b.tOn) * kRiseSpeed, kMaxHeight);
		const float bottom = (b.tOff < 0.0f) ? 0.0f : (t - b.tOff) * kRiseSpeed;
		if (top - bottom < 0.001f) continue;
		const Vector3 c0 = b.base + Vector3(0.0f, bottom * m, 0.0f);
		const Vector3 c1 = b.base + Vector3(0.0f, top * m, 0.0f);
		//カメラの方を向いた帯（縦の軸のまわりで回す）
		Vector3 toCam = camPos - (c0 + c1) * 0.5f;
		Vector3 side = Vector3::UnitY.Cross(toCam);
		side.Normalize();
		side *= b.width * kGlowScale * m * 0.5f;
		//上ほど暗く・高く流れるほど暗く
		const float fade = std::exp(-bottom / 5.0f);
		AddQuad(c0, c1, side, b.color * (b.bright * fade), 0.0f);
		//押している間は、鍵盤の上に丸い光
		if (b.tOff < 0.0f || t - b.tOff < 0.3f)
		{
			Vector3 right = side; right.Normalize();
			Vector3 dir = toCam; dir.Normalize();
			Vector3 up = dir.Cross(right);
			const float k = (b.tOff < 0.0f) ? 1.0f : 1.0f - (t - b.tOff) / 0.3f;
			AddSprite(b.base, 0.06f * m, right, up, b.color * (1.2f * k), -1.0f);
		}
	}
	for (const Spark& s : m_Sparks)
	{
		const float age = t - s.t0;
		const float life01 = age / s.life;
		const float a = std::sin(std::min(1.0f, life01) * 3.14159f);	//ふわっと出て、ふわっと消える
		const Vector3 pos = s.pos + Vector3(0.0f, age * 0.15f * m, 0.0f);	//ゆっくり上へ
		Vector3 toCam = camPos - pos; toCam.Normalize();
		Vector3 right = Vector3::UnitY.Cross(toCam); right.Normalize();
		Vector3 up = toCam.Cross(right);
		AddSprite(pos, s.size * m, right, up, s.color * a, s.seed);
	}
	if (m_Verts.empty()) return;
	const size_t quads = std::min(m_Verts.size() / 4, (size_t)kMaxQuads);
	m_VB.Modify(m_Verts.data(), quads * 4);

	cam->SetCamera(0);
	Matrix world = Matrix::Identity;
	Renderer::SetWorldMatrix(&world);
	m_Shader.SetGPU();
	Renderer::SetBlendState(BS_ADDITIVE);
	Renderer::SetDepthEnable(false);
	Renderer::SetCullMode(CULL_NONE);
	ID3D11DeviceContext* dc = Renderer::GetDeviceContext();
	dc->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
	m_VB.SetGPU();
	m_IB.SetGPU();
	dc->DrawIndexed((UINT)(quads * 6), 0, 0);
	Renderer::SetDepthEnable(true);
	Renderer::SetBlendState(BS_NONE);
	Renderer::SetCullMode(CULL_BACK);
}

void LightBars::Uninit()
{
	m_Bars.clear();
	m_Sparks.clear();
}

void LightBars::NoteOn(int note, float velocity01, const Vector3& base)
{
	//同じ音がまだ押されたままなら、先に離す
	NoteOff(note);
	if ((int)m_Bars.size() >= kMaxBars) m_Bars.erase(m_Bars.begin());	//古い物から消す
	Bar b;
	b.note = note;
	b.base = base;
	b.color = NoteColor(note);
	const float v = std::clamp(velocity01, 0.0f, 1.0f);
	b.width = kWidthMin + (kWidthMax - kWidthMin) * v;
	b.bright = 0.9f + 0.7f * v;
	b.tOn = Now();
	b.nextSpark = b.tOn;
	m_Bars.push_back(b);
}

void LightBars::NoteOff(int note)
{
	const float t = Now();
	for (Bar& b : m_Bars) if (b.note == note && b.tOff < 0.0f) b.tOff = t;
}

void LightBars::AllOff()
{
	const float t = Now();
	for (Bar& b : m_Bars) if (b.tOff < 0.0f) b.tOff = t;
}


