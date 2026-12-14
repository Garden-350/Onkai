#pragma once

//ゴッドレイ

#include <chrono>
#include <vector>
#include <SimpleMath.h>
#include "Object.h"
#include "Renderer.h"
#include "VertexBuffer.h"
#include "IndexBuffer.h"

class Kosenjou;
class SunBeams : public Object
{
public:
	void Init() override;
	void Update() override {};
	void Draw(Camera* cam) override;
	void Uninit() override {};

	void Setup(Kosenjou* kosenjou, const DirectX::SimpleMath::Vector3& center) { m_Kosenjou = kosenjou; m_Center = center; }
	void SetPower(float p) { m_Power = p; }	//全体の明るさ（0 で消える。Enter の時に強くするなど）
	void SetViewFrom(const DirectX::SimpleMath::Vector3& eye) { m_ViewFrom = eye; m_HasView = true; }

private:
	struct Beam { float side, up, along, width, power, seed; };	//真ん中からのずらし
	struct Mote { DirectX::SimpleMath::Vector3 pos, vel; float size, phase, speed; };
	DirectX::SimpleMath::Vector3 RayDir() const;
	void AddBeamQuad(const DirectX::SimpleMath::Vector3& a, const DirectX::SimpleMath::Vector3& b, const DirectX::SimpleMath::Vector3& camPos,
		float widthTop, float widthBottom, const DirectX::SimpleMath::Color& color);
	void AddDot(const DirectX::SimpleMath::Vector3& p, const DirectX::SimpleMath::Vector3& right, const DirectX::SimpleMath::Vector3& up,
		float size, const DirectX::SimpleMath::Color& color);
	float Rand();

	Kosenjou* m_Kosenjou = nullptr;
	DirectX::SimpleMath::Vector3 m_Center, m_ViewFrom;
	bool m_HasView = false;
	std::vector<Beam> m_Beams;
	std::vector<Mote> m_Motes;
	std::vector<VERTEX_3D> m_Verts;
	VertexBuffer<VERTEX_3D> m_VB;
	IndexBuffer m_IB;
	std::chrono::steady_clock::time_point m_Start, m_Last;
	float m_Power = 1.0f;
	unsigned int m_Seed = 24680u;
};

