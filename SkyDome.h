#pragma once
// ============================================================
// SkyDome : スカイドーム（カメラを包む大きな球の内側に、空を描く）
//   空の色・太陽・月・星は skyDomePS.hlsl が「その方向を見た時の色」として計算する
//   色や太陽の向きは Kosenjou の定数バッファ（b7）から読む（時間で変わる）
//   球はカメラと一緒に動くので、どこまで歩いても空には近づかない
// ============================================================
#include "Shader.h"
#include "VertexBuffer.h"
#include "IndexBuffer.h"

class Camera;

class SkyDome
{
public:
	void Init();
	void Draw(Camera* cam);	// 一番最初に描く（深さは書かない・比べない）

private:
	Shader m_Shader;
	VertexBuffer<VERTEX_3D> m_VB;
	IndexBuffer m_IB;
	unsigned int m_IndexCount = 0;
	float m_Radius = 2500.0f;	// カメラの遠い所（3000）より内側。描く時に一番奥へ押しやるので、実は大きさは見た目に関係しない
};
