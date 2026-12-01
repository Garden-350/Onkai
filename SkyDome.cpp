#include "SkyDome.h"
#include "ProcMesh.h"
#include "Renderer.h"
#include "Camera.h"

using namespace DirectX::SimpleMath;

void SkyDome::Init()
{
	m_Shader.Create("shader/skyDomeVS.hlsl", "shader/skyDomePS.hlsl");

	// 半径 1 の球（細かめ：地平線の色の変わり目がなめらかになるように）
	ProcMesh mesh;
	mesh.AddSphere(Matrix::CreateScale(2.0f), Color(1, 1, 1, 1), 48, 24);
	mesh.Build(m_VB, m_IB);
	m_IndexCount = (unsigned int)mesh.indices.size();
}

void SkyDome::Draw(Camera* cam)
{
	// 球の真ん中をカメラに合わせる
	Matrix world = Matrix::CreateScale(m_Radius) * Matrix::CreateTranslation(cam->GetPosition());
	Renderer::SetWorldMatrix(&world);

	Renderer::SetDepthEnable(false);		// 空は一番奥。深さは書かない（あとから描く物が必ず手前になる）
	Renderer::SetCullMode(CULL_NONE);		// 球の内側から見るので、裏も表も描く

	m_Shader.SetGPU();
	ID3D11DeviceContext* dc = Renderer::GetDeviceContext();
	dc->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
	m_VB.SetGPU();
	m_IB.SetGPU();
	dc->DrawIndexed(m_IndexCount, 0, 0);

	Renderer::SetDepthEnable(true);
}
