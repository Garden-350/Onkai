#pragma once
// ============================================================
// ProcMesh : 箱・円柱・円すい・球・板を、コードで組み立てて 1 つのメッシュにする（素材なしで形を作る用）
//   形は「単位の形（大きさ 1・原点が真ん中か底）」を Matrix で動かして足す
//     例）AddBox(Matrix::CreateScale(4, 60, 1.5f) * Matrix::CreateRotationZ(0.2f) * Matrix::CreateTranslation(x, y, z), 色)
//   色の a（アルファ）は「光る所」の印に使う（0 = ふつう、1 = 夜に光る窓など）。半透明には使わない
//   できた頂点・インデックスは Build で GPU に送る
// ============================================================
#include <vector>
#include <cmath>
#include <SimpleMath.h>
#include "Renderer.h"
#include "VertexBuffer.h"
#include "IndexBuffer.h"

class ProcMesh
{
public:
	using Vector2 = DirectX::SimpleMath::Vector2;
	using Vector3 = DirectX::SimpleMath::Vector3;
	using Matrix = DirectX::SimpleMath::Matrix;
	using Color = DirectX::SimpleMath::Color;

	std::vector<VERTEX_3D> vertices;
	std::vector<unsigned int> indices;

	void Clear() { vertices.clear(); indices.clear(); }
	bool Empty() const { return indices.empty(); }

	// ---- 三角形・四角形をそのまま足す（位置はもう決まっているもの） ----
	unsigned int AddVertex(const Vector3& p, const Vector3& n, const Color& c, const Vector2& uv = Vector2(0, 0))
	{
		VERTEX_3D v;
		v.position = p;
		v.normal = n;
		v.color = c;
		v.uv = uv;
		vertices.push_back(v);
		return (unsigned int)vertices.size() - 1;
	}
	void AddTri(unsigned int a, unsigned int b, unsigned int c) { indices.push_back(a); indices.push_back(b); indices.push_back(c); }
	void AddQuadIdx(unsigned int a, unsigned int b, unsigned int c, unsigned int d) { AddTri(a, b, c); AddTri(a, c, d); }

	// ---- 単位の形 × 行列 ----

	// 箱：-0.5〜0.5 の立方体を m で動かす
	void AddBox(const Matrix& m, const Color& c)
	{
		static const Vector3 kN[6] = { {1,0,0},{-1,0,0},{0,1,0},{0,-1,0},{0,0,1},{0,0,-1} };
		for (int f = 0; f < 6; f++)
		{
			Vector3 n = kN[f];
			// この面の 2 本の軸（n と直角）
			Vector3 a = (std::fabs(n.y) > 0.5f) ? Vector3(1, 0, 0) : Vector3(0, 1, 0);
			Vector3 b = n.Cross(a);
			Vector3 ctr = n * 0.5f;
			Vector3 p[4] = {
				ctr + (-a - b) * 0.5f, ctr + (a - b) * 0.5f,
				ctr + (a + b) * 0.5f,  ctr + (-a + b) * 0.5f };
			AddFace(m, p, n, c);
		}
	}

	// 円柱：底の真ん中が原点、半径 0.5・高さ 1（y が上）を m で動かす。topScale < 1 で先細り
	void AddCylinder(const Matrix& m, const Color& c, int seg = 12, float topScale = 1.0f, bool caps = true)
	{
		const float kPi2 = 6.2831853f;
		for (int i = 0; i < seg; i++)
		{
			float a0 = kPi2 * i / seg, a1 = kPi2 * (i + 1) / seg;
			Vector3 d0(std::cos(a0), 0, std::sin(a0)), d1(std::cos(a1), 0, std::sin(a1));
			Vector3 p[4] = { d0 * 0.5f, d1 * 0.5f, d1 * 0.5f * topScale + Vector3(0, 1, 0), d0 * 0.5f * topScale + Vector3(0, 1, 0) };
			// 横の面の向き（先細りの分だけ少し上を向く）
			float slope = 0.5f * (1.0f - topScale);
			Vector3 n0 = d0 + Vector3(0, slope, 0); n0.Normalize();
			Vector3 n1 = d1 + Vector3(0, slope, 0); n1.Normalize();
			Vector3 ns[4] = { n0, n1, n1, n0 };
			AddFace(m, p, ns, c);
			if (caps)
			{
				if (topScale > 0.001f)
				{
					Vector3 t[3] = { Vector3(0, 1, 0), d1 * 0.5f * topScale + Vector3(0, 1, 0), d0 * 0.5f * topScale + Vector3(0, 1, 0) };
					AddTriShape(m, t, Vector3(0, 1, 0), c);
				}
				Vector3 bt[3] = { Vector3(0, 0, 0), d0 * 0.5f, d1 * 0.5f };
				AddTriShape(m, bt, Vector3(0, -1, 0), c);
			}
		}
	}

	// 円すい：底の真ん中が原点、半径 0.5・高さ 1
	void AddCone(const Matrix& m, const Color& c, int seg = 14) { AddCylinder(m, c, seg, 0.0f, true); }

	// 球：真ん中が原点、半径 0.5
	void AddSphere(const Matrix& m, const Color& c, int slices = 14, int stacks = 8)
	{
		const float kPi = 3.14159265f;
		unsigned int base = (unsigned int)vertices.size();
		Matrix nm = NormalMatrix(m);
		for (int y = 0; y <= stacks; y++)
		{
			float v = (float)y / stacks;
			float th = v * kPi;
			for (int x = 0; x <= slices; x++)
			{
				float u = (float)x / slices;
				float ph = u * kPi * 2.0f;
				Vector3 n(std::sin(th) * std::cos(ph), std::cos(th), std::sin(th) * std::sin(ph));
				Vector3 wn = Vector3::TransformNormal(n, nm); wn.Normalize();
				AddVertex(Vector3::Transform(n * 0.5f, m), wn, c, Vector2(u, v));
			}
		}
		for (int y = 0; y < stacks; y++)
			for (int x = 0; x < slices; x++)
			{
				unsigned int i0 = base + y * (slices + 1) + x;
				unsigned int i1 = i0 + slices + 1;
				AddQuadIdx(i0, i0 + 1, i1 + 1, i1);
			}
	}

	// 板（両面に見える。光の計算は向きを気にしない形にしてあるので 1 枚でいい）：-0.5〜0.5 の xy の四角を m で動かす
	void AddPlane(const Matrix& m, const Color& c)
	{
		Vector3 p[4] = { {-0.5f,-0.5f,0}, {0.5f,-0.5f,0}, {0.5f,0.5f,0}, {-0.5f,0.5f,0} };
		AddFace(m, p, Vector3(0, 0, -1), c);
	}

	// ---- GPU へ ----
	void Build(VertexBuffer<VERTEX_3D>& vb, IndexBuffer& ib) const
	{
		if (indices.empty()) return;
		vb.Create(vertices);
		ib.Create(indices);
	}

private:
	// 法線の行列（大きさをばらばらにした時も、面の向きが正しくなるように：逆行列の転置）
	static Matrix NormalMatrix(const Matrix& m)
	{
		Matrix n = m;
		n._41 = n._42 = n._43 = 0.0f;
		return n.Invert().Transpose();
	}

	void AddFace(const Matrix& m, const Vector3 p[4], const Vector3& n, const Color& c)
	{
		Vector3 ns[4] = { n, n, n, n };
		AddFace(m, p, ns, c);
	}
	void AddFace(const Matrix& m, const Vector3 p[4], const Vector3 n[4], const Color& c)
	{
		Matrix nm = NormalMatrix(m);
		unsigned int base = (unsigned int)vertices.size();
		static const Vector2 kUV[4] = { {0,1},{1,1},{1,0},{0,0} };
		for (int i = 0; i < 4; i++)
		{
			Vector3 wn = Vector3::TransformNormal(n[i], nm);
			wn.Normalize();
			AddVertex(Vector3::Transform(p[i], m), wn, c, kUV[i]);
		}
		AddQuadIdx(base, base + 1, base + 2, base + 3);
	}
	void AddTriShape(const Matrix& m, const Vector3 p[3], const Vector3& n, const Color& c)
	{
		Matrix nm = NormalMatrix(m);
		Vector3 wn = Vector3::TransformNormal(n, nm);
		wn.Normalize();
		unsigned int base = (unsigned int)vertices.size();
		for (int i = 0; i < 3; i++) AddVertex(Vector3::Transform(p[i], m), wn, c);
		AddTri(base, base + 1, base + 2);
	}
};
