#include "GrandPiano.h"
#include "ProcMesh.h"
#include <algorithm>
#include <cmath>
#undef max
#undef min

using namespace DirectX::SimpleMath;

namespace
{
	constexpr float kPi = 3.14159265f;
	//調整用
	constexpr float kHalfW = 0.745f;		//胴の幅の半分
	constexpr float kRimBottom = 0.62f;	//胴の下（床から）
	constexpr float kRimTop = 0.98f;		//胴の上
	constexpr float kRimThick = 0.045f;	//側板の厚さ
	constexpr float kHingeY = 0.985f;		//ふたのちょうつがいの高さ
	constexpr float kLidThick = 0.022f;
	constexpr float kWhiteW = 0.0235f;		//白鍵 1 本の幅（すき間込み）
	constexpr float kWhiteTop = 0.735f;	//白鍵の上の面の高さ
	constexpr float kBlackTop = 0.749f;	//黒鍵の上の面の高さ
	constexpr float kWhiteFront = 0.165f;	//白鍵の手前のはし（z）
	constexpr float kBlackFront = 0.105f;	//黒鍵の手前のはし
	constexpr float kKeyPivotZ = -0.25f;	//鍵盤が回る所（奥）
	constexpr float kPressAngle = 0.061f;	//押した時の沈み（約 3.5°）

	//材質
	//  color：地の色　metallic：金属か　rough：ざらざら　coat：透明な塗り　coatRough：塗りのざらざら　smudge：指のあと
	struct MatDef { float r, g, b, metallic, rough, coat, coatRough, smudge; };
	const MatDef kEbony{ 0.005f, 0.005f, 0.006f, 0.0f, 0.32f, 1.0f, 0.03f, 1.0f };	//黒い塗り
	const MatDef kWood{ 0.42f, 0.29f, 0.17f, 0.0f, 0.60f, 0.0f, 0.0f, 0.0f };		//響板
	const MatDef kGold{ 1.00f, 0.71f, 0.29f, 1.0f, 0.35f, 0.0f, 0.0f, 0.0f };		//フレーム・ペダル
	const MatDef kSteel{ 0.85f, 0.85f, 0.85f, 1.0f, 0.25f, 0.0f, 0.0f, 0.0f };		//弦
	const MatDef kFelt{ 0.30f, 0.04f, 0.06f, 0.0f, 1.00f, 0.0f, 0.0f, 0.0f };		//赤いフェルト
	const MatDef kIvory{ 0.91f, 0.89f, 0.83f, 0.0f, 0.30f, 0.5f, 0.12f, 0.0f };		//白鍵
	const MatDef kBlackKey{ 0.010f, 0.010f, 0.010f, 0.0f, 0.42f, 0.0f, 0.0f, 0.0f };	//黒鍵

	const Color kWhite(1.0f, 1.0f, 1.0f, 0.0f);

	Vector2 Bezier(const Vector2& a, const Vector2& b, const Vector2& c, const Vector2& d, float t)
	{
		float u = 1.0f - t;
		return a * (u * u * u) + b * (3.0f * u * u * t) + c * (3.0f * u * t * t) + d * (t * t * t);
	}
	std::vector<Vector2> Outline()
	{
		std::vector<Vector2> p;
		p.push_back(Vector2(kHalfW, 0.0f));
		p.push_back(Vector2(-kHalfW, 0.0f));
		p.push_back(Vector2(-kHalfW, 0.28f));
		const int n = 40;
		for (int k = 1; k <= n; k++) p.push_back(Bezier({ -kHalfW, 0.28f }, { -kHalfW, 0.95f }, { -0.12f, 0.88f }, { -0.05f, 1.42f }, (float)k / n));
		for (int k = 1; k <= n; k++) p.push_back(Bezier({ -0.05f, 1.42f }, { 0.02f, 1.98f }, { 0.62f, 2.06f }, { kHalfW, 1.78f }, (float)k / n));
		//最後の (kHalfW, 1.78) → 最初の (kHalfW, 0) はまっすぐ（低音側の板）
		//向きをそろえる（左回り）
		float area = 0.0f;
		for (size_t i = 0; i < p.size(); i++) { const Vector2& a = p[i]; const Vector2& b = p[(i + 1) % p.size()]; area += a.x * b.y - b.x * a.y; }
		if (area < 0.0f) std::reverse(p.begin(), p.end());
		return p;
	}
	//内側へ d ずらした形（側板の内側・響板）
	std::vector<Vector2> Inset(const std::vector<Vector2>& p, float d)
	{
		std::vector<Vector2> out(p.size());
		const size_t n = p.size();
		for (size_t i = 0; i < n; i++)
		{
			const Vector2& a = p[(i + n - 1) % n]; const Vector2& b = p[i]; const Vector2& c = p[(i + 1) % n];
			Vector2 e0 = b - a, e1 = c - b; e0.Normalize(); e1.Normalize();
			Vector2 n0(-e0.y, e0.x), n1(-e1.y, e1.x);	//左回りなので、左が内側
			Vector2 nn = n0 + n1; nn.Normalize();
			float cosHalf = std::max(0.3f, nn.Dot(n0));
			out[i] = b + nn * (d / cosHalf);
		}
		return out;
	}
	//多角形を三角形に分ける（耳を切り取るやり方）。p は左回り
	std::vector<unsigned int> Triangulate(const std::vector<Vector2>& p)
	{
		std::vector<unsigned int> out;
		std::vector<int> idx(p.size());
		for (size_t i = 0; i < p.size(); i++) idx[i] = (int)i;
		auto cross = [](const Vector2& a, const Vector2& b, const Vector2& c) { return (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x); };
		auto inside = [&](const Vector2& q, const Vector2& a, const Vector2& b, const Vector2& c)
			{
				return cross(a, b, q) > 0.0f && cross(b, c, q) > 0.0f && cross(c, a, q) > 0.0f;
			};
		int guard = 0;
		while (idx.size() > 3 && guard++ < 100000)
		{
			bool cut = false;
			const int n = (int)idx.size();
			for (int k = 0; k < n; k++)
			{
				int i0 = idx[(k + n - 1) % n], i1 = idx[k], i2 = idx[(k + 1) % n];
				if (cross(p[i0], p[i1], p[i2]) <= 1e-9f) continue;	//へこんだ角は耳ではない
				bool any = false;
				for (int j = 0; j < n && !any; j++)
				{
					int q = idx[j];
					if (q == i0 || q == i1 || q == i2) continue;
					any = inside(p[q], p[i0], p[i1], p[i2]);
				}
				if (any) continue;
				out.push_back(i0); out.push_back(i1); out.push_back(i2);
				idx.erase(idx.begin() + k);
				cut = true;
				break;
			}
			if (!cut) break;	//形がおかしい時は、あきらめる（残りは描かない）
		}
		if (idx.size() == 3) { out.push_back(idx[0]); out.push_back(idx[1]); out.push_back(idx[2]); }
		return out;
	}

	//上から見た形 p を、高さ y の板として足す（up：上向きの面か）
	void AddCap(ProcMesh& m, const std::vector<Vector2>& p, float y, bool up, const Matrix& xf = Matrix::Identity)
	{
		unsigned int base = (unsigned int)m.vertices.size();
		Vector3 n = Vector3::TransformNormal(Vector3(0.0f, up ? 1.0f : -1.0f, 0.0f), xf); n.Normalize();
		for (const Vector2& q : p) m.AddVertex(Vector3::Transform(Vector3(q.x, y, -q.y), xf), n, kWhite, Vector2(q.x, q.y));
		for (unsigned int t : Triangulate(p)) m.indices.push_back(base + t);
	}
	//形 p のまわりの壁（outward：外向きか）
	void AddWall(ProcMesh& m, const std::vector<Vector2>& p, float y0, float y1, bool outward, const Matrix& xf = Matrix::Identity)
	{
		const size_t n = p.size();
		for (size_t i = 0; i < n; i++)
		{
			const Vector2& a = p[i]; const Vector2& b = p[(i + 1) % n];
			Vector2 e = b - a; e.Normalize();
			Vector2 out2(e.y, -e.x);	//左回りなので右が外
			if (!outward) out2 = -out2;
			Vector3 nn = Vector3::TransformNormal(Vector3(out2.x, 0.0f, -out2.y), xf); nn.Normalize();
			unsigned int i0 = m.AddVertex(Vector3::Transform(Vector3(a.x, y0, -a.y), xf), nn, kWhite);
			unsigned int i1 = m.AddVertex(Vector3::Transform(Vector3(b.x, y0, -b.y), xf), nn, kWhite);
			unsigned int i2 = m.AddVertex(Vector3::Transform(Vector3(b.x, y1, -b.y), xf), nn, kWhite);
			unsigned int i3 = m.AddVertex(Vector3::Transform(Vector3(a.x, y1, -a.y), xf), nn, kWhite);
			m.AddQuadIdx(i0, i1, i2, i3);
		}
	}
	//外の形と内の形の間の輪（側板の上の面）
	void AddRing(ProcMesh& m, const std::vector<Vector2>& outer, const std::vector<Vector2>& inner, float y)
	{
		const size_t n = outer.size();
		for (size_t i = 0; i < n; i++)
		{
			size_t j = (i + 1) % n;
			unsigned int i0 = m.AddVertex(Vector3(outer[i].x, y, -outer[i].y), Vector3(0, 1, 0), kWhite);
			unsigned int i1 = m.AddVertex(Vector3(outer[j].x, y, -outer[j].y), Vector3(0, 1, 0), kWhite);
			unsigned int i2 = m.AddVertex(Vector3(inner[j].x, y, -inner[j].y), Vector3(0, 1, 0), kWhite);
			unsigned int i3 = m.AddVertex(Vector3(inner[i].x, y, -inner[i].y), Vector3(0, 1, 0), kWhite);
			m.AddQuadIdx(i0, i1, i2, i3);
		}
	}
	//箱：真ん中 c・大きさ s（・x 軸まわりの傾き）
	void Box(ProcMesh& m, const Vector3& c, const Vector3& s, float tiltX = 0.0f)
	{
		m.AddBox(Matrix::CreateScale(s) * Matrix::CreateRotationX(tiltX) * Matrix::CreateTranslation(c), kWhite);
	}
	//円柱：底の真ん中 b・半径 r・高さ h（top：上の太さの割合）
	void Cyl(ProcMesh& m, const Vector3& b, float r, float h, float top = 1.0f, int seg = 16)
	{
		m.AddCylinder(Matrix::CreateScale(r * 2.0f, h, r * 2.0f) * Matrix::CreateTranslation(b), kWhite, seg, top);
	}

	bool IsBlack(int note) { int pc = note % 12; return pc == 1 || pc == 3 || pc == 6 || pc == 8 || pc == 10; }
}

void GrandPiano::Part::Upload()
{
	count = (unsigned int)i.size();
	if (count == 0) return;
	vb.Create(v);
	ib.Create(i);
}

void GrandPiano::Init(const Vector3& center, float yaw, float meter)
{
	m_Meter = meter;
	//ピアノの中の (0, 0, -0.95) が真ん中（胴の長さの半分くらい）。そこが center に来るように置く
	m_World = Matrix::CreateTranslation(0.0f, 0.0f, 0.95f) * Matrix::CreateScale(meter) * Matrix::CreateRotationY(yaw) * Matrix::CreateTranslation(center);

	//鍵盤の横の場所：低い音（ラ）が左（+x）
	int white = 0;
	std::array<float, kKeyCount> whiteX{};
	for (int n = kLowest; n <= kHighest; n++)
	{
		Key& k = m_Keys[n - kLowest];
		k.black = IsBlack(n);
		if (!k.black)
		{
			k.x = 0.611f - kWhiteW * (white + 0.5f);
			whiteX[n - kLowest] = k.x;
			white++;
		}
	}
	for (int n = kLowest; n <= kHighest; n++)
	{
		Key& k = m_Keys[n - kLowest];
		if (k.black) k.x = m_Keys[n - 1 - kLowest].x - kWhiteW * 0.5f;	//左どなりの白鍵との間
	}

	m_Shader.Create("shader/kosenjouVS.hlsl", "shader/pianoPS.hlsl");
	Build();
	m_Ready = true;
}

void GrandPiano::Build()
{
	const std::vector<Vector2> outer = Outline();
	const std::vector<Vector2> inner = Inset(outer, kRimThick);
	const std::vector<Vector2> plate = Inset(inner, 0.03f);

	ProcMesh ebony, wood, gold, steel, felt, lid, wkey, bkey;

	//銅（黒）
	AddWall(ebony, outer, kRimBottom, kRimTop, true);
	AddWall(ebony, inner, kRimBottom + 0.08f, kRimTop, false);
	AddRing(ebony, outer, inner, kRimTop);
	AddCap(ebony, outer, kRimBottom, false);
	Box(ebony, Vector3(0.0f, 0.66f, 0.09f), Vector3(1.49f, 0.08f, 0.20f));		//鍵盤の下の台
	Box(ebony, Vector3(0.0f, 0.69f, 0.172f), Vector3(1.25f, 0.04f, 0.012f));	//前の板
	Box(ebony, Vector3(0.685f, 0.72f, 0.085f), Vector3(0.12f, 0.10f, 0.20f));	//腕木（左）
	Box(ebony, Vector3(-0.685f, 0.72f, 0.085f), Vector3(0.12f, 0.10f, 0.20f));	//腕木（右）
	Box(ebony, Vector3(0.0f, 0.79f, -0.005f), Vector3(1.25f, 0.12f, 0.02f));	//鍵盤のふた（開いている）
	Box(ebony, Vector3(0.0f, 1.13f, -0.26f), Vector3(0.82f, 0.30f, 0.012f), -0.25f);	//譜面台（うしろへ傾ける）
	//脚 3 本（下が細い）と、ペダルの柱
	const Vector3 legs[3] = { { 0.62f, 0.0f, 0.02f }, { -0.62f, 0.0f, 0.02f }, { 0.42f, 0.0f, -1.62f } };
	for (const Vector3& l : legs)
	{
		Cyl(ebony, l + Vector3(0.0f, 0.03f, 0.0f), 0.04f, 0.60f, 1.35f);
		gold.AddSphere(Matrix::CreateScale(0.06f) * Matrix::CreateTranslation(l + Vector3(0.0f, 0.03f, 0.0f)), kWhite, 10, 6);
	}
	Box(ebony, Vector3(0.06f, 0.32f, -0.05f), Vector3(0.03f, 0.50f, 0.03f));
	Box(ebony, Vector3(-0.06f, 0.32f, -0.05f), Vector3(0.03f, 0.50f, 0.03f));
	Box(ebony, Vector3(0.0f, 0.08f, -0.04f), Vector3(0.22f, 0.05f, 0.08f));
	for (float x : { -0.06f, 0.0f, 0.06f }) Box(gold, Vector3(x, 0.075f, 0.02f), Vector3(0.03f, 0.012f, 0.07f));	//ペダル
	//ふた棒：ふたの下の面まで（ふたは回ると内側へ寄るので、「ふたのどこを支えるか」から場所を決める）
	{
		const float a = lidAngle * kPi / 180.0f;
		const float d = 1.0f;	//ちょうつがいから、ふたにそって何 m の所を支えるか（ふたの幅はここで約 1.17）
		const float x = kHalfW - d * std::cos(a), z = -0.90f;
		const float yTop = kHingeY + d * std::sin(a);
		Cyl(ebony, Vector3(x, 0.80f, z), 0.008f, yTop - 0.80f - 0.012f, 1.0f, 8);	//フレームの上から、ふたの裏まで
	}
	//椅子
	Box(ebony, Vector3(0.0f, 0.50f, 0.62f), Vector3(0.60f, 0.08f, 0.36f));
	for (float x : { -0.27f, 0.27f }) for (float z : { 0.47f, 0.77f }) Box(ebony, Vector3(x, 0.23f, z), Vector3(0.04f, 0.46f, 0.04f));

	//中：響板・フレーム・弦・フェルト
	AddCap(wood, inner, kRimBottom + 0.08f, true);
	AddCap(gold, plate, 0.80f, true);
	for (int s = 0; s < 120; s++)
	{
		const float x = 0.62f - s * 0.0105f;
		const float len = 1.75f - 1.25f * std::pow(s / 119.0f, 0.8f);	//低音（左）ほど長い
		Box(steel, Vector3(x, 0.85f, -0.22f - len * 0.5f), Vector3(0.0016f, 0.0016f, len));
	}
	Box(felt, Vector3(0.0f, 0.84f, -0.20f), Vector3(1.26f, 0.03f, 0.06f));

	//ふた
	{
		std::vector<Vector2> lp = outer;
		for (Vector2& q : lp) q.x -= kHalfW;
		AddCap(lid, lp, kLidThick, true);
		AddCap(lid, lp, 0.0f, false);
		AddWall(lid, lp, 0.0f, kLidThick, true);
	}

	//鍵盤一本　上の面がy=0, 手前の端がz=0
	Box(wkey, Vector3(0.0f, -0.011f, -0.075f), Vector3(kWhiteW - 0.0012f, 0.022f, 0.15f));
	Box(bkey, Vector3(0.0f, -0.006f, -0.0475f), Vector3(0.0125f, 0.012f, 0.095f));

	ProcMesh* src[PartCount] = { &ebony, &wood, &gold, &steel, &felt };
	for (int p = 0; p < PartCount; p++) { m_Parts[p].v = src[p]->vertices; m_Parts[p].i = src[p]->indices; m_Parts[p].Upload(); }
	m_Lid.v = lid.vertices; m_Lid.i = lid.indices; m_Lid.Upload();
	m_WhiteKey.v = wkey.vertices; m_WhiteKey.i = wkey.indices; m_WhiteKey.Upload();
	m_BlackKey.v = bkey.vertices; m_BlackKey.i = bkey.indices; m_BlackKey.Upload();
}

Matrix GrandPiano::LidWorld() const
{
	//ちょうつがい（左のはし・胴の上）で、右側を持ち上げる
	return Matrix::CreateRotationZ(-lidAngle * kPi / 180.0f) * Matrix::CreateTranslation(kHalfW, kHingeY, 0.0f) * m_World;
}

Matrix GrandPiano::KeyWorld(int index) const
{
	const Key& k = m_Keys[index];
	const float top = k.black ? kBlackTop : kWhiteTop;
	const float front = k.black ? kBlackFront : kWhiteFront;
	//奥の支点で回す（手前が沈む）
	return Matrix::CreateTranslation(0.0f, 0.0f, front - kKeyPivotZ)
		* Matrix::CreateRotationX(k.angle)
		* Matrix::CreateTranslation(k.x, top, kKeyPivotZ)
		* m_World;
}

void GrandPiano::Update(float dt)
{
	for (Key& k : m_Keys)
	{
		if (k.down)
		{
			//押した時：とても速く沈む（強いほど速い）
			const float follow = 1.0f - std::exp(-dt * 180.0f * k.speed);
			k.angle += (kPressAngle - k.angle) * follow;
		}
		else
		{
			//離した時：ばねで戻る
			const float follow = 1.0f - std::exp(-dt * 45.0f);
			k.angle += (0.0f - k.angle) * follow;
		}
	}
}

void GrandPiano::Press(int note, float velocity01)
{
	if (note < kLowest || note > kHighest) return;
	Key& k = m_Keys[note - kLowest];
	k.down = true;
	k.speed = 0.5f + std::clamp(velocity01, 0.0f, 1.0f);
}

void GrandPiano::Release(int note)
{
	if (note < kLowest || note > kHighest) return;
	m_Keys[note - kLowest].down = false;
}

Vector3 GrandPiano::KeyTop(int note) const
{
	note = std::clamp(note, kLowest, kHighest);
	const Key& k = m_Keys[note - kLowest];
	const float top = k.black ? kBlackTop : kWhiteTop;
	const float z = k.black ? 0.06f : 0.10f;
	return Vector3::Transform(Vector3(k.x, top, z), m_World);
}

Vector3 GrandPiano::LidTip() const
{
	//ふたの中で一番高くなるのは、右（−x）のはしの真ん中あたり
	return Vector3::Transform(Vector3(-2.0f * kHalfW + 0.25f, kLidThick, -0.9f), LidWorld());
}

Vector3 GrandPiano::Center() const
{
	return Vector3::Transform(Vector3(0.0f, kRimTop, -0.95f), m_World);
}

void GrandPiano::SetMat(const Mat& m)
{
	//pianoPS.hlsl への渡し方：Diffuse.rgb 地の色、Diffuse.a 金属か
	//  Specular：x ざらざら、y 透明な塗り、z 塗りのざらざら、w 指のあと。Ambient.w = 1：足元を暗くする
	MATERIAL mat = {};
	mat.Diffuse = Color(m.color.x, m.color.y, m.color.z, m.metallic);
	mat.Ambient = Color(1.0f, 1.0f, 1.0f, 1.0f);
	mat.Specular = Color(m.rough, m.coat, m.coatRough, m.smudge);
	mat.Emission = Color(0.0f, 0.0f, 0.0f, 0.0f);
	mat.TextureEnable = FALSE;
	Renderer::SetMaterial(mat);
}

void GrandPiano::DrawPart(Part& p, const Matrix& world)
{
	if (p.count == 0) return;
	Matrix w = world;
	Renderer::SetWorldMatrix(&w);
	ID3D11DeviceContext* dc = Renderer::GetDeviceContext();
	dc->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
	p.vb.SetGPU();
	p.ib.SetGPU();
	dc->DrawIndexed(p.count, 0, 0);
}

void GrandPiano::Draw()
{
	if (!m_Ready) return;
	m_Shader.SetGPU();
	auto mat = [](const MatDef& d) { return Mat{ Vector3(d.r, d.g, d.b), d.metallic, d.rough, d.coat, d.coatRough, d.smudge }; };
	const MatDef* defs[PartCount] = { &kEbony, &kWood, &kGold, &kSteel, &kFelt };
	for (int p = 0; p < PartCount; p++)
	{
		SetMat(mat(*defs[p]));
		DrawPart(m_Parts[p], m_World);
	}
	SetMat(mat(kEbony));
	DrawPart(m_Lid, LidWorld());

	SetMat(mat(kIvory));
	for (int i = 0; i < kKeyCount; i++) if (!m_Keys[i].black) DrawPart(m_WhiteKey, KeyWorld(i));
	SetMat(mat(kBlackKey));
	for (int i = 0; i < kKeyCount; i++) if (m_Keys[i].black) DrawPart(m_BlackKey, KeyWorld(i));
}

void GrandPiano::DrawShape()
{
	if (!m_Ready) return;
	for (int p = 0; p < PartCount; p++) DrawPart(m_Parts[p], m_World);
	DrawPart(m_Lid, LidWorld());
}