#include "PetalStorm.h"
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
	constexpr int   kMaxPetals = 1600;		//いちどに出せる花びらの数
	constexpr float kFieldRate = 700.0f;	//花畑から 1 秒に出る数（いちばん強い時）
	constexpr float kFieldRamp = 0.9f;		//その強さになるまでの秒
	constexpr float kFieldDistMin = 120.0f, kFieldDistMax = 1300.0f;	//花畑のどこから出るか（カメラからの距離）
	constexpr float kFieldAngle = 0.75f;	//（カメラの向きから左右に何ラジアン）
	constexpr float kLensStart = 0.55f;		//カメラのすぐ前を横切る花びらが出始める秒
	constexpr float kLensRate = 520.0f;		//1 秒に出る数
	constexpr float kSizeMin = 3.5f, kSizeMax = 7.0f;		//花畑の花びらの大きさ（半分の幅）
	constexpr float kLensSizeMin = 7.0f, kLensSizeMax = 16.0f;	//カメラの前の花びら
	constexpr float kWindSpeed = 520.0f;	//風の速さ（いちばん強い時。1 秒に進むユニット）
	constexpr float kWindRamp = 0.7f;		//風が強くなるまでの秒
	constexpr float kLift = 0.75f;			//風の上向きの強さ（0 で横だけ、1 で斜め上）
	constexpr float kDrag = 2.2f;			//風に乗るまでの早さ（大きいほどすぐ風と同じ速さになる）
	constexpr float kSwirl = 140.0f;		//くるくる渦を巻く強さ
	constexpr float kLife = 3.5f;			//花びらが消えるまでの秒
	//花の色
	const Vector3 kColors[] =
	{
		{ 1.00f, 0.78f, 0.86f }, { 1.00f, 0.90f, 0.93f }, { 0.98f, 0.96f, 0.98f },
		{ 1.00f, 0.86f, 0.62f }, { 0.86f, 0.78f, 1.00f }, { 1.00f, 0.66f, 0.72f },
	};
	float Smooth(float v) { v = std::clamp(v, 0.0f, 1.0f); return v * v * (3.0f - 2.0f * v); }
}

float PetalStorm::Rand()
{
	m_Seed = m_Seed * 1664525u + 1013904223u;
	return (float)((m_Seed >> 8) & 0xFFFFFF) / 16777216.0f;
}

void PetalStorm::Init()
{
	std::vector<VERTEX_3D> v((size_t)kMaxPetals * 4);
	for (VERTEX_3D& x : v) { x.position = Vector3(0, 0, 0); x.normal = Vector3(0, 0, 1); x.color = Color(1, 1, 1, 1); x.uv = Vector2(0, 0); }
	m_VB.Create(v);	//書きかえられる頂点バッファ（毎フレーム Modify）
	std::vector<unsigned int> idx;
	idx.reserve((size_t)kMaxPetals * 6);
	for (unsigned int q = 0; q < (unsigned int)kMaxPetals; q++)
	{
		const unsigned int b = q * 4;
		idx.insert(idx.end(), { b, b + 1, b + 2, b + 2, b + 1, b + 3 });
	}
	m_IB.Create(idx);
	m_Shader.Create("shader/unlitTextureVS.hlsl", "shader/petalPS.hlsl");
	m_Petals.reserve(kMaxPetals);
}

void PetalStorm::Start()
{
	m_Start = m_Last = std::chrono::steady_clock::now();
	m_Active = true;
	m_Petals.clear();
	m_FieldCarry = m_LensCarry = 0.0f;
}

float PetalStorm::Elapsed() const
{
	if (!m_Active) return 0.0f;
	return std::chrono::duration<float>(std::chrono::steady_clock::now() - m_Start).count();
}

float PetalStorm::Strength() const { return m_Active ? Smooth(Elapsed() / kWindRamp) : 0.0f; }

void PetalStorm::Spawn(const Vector3& camPos, const Vector3& fwd, const Vector3& right, const Vector3& up, bool nearLens)
{
	if ((int)m_Petals.size() >= kMaxPetals) return;
	Petal p;
	if (!nearLens)
	{
		//花畑：カメラの前の扇形のどこかの地面から
		Vector3 flat(fwd.x, 0.0f, fwd.z);
		if (flat.LengthSquared() < 1e-6f) flat = Vector3(0, 0, 1);
		flat.Normalize();
		const float ang = (Rand() * 2.0f - 1.0f) * kFieldAngle;
		const float dist = kFieldDistMin + (kFieldDistMax - kFieldDistMin) * Rand();
		const Vector3 d = Vector3::TransformNormal(flat, Matrix::CreateRotationY(ang));
		p.pos = camPos + d * dist;
		p.pos.y = Kosenjou::GroundHeight(p.pos.x, p.pos.z) + 4.0f + Rand() * 20.0f;
		p.vel = Vector3(0.0f, 60.0f + 120.0f * Rand(), 0.0f);	//ふわっと浮く
		p.size = kSizeMin + (kSizeMax - kSizeMin) * Rand();
	}
	else
	{
		//カメラのすぐ前：画面の左はしの外から出て、右へ横切る（風と同じ向き）
		const float dist = 35.0f + 220.0f * Rand();
		p.pos = camPos + fwd * dist - right * dist * (0.9f + 0.5f * Rand()) + up * dist * (Rand() * 1.2f - 0.6f);
		p.vel = right * kWindSpeed * (0.8f + 0.6f * Rand()) + up * 60.0f * (Rand() - 0.3f);
		p.size = kLensSizeMin + (kLensSizeMax - kLensSizeMin) * Rand();
	}
	p.color = kColors[(int)(Rand() * 5.999f)];
	p.rot = Rand() * 6.283f;
	p.rotSpeed = (Rand() * 2.0f - 1.0f) * 5.0f;
	p.flip = Rand() * 6.283f;
	p.flipSpeed = 3.0f + Rand() * 6.0f;
	p.age = 0.0f;
	p.swirl = Rand() * 6.283f;
	m_Petals.push_back(p);
}

void PetalStorm::Draw(Camera* cam)
{
	if (!m_Active) return;
	const auto now = std::chrono::steady_clock::now();
	float dt = std::chrono::duration<float>(now - m_Last).count();
	m_Last = now;
	dt = std::clamp(dt, 0.0f, 0.05f);
	const float t = Elapsed();

	//カメラの向き（ビュー行列の列 ＝ 右・上・前）
	const Matrix& view = cam->GetViewMatrix();
	Vector3 right(view._11, view._21, view._31), up(view._12, view._22, view._32), fwd(view._13, view._23, view._33);
	const Vector3 camPos = cam->GetPosition();

	//風：画面の左から右へ、少し上へ、少し手前へ（カメラに向かってくる）
	Vector3 wind = right * 1.0f + Vector3(0.0f, kLift, 0.0f) - fwd * 0.35f;
	wind.Normalize();
	wind *= kWindSpeed * Smooth(t / kWindRamp);

	//出す
	m_FieldCarry += kFieldRate * Smooth(t / kFieldRamp) * dt;
	while (m_FieldCarry >= 1.0f) { Spawn(camPos, fwd, right, up, false); m_FieldCarry -= 1.0f; }
	if (t > kLensStart)
	{
		m_LensCarry += kLensRate * Smooth((t - kLensStart) / 0.5f) * dt;
		while (m_LensCarry >= 1.0f) { Spawn(camPos, fwd, right, up, true); m_LensCarry -= 1.0f; }
	}

	//動かす：風に乗る・渦を巻く・少しだけ落ちる
	const float follow = 1.0f - std::exp(-dt * kDrag);
	for (Petal& p : m_Petals)
	{
		p.age += dt;
		const Vector3 swirl = (right * std::sin(p.age * 2.3f + p.swirl) + up * std::cos(p.age * 1.7f + p.swirl)) * kSwirl;
		p.vel += (wind + swirl - p.vel) * follow;
		p.vel.y -= 25.0f * dt;
		p.pos += p.vel * dt;
		p.rot += p.rotSpeed * dt;
		p.flip += p.flipSpeed * dt;
	}
	m_Petals.erase(std::remove_if(m_Petals.begin(), m_Petals.end(), [](const Petal& p) { return p.age > kLife; }), m_Petals.end());
	if (m_Petals.empty()) return;

	//奥から順に描く（半透明の重なりがきれいに見えるように）
	std::sort(m_Petals.begin(), m_Petals.end(), [&](const Petal& a, const Petal& b)
		{ return (a.pos - camPos).LengthSquared() > (b.pos - camPos).LengthSquared(); });

	m_Verts.clear();
	for (const Petal& p : m_Petals)
	{
		const float fade = std::min(1.0f, p.age / 0.25f) * std::min(1.0f, (kLife - p.age) / 0.6f);	//ふわっと出て、ふわっと消える
		const float c = std::cos(p.rot), s = std::sin(p.rot);
		const float flip = std::max(0.2f, std::fabs(std::cos(p.flip)));	//ひらひら裏返る（横の幅が変わる）
		const float back = std::cos(p.flip) < 0.0f ? 0.82f : 1.0f;			//裏は少し暗い
		const Vector3 ax = (right * c + up * s) * (p.size * flip);
		const Vector3 ay = (up * c - right * s) * (p.size * 1.25f);
		const Vector3 corner[4] = { p.pos - ax - ay, p.pos + ax - ay, p.pos - ax + ay, p.pos + ax + ay };
		const Vector2 uv[4] = { { -1.0f, -1.0f }, { 1.0f, -1.0f }, { -1.0f, 1.0f }, { 1.0f, 1.0f } };
		for (int k = 0; k < 4; k++)
		{
			VERTEX_3D v;
			v.position = corner[k];
			v.normal = Vector3(0.0f, 0.0f, 1.0f);
			v.color = Color(p.color.x * back, p.color.y * back, p.color.z * back, fade);
			v.uv = uv[k];
			m_Verts.push_back(v);
		}
	}
	const size_t quads = std::min(m_Verts.size() / 4, (size_t)kMaxPetals);
	m_VB.Modify(m_Verts.data(), quads * 4);

	cam->SetCamera(0);
	Matrix world = Matrix::Identity;
	Renderer::SetWorldMatrix(&world);
	m_Shader.SetGPU();
	Renderer::SetBlendState(BS_ALPHABLEND);
	Renderer::SetDepthEnable(false);	//比べるだけで書かない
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