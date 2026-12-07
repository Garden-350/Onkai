#include "LaserCutFx.h"
#include "Renderer.h"
#include <cstring>
#include <algorithm>
#undef max
#undef min

using namespace DirectX::SimpleMath;

namespace
{
	struct LaserParams	//laserCutPS.hlsl の cbuffer LaserParams と同じ並び
	{
		Vector4 now;		//x = 曲の秒
		Vector4 beamColor;	//rgb = ビームの色
	};
}

void LaserCutFx::Init()
{
	ID3D11Device* device = Renderer::GetDevice();

	//頂点の形（LaserVertex と同じ並び）
	D3D11_INPUT_ELEMENT_DESC layout[] =
	{
		{ "POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT,    0, D3D11_APPEND_ALIGNED_ELEMENT, D3D11_INPUT_PER_VERTEX_DATA, 0 },
		{ "COLOR",    0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, D3D11_APPEND_ALIGNED_ELEMENT, D3D11_INPUT_PER_VERTEX_DATA, 0 },
		{ "TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT,       0, D3D11_APPEND_ALIGNED_ELEMENT, D3D11_INPUT_PER_VERTEX_DATA, 0 },
		{ "TEXCOORD", 1, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, D3D11_APPEND_ALIGNED_ELEMENT, D3D11_INPUT_PER_VERTEX_DATA, 0 },
		{ "TEXCOORD", 2, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, D3D11_APPEND_ALIGNED_ELEMENT, D3D11_INPUT_PER_VERTEX_DATA, 0 },
		{ "TEXCOORD", 3, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, D3D11_APPEND_ALIGNED_ELEMENT, D3D11_INPUT_PER_VERTEX_DATA, 0 },
	};
	if (FAILED(Renderer::CreateVertexShader(m_VS.GetAddressOf(), m_Layout.GetAddressOf(), layout, ARRAYSIZE(layout), "shader/laserCutVS.hlsl"))) return;
	if (FAILED(Renderer::CreatePixelShader(m_PS.GetAddressOf(), "shader/laserCutPS.hlsl"))) return;

	//頂点：CPU から毎フレーム書く
	D3D11_BUFFER_DESC vb = {};
	vb.ByteWidth = sizeof(LaserVertex) * kMaxQuads * 4;
	vb.Usage = D3D11_USAGE_DYNAMIC;
	vb.BindFlags = D3D11_BIND_VERTEX_BUFFER;
	vb.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
	if (FAILED(device->CreateBuffer(&vb, nullptr, m_VB.GetAddressOf()))) return;

	//並び：四角 q の 4 つの頂点を (0,1,2) (0,2,3) の 2 つの三角に
	std::vector<unsigned int> idx(kMaxQuads * 6);
	for (unsigned int q = 0; q < kMaxQuads; q++)
	{
		unsigned int b = q * 4, * p = &idx[q * 6];
		p[0] = b; p[1] = b + 1; p[2] = b + 2; p[3] = b; p[4] = b + 2; p[5] = b + 3;
	}
	D3D11_BUFFER_DESC ib = {};
	ib.ByteWidth = (UINT)(sizeof(unsigned int) * idx.size());
	ib.Usage = D3D11_USAGE_DEFAULT;
	ib.BindFlags = D3D11_BIND_INDEX_BUFFER;
	D3D11_SUBRESOURCE_DATA init = {};
	init.pSysMem = idx.data();
	if (FAILED(device->CreateBuffer(&ib, &init, m_IB.GetAddressOf()))) return;

	D3D11_BUFFER_DESC cb = {};
	cb.ByteWidth = sizeof(LaserParams);
	cb.Usage = D3D11_USAGE_DYNAMIC;
	cb.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
	cb.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
	if (FAILED(device->CreateBuffer(&cb, nullptr, m_CB.GetAddressOf()))) return;

	m_All.reserve(kMaxQuads * 4);
	m_Ready = true;
}

void LaserCutFx::Draw(const LaserCutMesh& mesh, float musicTime, const Vector3& beamColor)
{
	if (!m_Ready) return;
	const size_t kMaxVerts = (size_t)kMaxQuads * 4;

	//3 つのまとまりを 1 つに並べる（多すぎたら後ろを切る）
	m_All.clear();
	auto add = [&](const std::vector<LaserVertex>& v) -> unsigned int
		{
			size_t room = kMaxVerts - m_All.size();
			size_t n = std::min(room, v.size()) / 4 * 4;
			m_All.insert(m_All.end(), v.begin(), v.begin() + n);
			return (unsigned int)(n / 4);
		};
	const unsigned int qUnder = add(mesh.under);
	const unsigned int qGlow = add(mesh.glow);
	const unsigned int qSmoke = add(mesh.smoke);
	if (m_All.empty()) return;

	ID3D11DeviceContext* dc = Renderer::GetDeviceContext();
	D3D11_MAPPED_SUBRESOURCE ms;
	if (FAILED(dc->Map(m_VB.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &ms))) return;
	std::memcpy(ms.pData, m_All.data(), m_All.size() * sizeof(LaserVertex));
	dc->Unmap(m_VB.Get(), 0);

	LaserParams p;
	p.now = Vector4(musicTime, 0.0f, 0.0f, 0.0f);
	p.beamColor = Vector4(beamColor.x, beamColor.y, beamColor.z, 1.0f);
	if (SUCCEEDED(dc->Map(m_CB.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &ms)))
	{
		std::memcpy(ms.pData, &p, sizeof(p));
		dc->Unmap(m_CB.Get(), 0);
	}

	//描く準備（View・Projection は今のカメラのまま。World は使わない）
	UINT stride = sizeof(LaserVertex), offset = 0;
	dc->IASetInputLayout(m_Layout.Get());
	dc->IASetVertexBuffers(0, 1, m_VB.GetAddressOf(), &stride, &offset);
	dc->IASetIndexBuffer(m_IB.Get(), DXGI_FORMAT_R32_UINT, 0);
	dc->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
	dc->VSSetShader(m_VS.Get(), nullptr, 0);
	dc->PSSetShader(m_PS.Get(), nullptr, 0);
	dc->PSSetConstantBuffers(6, 1, m_CB.GetAddressOf());
	Renderer::SetDepthEnable(false);
	Renderer::SetCullMode(CULL_NONE);

	unsigned int first = 0;
	if (qUnder) { Renderer::SetBlendState(BS_ALPHABLEND); dc->DrawIndexed(qUnder * 6, first * 6, 0); }
	first += qUnder;
	if (qGlow) { Renderer::SetBlendState(BS_ADDITIVE); dc->DrawIndexed(qGlow * 6, first * 6, 0); }
	first += qGlow;
	if (qSmoke) { Renderer::SetBlendState(BS_ALPHABLEND); dc->DrawIndexed(qSmoke * 6, first * 6, 0); }
}
