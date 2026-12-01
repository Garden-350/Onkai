#pragma once
// ============================================================
// ShadowMap : 影（シャドウマップ）
//   1. 光（太陽）の場所から、シーンを「深さだけ」描く → 深さの絵（シャドウマップ）ができる
//   2. 普通に描くとき、その点を光から見た深さと、絵に描いてある深さを比べる
//      → 絵の方が手前（光との間に何かある）なら影
//
//   使い方（1 フレームの中で）
//     shadow.Begin();          // 描く先をシャドウマップにする（今の描く先は覚えておく）
//       … 影を落とす物を、光の行列（LightViewProj）で描く …
//     shadow.End();            // 描く先を元に戻す
//     shadow.Bind(1);          // ピクセルシェーダーの t1 にシャドウマップ、s1 に比べる用のサンプラーをつなぐ
//       … 影を受ける物を普通に描く（シェーダーで比べる）…
//     shadow.Unbind(1);
// ============================================================
#include <d3d11.h>
#include <wrl/client.h>
#include <SimpleMath.h>

class ShadowMap
{
public:
	bool Init(int size = 2048);
	void Uninit();

	// 太陽の向き（地面 → 太陽）と、影を作る範囲（真ん中・幅・奥行き）から、光の行列を作る
	//   向きが変わるたびに呼ぶ（毎フレームでいい）
	void SetLight(const DirectX::SimpleMath::Vector3& toLight, const DirectX::SimpleMath::Vector3& center,
		float width, float depthRange);
	// 光の向きと「影がほしい範囲の箱の角（8 点など）」から、その範囲がちょうど入る光のカメラを作る（12/1）
	//   範囲がぴったりなので、同じ大きさの絵でも 1 ピクセルが小さく＝影がくっきりする
	//   箱の端を 1 ピクセルの大きさの目盛りにそろえるので、影のふちがちらつきにくい
	void SetLightFit(const DirectX::SimpleMath::Vector3& toLight, const DirectX::SimpleMath::Vector3* points, int count);
	float GetWorldTexel() const { return m_WorldTexel; }	// シャドウマップ 1 ピクセルが、ワールドで何ユニットか
	float GetDepthRange() const { return m_DepthRange; }	// 光の方向の奥行き（深さ 0〜1 が何ユニットか）

	const DirectX::SimpleMath::Matrix& GetLightViewProj() const { return m_LightViewProj; }
	float GetTexelSize() const { return 1.0f / (float)m_Size; }

	void Begin();	// 描く先をシャドウマップにする
	void End();		// 描く先を元に戻す

	void Bind(unsigned int slot);	// t[slot] にシャドウマップ、s[slot] に比べる用のサンプラー
	void Unbind(unsigned int slot);

private:
	int m_Size = 2048;
	float m_WorldTexel = 1.0f;
	float m_DepthRange = 4000.0f;
	Microsoft::WRL::ComPtr<ID3D11Texture2D> m_Texture;
	Microsoft::WRL::ComPtr<ID3D11DepthStencilView> m_DSV;
	Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> m_SRV;
	Microsoft::WRL::ComPtr<ID3D11SamplerState> m_CompareSampler;

	DirectX::SimpleMath::Matrix m_LightView;
	DirectX::SimpleMath::Matrix m_LightProj;
	DirectX::SimpleMath::Matrix m_LightViewProj;

	// Begin で覚えておく「元の描く先」
	Microsoft::WRL::ComPtr<ID3D11RenderTargetView> m_SavedRTV;
	Microsoft::WRL::ComPtr<ID3D11DepthStencilView> m_SavedDSV;
	D3D11_VIEWPORT m_SavedViewport = {};
	UINT m_SavedViewportCount = 0;
};
