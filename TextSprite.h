#pragma once

//============================================================
// TextSprite（12/7）：文字の絵を画面に出す（2D）
//   場所は「画面の左上が (0, 0)、右下が (画面の幅, 高さ)」のピクセルで決める
//   SetAnchor(0.5f, 0.5f) で、その場所に真ん中を合わせる（0, 0 なら左上を合わせる）
//   文書（SetDocument）は SetView で一部だけを見せられる（スクロール）
//   使用シェーダー：shader\unlitTextureVS.hlsl（今のもの）＋ shader\textSpritePS.hlsl（新しい）
//============================================================

#include <SimpleMath.h>
#include "Object.h"
#include "VertexBuffer.h"
#include "IndexBuffer.h"
#include "TextTexture.h"

class TextSprite : public Object
{
public:
	void Init() override;
	void Update() override {}
	void Draw(Camera* cam) override;
	void Uninit() override {}

	bool SetText(const std::string& utf8, const TextTexture::Style& style) { return m_Tex.CreateLine(utf8, style); }
	bool SetDocument(const std::string& utf8, int width, const TextTexture::Style& body) { return m_Tex.CreateDocument(utf8, width, body); }
	bool SetSolid() { return m_Tex.CreateSolid(); }

	void SetPosition(float x, float y) { m_X = x; m_Y = y; }
	void SetAnchor(float ax, float ay) { m_AX = ax; m_AY = ay; }
	void SetScale(float s) { m_ScaleK = s; }
	void SetSize(float w, float h) { m_SizeW = w; m_SizeH = h; }	//大きさを直接決める（四角を描く時）。0 なら絵の大きさ
	void SetColor(float r, float g, float b, float a) { m_Tint = DirectX::SimpleMath::Vector4(r, g, b, a); }
	void SetAlpha(float a) { m_Tint.w = a; }
	void SetVisible(bool v) { m_Visible = v; }
	//文書の top ピクセルから height ピクセルぶんだけ見せる（height ≦ 0 で全部）
	void SetView(float top, float height) { m_ViewTop = top; m_ViewH = height; }

	int TextureWidth() const { return m_Tex.Width(); }
	int TextureHeight() const { return m_Tex.Height(); }

private:
	TextTexture m_Tex;
	VertexBuffer<VERTEX_3D> m_VB;
	IndexBuffer m_IB;
	float m_X = 0.0f, m_Y = 0.0f, m_AX = 0.0f, m_AY = 0.0f, m_ScaleK = 1.0f;
	float m_SizeW = 0.0f, m_SizeH = 0.0f;
	float m_ViewTop = 0.0f, m_ViewH = 0.0f;
	DirectX::SimpleMath::Vector4 m_Tint = DirectX::SimpleMath::Vector4(1.0f, 1.0f, 1.0f, 1.0f);
	bool m_Visible = true;
};
