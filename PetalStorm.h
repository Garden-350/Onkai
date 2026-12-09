#pragma once

//トランジション

#include <chrono>
#include <vector>
#include <SimpleMath.h>
#include "Object.h"
#include "Renderer.h"
#include "VertexBuffer.h"
#include "IndexBuffer.h"

class PetalStorm : public Object
{
public:
	void Init() override;
	void Update() override {};
	void Draw(Camera* cam) override;
	void Uninit() override {};

	void Start();
	bool IsActive() const { return m_Active; }
	float Elapsed() const;					//始めてからの秒
	float Strength() const;					//今の強さ 0〜1（花の風を強くするなどに使う）

private:
	struct Petal
	{
		DirectX::SimpleMath::Vector3 pos, vel;
		DirectX::SimpleMath::Vector3 color;
		float size, rot, rotSpeed, flip, flipSpeed, age, swirl;
	};
	void Spawn(const DirectX::SimpleMath::Vector3& camPos, const DirectX::SimpleMath::Vector3& fwd,
		const DirectX::SimpleMath::Vector3& right, const DirectX::SimpleMath::Vector3& up, bool nearLanes);
	float Rand();

	std::vector<Petal> m_Petals;
	std::vector<VERTEX_3D> m_Verts;
	VertexBuffer<VERTEX_3D> m_VB;
	IndexBuffer m_IB;
	std::chrono::steady_clock::time_point m_Start, m_Last;
	bool m_Active = false;
	float m_FieldCarry = 0.0f, m_LensCarry = 0.0f;	//1フレームに出す数の端数
	unsigned int m_Seed = 98765u;
};

