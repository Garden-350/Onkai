#pragma once

//グランドピアノ　：　3Dモデルじゃないので鍵盤が本当に沈み込む

#include <array>
#include <vector>
#include <SimpleMath.h>
#include "Renderer.h"
#include "Shader.h"
#include "VertexBuffer.h"
#include "IndexBuffer.h"

class GrandPiano
{
public:
	using Vector3 = DirectX::SimpleMath::Vector3;
	using Matrix = DirectX::SimpleMath::Matrix;

	static constexpr int kLowest = 21;		//一番低い鍵盤（ラ）の MIDI の番号
	static constexpr int kHighest = 108;	//一番高い鍵盤（ド）
	static constexpr int kKeyCount = kHighest - kLowest + 1;	//88

	//center：ピアノの真ん中を置く所（床の高さ）。yaw：向き（鍵盤が向く方向。0 で +z）。meter：1m が何ユニットか
	void Init(const Vector3& center, float yaw, float meter);
	void Uninit() {}
	void Update(float dt);
	void Draw();		//色を付けて描く（Kosenjou の AddDrawHook から呼ぶ）
	void DrawShape();	//影の絵へ（Kosenjou の AddShadowCaster から呼ぶ。シェーダーは Kosenjou が付けている）

	void Press(int note, float velocity01);	//鍵盤を押す（note：MIDI の番号 21〜108）
	void Release(int note);					//離す

	Vector3 KeyTop(int note) const;	//鍵盤の上の面（手前寄り）。光の柱の根元
	Vector3 LidTip() const;			//ふたの一番高い所（月を置く目印）
	Vector3 Center() const;			//ピアノの真ん中（胴の上のあたり）

	float lidAngle = 40.0f;			//ふたの開き（度）

private:
	//材質：地の色・金属か・ざらざら・透明な塗り（クリアコート）
	struct Mat { Vector3 color; float metallic, rough, coat, coatRough, smudge; };
	enum PartId { Ebony, Wood, Gold, Steel, Felt, PartCount };
	struct Part
	{
		std::vector<VERTEX_3D> v;
		std::vector<unsigned int> i;
		VertexBuffer<VERTEX_3D> vb;
		IndexBuffer ib;
		unsigned int count = 0;
		void Upload();
	};
	struct Key
	{
		bool black = false;
		float x = 0.0f;			//ピアノの中の横の場所
		float angle = 0.0f;		//今の沈み（ラジアン）
		float speed = 1.0f;		//押した強さで速さを変える
		bool down = false;
	};

	void Build();
	void SetMat(const Mat& m);
	void DrawPart(Part& p, const Matrix& world);
	Matrix LidWorld() const;
	Matrix KeyWorld(int index) const;

	Part m_Parts[PartCount];
	Part m_Lid;
	Part m_WhiteKey, m_BlackKey;
	std::array<Key, kKeyCount> m_Keys;
	Matrix m_World;
	float m_Meter = 55.0f;
	Shader m_Shader;
	bool m_Ready = false;
};

