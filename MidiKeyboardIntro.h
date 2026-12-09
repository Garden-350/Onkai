#pragma once

//ステージの最初に出すmidiアニメーション

#include <chrono>
#include <vector>
#include <SimpleMath.h>
#include "Object.h"
#include "Renderer.h"
#include "VertexBuffer.h"
#include "IndexBuffer.h"

class MidiKeyboardIntro : public Object
{
public:
	void Init() override;
	void Update() override {};
	void Draw(Camera* cam) override;
	void Uninit() override {};

	void Play();	//最初から

private:
	struct KeyRect {
		int note;
		bool block;
		float x, w;	//x:鍵盤の左
		int lane;
	};
	void Layout();
	void AddQuad(float x0, float y0, float x1, float y1, const DirectX::SimpleMath::Vector4& color);

	std::vector<KeyRect> m_Keys;	//低い音から順
	float m_TotalW = 0.0f;
	std::vector<VERTEX_3D> m_Verts;
	VertexBuffer<VERTEX_3D> m_VB;
	IndexBuffer m_IB;
	std::chrono::steady_clock::time_point m_Start;
	bool m_Playing = false;
	int m_MaxQuads = 0;
	//今の置き方（Drawの中で決定）
	float m_OK = 0.0f, m_OY = 0.0f, m_Scale = 1.0f;
};

