#include "Layout.h"
#include "LaneStrips.h"
#include "ProcMesh.h"
#include "Renderer.h"
#include <algorithm>
#include <cmath>
#undef max
#undef min

using namespace DirectX::SimpleMath;
using namespace LaneShow;

void LaneStrips::Init()
{
	m_Shader.Create("shader/laneStripVS.hlsl", "shader/laneStripPS.hlsl");

	//x = -0.5〜0.5、y = 0〜1 の四角（uv は左下 (0,0) -> 右上 (1,1)）
	ProcMesh mesh;
	const Vector3 n(0.0f, 0.0f, -1.0f);
	const Color c(1.0f, 1.0f, 1.0f, 1.0f);
	unsigned int v0 = mesh.AddVertex(Vector3(-0.5f, 0.0f, 0.0f), n, c, Vector2(0.0f, 0.0f));
	unsigned int v1 = mesh.AddVertex(Vector3(0.5f, 0.0f, 0.0f), n, c, Vector2(1.0f, 0.0f));
	unsigned int v2 = mesh.AddVertex(Vector3(0.5f, 1.0f, 0.0f), n, c, Vector2(1.0f, 1.0f));
	unsigned int v3 = mesh.AddVertex(Vector3(-0.5f, 1.0f, 0.0f), n, c, Vector2(0.0f, 1.0f));
	mesh.AddQuadIdx(v0, v1, v2, v3);
	mesh.Build(m_VB, m_IB);
	m_Count = (unsigned int)mesh.indices.size();
	m_Laser.Init();	//レーザー
	m_Ready = true;
}

void LaneStrips::Uninit()
{
	m_Ready = false;
}

Vector3 LaneStrips::SideOf(const Vector3& at, const Vector3& axis, const Vector3& camPos) const
{
	Vector3 toCam = camPos - at;
	toCam.Normalize();
	Vector3 side = axis.Cross(toCam);
	if (side.LengthSquared() < 1e-6f) side = Vector3::UnitX;
	side.Normalize();
	return side;
}

void LaneStrips::Quad(const Vector3& origin, const Vector3& xAxis, const Vector3& yAxis, const Vector3& color, float alpha, int mode)
{
	if (alpha <= 0.003f) return;
	Vector3 zAxis = xAxis.Cross(yAxis);
	if (zAxis.LengthSquared() > 1e-8f) zAxis.Normalize(); else zAxis = Vector3::UnitZ;
	Matrix world(xAxis, yAxis, zAxis);	//行ごとに x・y・z の軸
	world.Translation(origin);
	Renderer::SetWorldMatrix(&world);

	MATERIAL mat = {};
	mat.Diffuse = Color(color.x, color.y, color.z, alpha);
	mat.Specular = Color((float)mode, 0.0f, 0.0f, 0.0f);
	Renderer::SetMaterial(mat);
	Renderer::GetDeviceContext()->DrawIndexed(m_Count, 0, 0);
}

void LaneStrips::Strip(const Vector3& judge, const Vector3& vec, const Vector3& side, const Vector3& color, float alpha)
{
	Quad(judge, side * 2.0f, vec, color, alpha, 0);
}

void LaneStrips::Draw(const std::vector<Lane>& lanes, const LaneShowFrame& f)
{
	if (!m_Ready || lanes.empty()) return;
	const float now = f.musicTime;

	m_Shader.SetGPU();
	Renderer::BindMaterialBuffer();
	Renderer::SetBlendState(BS_ADDITIVE);
	Renderer::SetDepthEnable(false);
	Renderer::SetCullMode(CULL_NONE);
	ID3D11DeviceContext* dc = Renderer::GetDeviceContext();
	dc->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
	m_VB.SetGPU();
	m_IB.SetGPU();

	//増やしたレーン：帯と判定円（元のレーンは JudgeLineGuide が描く）
	for (const Lane& l : lanes)
	{
		if (l.key < 0 || l.key >= Layout::Count() || !l.IsCopy()) continue;
		State s = Evaluate(l, now);
		if (!s.alive || s.alpha <= 0.01f) continue;
		if (s.curtainDone && f.isTop && f.isTop(l.key)) s.len = 0.0f;	//幕が開いた後に奥に変更するまでは出さない
		Vector3 color = f.color ? f.color(l.key) : Vector3(1, 1, 1);
		Vector3 judge = f.baseJudge(l.key) + Vector3(s.x, s.y, 0.0f);
		Vector3 full = RotZ(f.trackOffset(l.key), s.rot);
		Vector3 axis = full; axis.Normalize();
		Vector3 side = SideOf(judge, axis, f.camPos) * (kBaseWidth * s.width * 0.5f);

		if (s.len > 0.001f) Strip(judge, full * s.len, side, color, 0.55f * s.alpha);
		Vector3 toCam = f.camPos - judge; toCam.Normalize();
		Vector3 right = Vector3::UnitY.Cross(toCam); right.Normalize();
		Vector3 up = toCam.Cross(right);
		float r = kBaseWidth * 0.55f * s.width;
		Quad(judge - up * r, right * (2.0f * r), up * (2.0f * r), color, s.alpha, 1);
	}

	//レーザーで焼き切る：t 秒のレーンの形を渡して、作って描く
	LaserInput in;
	in.now = now;
	in.camPos = f.camPos;
	in.color = f.color;
	in.beats = f.beats;
	in.beamColor = beamColor;
	in.geoAt = [&](const Lane& l, float t)
		{
			LaserCut::LaneGeo g;
			State s = Evaluate(l, t);
			Vector3 base = f.baseJudgeAt ? f.baseJudgeAt(l.key, t) : f.baseJudge(l.key);
			Vector3 off = f.trackOffsetAt ? f.trackOffsetAt(l.key, t) : f.trackOffset(l.key);
			g.judge = base + Vector3(s.x, s.y, 0.0f);
			g.full = RotZ(off, s.rot);
			g.toCam = f.camPos - g.judge; g.toCam.Normalize();
			g.camPos = f.camPos;
			Vector3 axis = g.full; axis.Normalize();
			if (!l.IsCopy() && f.halfWidthAt) g.half = f.halfWidthAt(l.key, t);	//元からのレーン：拍の線と同じ幅
			else g.half = SideOf(g.judge, axis, f.camPos) * (kBaseWidth * s.width * 0.5f);
			g.ok = true;
			return g;
		};
	m_LaserMesh.Build(lanes, in);
	m_Laser.Draw(m_LaserMesh, now, beamColor);

	//元に戻す（ループの外で 1 回）
	Renderer::SetDepthEnable(true);
	Renderer::SetBlendState(BS_NONE);
	Renderer::SetCullMode(CULL_BACK);
}

void LaneStrips::MakeMirrors(const std::vector<Lane>& lanes, const LaneShowFrame& f, std::vector<LaneMirror>& out) const
{
	out.clear();
	const float now = f.musicTime;
	State mainState[Layout::kMaxLanes];
	for (const Lane& l : lanes) if (!l.IsCopy() && l.key >= 0 && l.key < Layout::Count()) mainState[l.key] = Evaluate(l, now);

	for (const Lane& l : lanes)
	{
		if (!l.IsCopy() || l.key < 0 || l.key >= Layout::Count()) continue;
		State s = Evaluate(l, now);
		if (!s.alive || s.alpha < 0.05f) continue;
		const State& m = mainState[l.key];
		Vector3 base = f.baseJudge(l.key);
		LaneMirror mr;
		mr.key = l.key;
		mr.fromJudge = base + Vector3(m.x, m.y, 0.0f);
		mr.toJudge = base + Vector3(s.x, s.y, 0.0f);
		mr.rotDelta = s.rot - m.rot;
		mr.clip = s.noteClip;
		out.push_back(mr);
	}
}