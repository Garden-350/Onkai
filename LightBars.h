#pragma once

//鍵盤から空へ伸びるやつ　ピアノビジュアライゼーションなるもの

#include <chrono>
#include <vector>
#include <SimpleMath.h>
#include "Object.h"
#include "Renderer.h"
#include "VertexBuffer.h"
#include "IndexBuffer.h"

using namespace DirectX::SimpleMath;

class LightBars : public Object
{
public:
	void Init() override;
	void Update() override;
	void Draw(Camera* cam) override;
	void Uninit() override;

	void SetMeter(float meter) { m_Meter = meter; }	//1mが何ユニットか
	//base:鍵盤の上GrandPiano::KeyTop.velocity01:強さ0~1
	void NoteOn(int note, float velocity01, const Vector3& base);
	void NoteOff(int note);
	void AllOff();

	struct Light { Vector3 pos; Vector3 color; float radius; };
	//明るい柱からmaxCount
	void GetLights(std::vector<Light>& out, int maxCount) const;

	static Vector3 NoteColor(int note);

private:
	struct Bar
	{
		int note = 0;
		Vector3 base, color;
		float width = 0.0f;
		float bright = 1.0f;
		float tOn = 0.0f, tOff = -1.0f;	//押した時刻・離した時刻(-1=まだ押している)
		bool starred = false;	//もう星を出したか
		float nextSpark = 0.0f;
	};
	struct Spark
	{
		Vector3 pos, color;
		float t0 = 0.0f, life = 6.0f, size = 0.05f, seed = 0.0f;
	};

	float Now() const;
	float Rand();
	void AddQuad(const Vector3& c0, const Vector3& c1, const Vector3& side, const Vector3& color, float kind);
	void AddSprite(const Vector3& c, float radius, const Vector3& right, const Vector3& up, const Vector3& color, float twinkleSeed);

	std::vector<Bar> m_Bars;
	std::vector<Spark> m_Sparks;
	std::vector<VERTEX_3D> m_Verts;
	VertexBuffer<VERTEX_3D> m_VB;
	IndexBuffer m_IB;
	float m_Meter= 55.0f;
	std::chrono::steady_clock::time_point m_Start;
	unsigned int m_Seed = 12345u;
};

