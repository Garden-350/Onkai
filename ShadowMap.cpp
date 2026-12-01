#include "ShadowMap.h"
#include "Renderer.h"
#include <cmath>
#include <algorithm>
#undef max
#undef min

using namespace DirectX::SimpleMath;

bool ShadowMap::Init(int size)
{
	m_Size = size;
	ID3D11Device* device = Renderer::GetDevice();

	// 深さの絵：深さとして書き込み（DSV）、あとでテクスチャとして読む（SRV）ので、型を決めない形（TYPELESS）で作る
	D3D11_TEXTURE2D_DESC td = {};
	td.Width = (UINT)size;
	td.Height = (UINT)size;
	td.MipLevels = 1;
	td.ArraySize = 1;
	td.Format = DXGI_FORMAT_R32_TYPELESS;
	td.SampleDesc.Count = 1;
	td.Usage = D3D11_USAGE_DEFAULT;
	td.BindFlags = D3D11_BIND_DEPTH_STENCIL | D3D11_BIND_SHADER_RESOURCE;
	if (FAILED(device->CreateTexture2D(&td, nullptr, m_Texture.GetAddressOf()))) return false;

	// 書き込む時は「32bit の深さ」として
	D3D11_DEPTH_STENCIL_VIEW_DESC dd = {};
	dd.Format = DXGI_FORMAT_D32_FLOAT;
	dd.ViewDimension = D3D11_DSV_DIMENSION_TEXTURE2D;
	if (FAILED(device->CreateDepthStencilView(m_Texture.Get(), &dd, m_DSV.GetAddressOf()))) return false;

	// 読む時は「32bit の数字 1 つ」として
	D3D11_SHADER_RESOURCE_VIEW_DESC sd = {};
	sd.Format = DXGI_FORMAT_R32_FLOAT;
	sd.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
	sd.Texture2D.MipLevels = 1;
	if (FAILED(device->CreateShaderResourceView(m_Texture.Get(), &sd, m_SRV.GetAddressOf()))) return false;

	// 比べる用のサンプラー：SampleCmp で「深さ ≦ 絵の深さ なら 1（光が当たる）」を、まわり 4 点の分だけなめらかに返す
	//   範囲の外は 1（影なし）にする
	D3D11_SAMPLER_DESC smp = {};
	smp.Filter = D3D11_FILTER_COMPARISON_MIN_MAG_LINEAR_MIP_POINT;
	smp.AddressU = D3D11_TEXTURE_ADDRESS_BORDER;
	smp.AddressV = D3D11_TEXTURE_ADDRESS_BORDER;
	smp.AddressW = D3D11_TEXTURE_ADDRESS_BORDER;
	smp.BorderColor[0] = smp.BorderColor[1] = smp.BorderColor[2] = smp.BorderColor[3] = 1.0f;
	smp.ComparisonFunc = D3D11_COMPARISON_LESS_EQUAL;
	smp.MaxLOD = D3D11_FLOAT32_MAX;
	if (FAILED(device->CreateSamplerState(&smp, m_CompareSampler.GetAddressOf()))) return false;

	return true;
}

void ShadowMap::Uninit()
{
	m_CompareSampler.Reset();
	m_SRV.Reset();
	m_DSV.Reset();
	m_Texture.Reset();
	m_SavedRTV.Reset();
	m_SavedDSV.Reset();
}

void ShadowMap::SetLight(const Vector3& toLight, const Vector3& center, float width, float depthRange)
{
	Vector3 dir = toLight;
	dir.Normalize();

	// 光は平行（太陽）なので、遠くの所から center を見下ろすカメラにする
	Vector3 eye = center + dir * (depthRange * 0.5f);
	// ほぼ真上から照らす時は、上の向きを z にする（真上と up が同じ向きだと行列が作れない）
	Vector3 up = (std::fabs(dir.y) > 0.98f) ? Vector3(0.0f, 0.0f, 1.0f) : Vector3(0.0f, 1.0f, 0.0f);

	m_LightView = DirectX::XMMatrixLookAtLH(eye, center, up);
	// 平行な光なので「遠くても小さくならない」正射影（Orthographic）
	m_LightProj = DirectX::XMMatrixOrthographicLH(width, width, 1.0f, depthRange);
	m_LightViewProj = m_LightView * m_LightProj;
	m_WorldTexel = width / (float)m_Size;
	m_DepthRange = depthRange;
}

void ShadowMap::SetLightFit(const Vector3& toLight, const Vector3* points, int count)
{
	if (count <= 0) return;
	Vector3 dir = toLight;
	dir.Normalize();

	// 範囲の真ん中を、遠くから見下ろす光のカメラ
	Vector3 center = Vector3::Zero;
	for (int i = 0; i < count; i++) center += points[i];
	center /= (float)count;
	Vector3 up = (std::fabs(dir.y) > 0.98f) ? Vector3(0.0f, 0.0f, 1.0f) : Vector3(0.0f, 1.0f, 0.0f);
	m_LightView = DirectX::XMMatrixLookAtLH(center + dir * 3000.0f, center, up);

	// 箱の角を光のカメラから見た場所に直して、上下左右・前後の端を探す
	Vector3 mn(1e9f, 1e9f, 1e9f), mx(-1e9f, -1e9f, -1e9f);
	for (int i = 0; i < count; i++)
	{
		Vector3 p = Vector3::Transform(points[i], m_LightView);
		mn = Vector3::Min(mn, p);
		mx = Vector3::Max(mx, p);
	}

	// 縦と横は同じ大きさにする（絵は正方形なので、1 ピクセルの縦横をそろえる）
	float size = std::max(mx.x - mn.x, mx.y - mn.y) * 1.02f;
	m_WorldTexel = size / (float)m_Size;
	float cx = (mn.x + mx.x) * 0.5f, cy = (mn.y + mx.y) * 0.5f;
	// 端を 1 ピクセルの目盛りにそろえる（光が少し動いても、ピクセルの区切りがずれにくい → ちらつき減る）
	cx = std::floor(cx / m_WorldTexel) * m_WorldTexel;
	cy = std::floor(cy / m_WorldTexel) * m_WorldTexel;
	float half = size * 0.5f;

	// 奥行き：箱より少し広く（箱の外から影を落とす物があっても入るように、手前は多めに）
	float zNear = mn.z - 800.0f, zFar = mx.z + 50.0f;
	m_DepthRange = zFar - zNear;
	m_LightProj = DirectX::XMMatrixOrthographicOffCenterLH(cx - half, cx + half, cy - half, cy + half, zNear, zFar);
	m_LightViewProj = m_LightView * m_LightProj;
}

void ShadowMap::Begin()
{
	ID3D11DeviceContext* dc = Renderer::GetDeviceContext();

	// 今の描く先（PostFlash の絵など）を覚えておく
	m_SavedRTV.Reset();
	m_SavedDSV.Reset();
	dc->OMGetRenderTargets(1, m_SavedRTV.GetAddressOf(), m_SavedDSV.GetAddressOf());
	m_SavedViewportCount = 1;
	dc->RSGetViewports(&m_SavedViewportCount, &m_SavedViewport);

	// シャドウマップを読んだまま書くことはできないので、つないでいたら外す
	ID3D11ShaderResourceView* nullSRV[1] = { nullptr };
	dc->PSSetShaderResources(1, 1, nullSRV);

	// 描く先をシャドウマップだけにする（色は描かない）
	dc->ClearDepthStencilView(m_DSV.Get(), D3D11_CLEAR_DEPTH, 1.0f, 0);
	ID3D11RenderTargetView* nullRTV = nullptr;
	dc->OMSetRenderTargets(1, &nullRTV, m_DSV.Get());

	D3D11_VIEWPORT vp = {};
	vp.Width = (float)m_Size;
	vp.Height = (float)m_Size;
	vp.MinDepth = 0.0f;
	vp.MaxDepth = 1.0f;
	dc->RSSetViewports(1, &vp);

	// 光のカメラ（ビュー・プロジェクション）をつなぐ。ワールドは描く物ごとに
	Renderer::SetViewMatrix(&m_LightView);
	Renderer::SetProjectionMatrix(&m_LightProj);
}

void ShadowMap::End()
{
	ID3D11DeviceContext* dc = Renderer::GetDeviceContext();
	ID3D11RenderTargetView* rtv = m_SavedRTV.Get();
	dc->OMSetRenderTargets(1, &rtv, m_SavedDSV.Get());
	if (m_SavedViewportCount > 0) dc->RSSetViewports(1, &m_SavedViewport);
	m_SavedRTV.Reset();
	m_SavedDSV.Reset();
}

void ShadowMap::Bind(unsigned int slot)
{
	ID3D11DeviceContext* dc = Renderer::GetDeviceContext();
	dc->PSSetShaderResources(slot, 1, m_SRV.GetAddressOf());
	dc->PSSetSamplers(slot, 1, m_CompareSampler.GetAddressOf());
}

void ShadowMap::Unbind(unsigned int slot)
{
	ID3D11DeviceContext* dc = Renderer::GetDeviceContext();
	ID3D11ShaderResourceView* nullSRV[1] = { nullptr };
	dc->PSSetShaderResources(slot, 1, nullSRV);
}
