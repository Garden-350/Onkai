#include "TextSprite.h"
#include "Camera.h"
#include "Application.h"
#include <algorithm>
#undef max
#undef min

using namespace DirectX::SimpleMath;

void TextSprite::Init()
{
	std::vector<VERTEX_3D> v(4);
	for (int i = 0; i < 4; i++)
	{
		v[i].position = Vector3(0.0f, 0.0f, 0.0f);
		v[i].normal = Vector3(0.0f, 0.0f, -1.0f);
		v[i].color = Color(1.0f, 1.0f, 1.0f, 1.0f);
		v[i].uv = Vector2(0.0f, 0.0f);
	}
	m_VB.Create(v);	//書きかえられる頂点バッファ（毎回 Modify）
	std::vector<unsigned int> idx = { 0, 1, 2, 3 };
	m_IB.Create(idx);
	m_Shader.Create("shader/unlitTextureVS.hlsl", "shader/textSpritePS.hlsl");
	m_Shader.CreatePSConstantBuffer(sizeof(Vector4));	//色と濃さ（b6）
}

void TextSprite::Draw(Camera* cam)
{
	if (!m_Visible || !m_Tex.SRV() || m_Tint.w <= 0.001f) return;
	const float texW = (float)m_Tex.Width(), texH = (float)m_Tex.Height();

	//見せる範囲（文書のスクロール）
	float v0 = 0.0f, v1 = 1.0f, srcH = texH;
	if (m_ViewH > 0.0f)
	{
		const float top = std::clamp(m_ViewTop, 0.0f, std::max(0.0f, texH - 1.0f));
		srcH = std::min(m_ViewH, texH - top);
		v0 = top / texH;
		v1 = (top + srcH) / texH;
	}
	const float w = (m_SizeW > 0.0f ? m_SizeW : texW) * m_ScaleK;
	const float h = (m_SizeH > 0.0f ? m_SizeH : srcH) * m_ScaleK;

	//左上が (0, 0) のピクセル → 2D カメラ（画面の真ん中が原点・上が +y）
	const float sw = (float)Application::GetWidth(), sh = (float)Application::GetHeight();
	const float left = m_X - w * m_AX, top = m_Y - h * m_AY;
	const float x0 = left - sw * 0.5f, x1 = x0 + w;
	const float y0 = sh * 0.5f - top, y1 = y0 - h;
	VERTEX_3D v[4];
	const Vector3 p[4] = { { x0, y0, 0.0f }, { x1, y0, 0.0f }, { x0, y1, 0.0f }, { x1, y1, 0.0f } };
	const Vector2 uv[4] = { { 0.0f, v0 }, { 1.0f, v0 }, { 0.0f, v1 }, { 1.0f, v1 } };
	for (int i = 0; i < 4; i++)
	{
		v[i].position = p[i];
		v[i].normal = Vector3(0.0f, 0.0f, -1.0f);
		v[i].color = Color(1.0f, 1.0f, 1.0f, 1.0f);
		v[i].uv = uv[i];
	}
	m_VB.Modify(v, 4);

	cam->SetCamera(1);	//2D（ScreenFade と同じ）
	Matrix world = Matrix::Identity;
	Renderer::SetWorldMatrix(&world);
	Renderer::SetUV(0.0f, 0.0f, 1.0f, 1.0f);
	Renderer::SetBlendState(BS_ALPHABLEND);
	Renderer::SetDepthOverlayEnable(true);
	Renderer::SetCullMode(CULL_NONE);
	m_Shader.SetGPU();
	m_Shader.UpdatePSConstantBuffer(&m_Tint, sizeof(m_Tint));
	ID3D11ShaderResourceView* srv = m_Tex.SRV();
	ID3D11DeviceContext* dc = Renderer::GetDeviceContext();
	dc->PSSetShaderResources(0, 1, &srv);
	m_VB.SetGPU();
	m_IB.SetGPU();
	dc->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);
	dc->DrawIndexed(4, 0, 0);
	Renderer::SetCullMode(CULL_BACK);
	Renderer::SetDepthOverlayEnable(false);
	cam->SetCamera(0);
}
