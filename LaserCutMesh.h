#pragma once

//レーザーで焼き切る：頂点を作る係
//D3Dを使わないのでここだけで動きを確かめられる。描くのはLaserCutFx
//a.x種類

#include "LaserCut.h"
#include <functional>
#include <vector>
#include <SimpleMath.h>

struct LaserVertex
{
	DirectX::SimpleMath::Vector3 pos;	//ワールドの位置
	DirectX::SimpleMath::Vector4 col;	//色（光る強さ込み）と濃さ
	DirectX::SimpleMath::Vector2 uv;
	DirectX::SimpleMath::Vector4 a, b, c;	//種類ごとの情報
};

//拍の線 1 本（JudgeLineGuide と同じ見た目で、落ちる部分に乗せる）
struct BeatMark
{
	float s = 0.0f;			//判定円 0->先の端 1
	float width = 4.0f;		//線の太さ
	float intensity = 0.0f;	//明るさ
};

//陽炎（ゆらゆら）を出す所
struct HeatSpot
{
	DirectX::SimpleMath::Vector3 pos;
	float strength = 0.0f;	//0~1
	float radius = 50.0f;	//ワールドの大きさ
};

struct LaserInput
{
	float now = 0.0f;
	DirectX::SimpleMath::Vector3 camPos;
	std::function<LaserCut::LaneGeo(const LaneShow::Lane& l, float t)> geoAt;	//そのレーンの t 秒の形
	std::function<void(int key, float t, std::vector<BeatMark>& out)> beats;	//t 秒にそのレーンに見えている拍の線（元からのレーンだけ）
	std::function<DirectX::SimpleMath::Vector3(int key)> color;				//レーンの色
	DirectX::SimpleMath::Vector3 beamColor = DirectX::SimpleMath::Vector3(0.30f, 0.42f, 1.0f);	//ビームの色（青色レーザー 445nm くらい）
};

class LaserCutMesh
{
public:
	void Build(const std::vector<LaneShow::Lane>& lanes, const LaserInput& in);

	std::vector<LaserVertex> under;	//半透明：焼け跡（先に描く）
	std::vector<LaserVertex> glow;	//加算：熱・板・線・光・火花・ビーム
	std::vector<LaserVertex> smoke;	//半透明：煙（最後に描く）
	std::vector<HeatSpot> heat;		//陽炎の場所

private:
	using Vec3 = DirectX::SimpleMath::Vector3;
	using Vec4 = DirectX::SimpleMath::Vector4;

	void Quad(std::vector<LaserVertex>& out, const Vec3 p[4], const DirectX::SimpleMath::Vector2 uv[4],
		const Vec4& col, const Vec4& a, const Vec4& b, const Vec4& c);
	//p0->p1 の、カメラを向いた帯。uv.x = 太さ（0~1 か -1~1）、uv.y = 0（p0）->1（p1）
	void Ribbon(std::vector<LaserVertex>& out, const Vec3& p0, const Vec3& p1, float width,
		const Vec4& col, const Vec4& a, bool signedX = false, const Vec4& b = Vec4::Zero);
	void Sprite(std::vector<LaserVertex>& out, const Vec3& p, float radius, const Vec4& col, const Vec4& a);
	//切り口のまわりの熱と焼け跡（xf があれば一緒に動かす）
	void Band(const LaserCut::Line& L, float u0, float u1, float d0, float d1, float mask, const LaserCut::Sweep& sw,
		float fade, float seed, const LaserCut::Rigid* xf);
	void BeamAndSpot(const LaserCut::Line& L, const LaserCut::Sweep& sw, float seed);
	void PlateQuad(const Vec3 corner[4], const LaserCut::Body& body, const Vec3& normal, const Vec3& color, float alpha, bool strip, float v0, float v1, float x0, float x1);
	void MarksOn(const std::vector<BeatMark>& marks, float s0, float s1, const LaserCut::LaneGeo& g, float h0, float h1, const LaserCut::Body& body, float alpha);

	LaserInput m_In;
	std::vector<BeatMark> m_Marks;
};

