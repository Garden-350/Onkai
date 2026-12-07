#pragma once

//レーンの見え方。
//使用シェーダー：shader\laneStripVS.hlsl / laneStripPS.hlsl（加算・深さは書かない）

#include <functional>
#include <vector>
#include <SimpleMath.h>
#include "LaneShow.h"
#include "VertexBuffer.h"
#include "IndexBuffer.h"
#include "Shader.h"
#include "LaserCutMesh.h"
#include "LaserCutFx.h"


struct LaneShowFrame
{
	float musicTime = 0.0f;
	DirectX::SimpleMath::Vector3 camPos;
	std::function<DirectX::SimpleMath::Vector3(int key)> baseJudge;	//ずらす前の判定円
	std::function<DirectX::SimpleMath::Vector3(int key)> trackOffset;	//判定円からのずらし
	std::function<DirectX::SimpleMath::Vector3(int key)> color;	//レーンの色
	std::function<bool(int key)> isTop;	//上から来ているか
	std::function<DirectX::SimpleMath::Vector3(int key, float t)> baseJudgeAt;	//ずらす前の判定円
	std::function<DirectX::SimpleMath::Vector3(int key, float t)> trackOffsetAt;	//判定円から先の端まで
	std::function<DirectX::SimpleMath::Vector3(int key, float t)> halfWidthAt;	//元からのレーンの幅の半分（拍の線と同じ長さ）
	std::function<void(int key, float t, std::vector<BeatMark>& out)> beats;	//t 秒の拍の線
};

//増やしたレーンにノーツを描くときの移し方
struct LaneMirror
{
	int key = 0;
	DirectX::SimpleMath::Vector3 fromJudge;	//元のレーンの判定円（ずらし込み）
	DirectX::SimpleMath::Vector3 toJudge;	//増やしたレーンの判定円
	float rotDelta = 0.0f;					//傾きの差（度）
	float clip = 1.0f;						//ノーツを見せる長さ（LaneShow::State::noteClip）
	DirectX::SimpleMath::Vector3 Apply(const DirectX::SimpleMath::Vector3& p) const
	{
		return toJudge + LaneShow::RotZ(p - fromJudge, rotDelta);
	}
};

class LaneStrips
{
public:
	void Init();
	void Uninit();

	//増やしたレーンの帯・判定円と全部のレーンの切る演出を描く
	void Draw(const std::vector<LaneShow::Lane>& lanes, const LaneShowFrame& f);
	//増やしたレーンのうち、今見えているものの移し方
	void MakeMirrors(const std::vector<LaneShow::Lane>& lanes, const LaneShowFrame& f, std::vector<LaneMirror>& out) const;

	const std::vector<HeatSpot>& HeatSpots() const { return m_LaserMesh.heat; }

	DirectX::SimpleMath::Vector3 beamColor = DirectX::SimpleMath::Vector3(0.30f, 0.42f, 1.0f);
private:
	//1 枚の四角を描く：origin から、xAxis（幅の全部）* yAxis（長さの全部）mode：0 帯,1 輪,2 光の線
	void Quad(const DirectX::SimpleMath::Vector3& origin, const DirectX::SimpleMath::Vector3& xAxis,
		const DirectX::SimpleMath::Vector3& yAxis, const DirectX::SimpleMath::Vector3& color, float alpha, int mode);
	void Strip(const DirectX::SimpleMath::Vector3& judge, const DirectX::SimpleMath::Vector3& vec,
		const DirectX::SimpleMath::Vector3& side, const DirectX::SimpleMath::Vector3& color, float alpha);
	DirectX::SimpleMath::Vector3 SideOf(const DirectX::SimpleMath::Vector3& at, const DirectX::SimpleMath::Vector3& axis,
		const DirectX::SimpleMath::Vector3& camPos) const;

	Shader m_Shader;
	VertexBuffer<VERTEX_3D> m_VB;
	IndexBuffer m_IB;
	unsigned int m_Count = 0;
	bool m_Ready = false;

	LaserCutMesh m_LaserMesh;
	LaserCutFx m_Laser;
};

