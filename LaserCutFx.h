#pragma once

//レーザーで焼き切る：LaserCutMeshが作った頂点を描く係
//使うシェーダー：laserCutVS.hlsl / laserCutPS.hlsl 定数バッファb6
//焼け跡->熱・火花・ビームなど（加算）->煙

#include <d3d11.h>
#include <wrl/client.h>
#include <vector>
#include "LaserCutMesh.h"
#include <SimpleMath.h>

class LaserCutFx
{
public:
	void Init();
	void Draw(const LaserCutMesh& mesh, float musicTime, const DirectX::SimpleMath::Vector3& beamColor);

private:
	static constexpr unsigned int kMaxQuads = 8192;	//1フレームに描ける四角の数

	Microsoft::WRL::ComPtr<ID3D11VertexShader> m_VS;
	Microsoft::WRL::ComPtr<ID3D11PixelShader> m_PS;
	Microsoft::WRL::ComPtr<ID3D11InputLayout> m_Layout;
	Microsoft::WRL::ComPtr<ID3D11Buffer> m_VB;	//毎フレーム書き換え
	Microsoft::WRL::ComPtr<ID3D11Buffer> m_IB;	//四角を2つの三角にする並び　最初に一回だけ
	Microsoft::WRL::ComPtr<ID3D11Buffer> m_CB;	//曲の秒。ビームの色
	std::vector<LaserVertex> m_All;
	bool m_Ready = false;
};

