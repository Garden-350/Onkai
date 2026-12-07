#include "Kosenjou.h"
#include "ProcMesh.h"
#include "StaticMesh.h"
#include "Renderer.h"
#include "Camera.h"
#include <algorithm>
#include <cmath>
#undef max
#undef min

using namespace DirectX::SimpleMath;

namespace
{
	constexpr float kPi = 3.14159265f;

	// ---- いじりやすい数字 ----
	const Vector3 kTravelerXZ(260.0f, 0.0f, 40.0f);		// 旅人の立つ所（x, z）。左右を入れかえると x が反対になる
	const Vector3 kCityCenter(-380.0f, 0.0f, 560.0f);	// 魔法都市の真ん中（x, z）
	const Vector3 kShadowCenter(0.0f, Kosenjou::kGroundY, 300.0f);	// 影の範囲の真ん中（地面の絵の真ん中にも使う）
	// 影がほしい範囲の箱（12/1）：この箱がちょうど入るように、毎フレーム光のカメラを合わせる
	//   狭いほど影がくっきり。画面の外まで広げると、そのぶん影がぼやける
	const Vector3 kShadowBoxMin(-900.0f, Kosenjou::kGroundY - 30.0f, -380.0f);
	const Vector3 kShadowBoxMax(900.0f, Kosenjou::kGroundY + 720.0f, 1150.0f);	// 高さは塔・城のてっぺんまで
	constexpr int kShadowMapSize = 4096;				// 影の絵の大きさ（大きいほどくっきり。4096 で 64MB）
	constexpr float kShadowStrength = 1.0f;			// 影の濃さ（1 = 日なたの光が全部さえぎられる）
	constexpr float kAmbientScale = 0.6f;				// まわりの光（空の明るさ）の強さ。小さいほど影が濃い（映画っぽい明暗）
	constexpr float kSunPower = 1.45f;				// 太陽の光の強さ
	constexpr int kFlowerCount = 4000;				// 花の数
	constexpr int kGrassCount = 7000;				// 草の数
	constexpr bool kFlowerShadow = true;			// 花と草も影を落とすか（12/1。false で前と同じ）
	const Color kSoil(0.34f, 0.31f, 0.22f, 1.0f);	// 地面の色（絵を貼っていない時）

	// ---- 夜（12/1） ----
	constexpr float kMoonPower = 2.95f;						// 月の光の強さ（前は 0.55）
	const Vector3 kNightAmbient(0.045f, 0.055f, 0.095f);	// 夜のまわりの明るさの下限（真っ暗にならないように）
	// 篝火の場所（x, z）。左右の入れかえで一緒に反対側へ行く。消すのは SetBuiltIn(BuiltIn::Lamps, false)
	const Vector2 kBraziers[] =
	{
		Vector2(-330.0f, -180.0f), Vector2(380.0f, -40.0f), Vector2(-140.0f, 230.0f),
		Vector2(540.0f, 330.0f), Vector2(120.0f, 480.0f),
	};
	constexpr float kBrazierHeight = 70.0f;		// 篝火の柱の高さ
	constexpr float kBrazierPower = 3.0f;		// 篝火の明るさ
	constexpr float kBrazierRadius = 380.0f;	// 篝火の光が届く距離
	constexpr float kTorchPower = 2.5f;			// 城のたいまつの明るさ（AddModelLight の色に掛ける）
	constexpr float kTorchFlame = 9.0f;			// たいまつの炎の大きさ（高さはこの約 2.7 倍）
	constexpr float kBrazierFlame = 26.0f;		// 篝火の炎の大きさ
	const Color kFireColor(1.0f, 0.55f, 0.22f, 1.0f);

	// 決まった順番の乱数（毎回同じ並びになる）
	struct Rng
	{
		unsigned int s;
		explicit Rng(unsigned int seed) : s(seed) {}
		float Next() { s = s * 1664525u + 1013904223u; return (float)((s >> 8) & 0xFFFFFF) / 16777216.0f; }	// 0〜1
		float Range(float a, float b) { return a + (b - a) * Next(); }
	};

	float Smooth(float a, float b, float x)
	{
		float t = std::clamp((x - a) / (b - a), 0.0f, 1.0f);
		return t * t * (3.0f - 2.0f * t);
	}
	Vector3 Lerp3(const Vector3& a, const Vector3& b, float t) { return a + (b - a) * t; }
	Vector4 V4(const Vector3& v, float w = 0.0f) { return Vector4(v.x, v.y, v.z, w); }

	// 太陽の高さ（-1〜1）ごとの、空のてっぺんと地平線の色。間はなめらかにつなぐ
	struct SkyKey { float elev; Vector3 zenith; Vector3 horizon; };
	const SkyKey kSkyKeys[] =
	{
		{ -0.30f, Vector3(0.005f, 0.008f, 0.025f), Vector3(0.012f, 0.018f, 0.045f) },	// 真夜中
		{ -0.10f, Vector3(0.030f, 0.040f, 0.120f), Vector3(0.100f, 0.080f, 0.180f) },	// 夜明け前・日暮れ後（紫）
		{  0.00f, Vector3(0.120f, 0.140f, 0.320f), Vector3(0.950f, 0.420f, 0.180f) },	// 日の出・日の入り（地平線が赤い）
		{  0.08f, Vector3(0.220f, 0.320f, 0.620f), Vector3(1.000f, 0.620f, 0.320f) },	// 朝日・夕日（金色）
		{  0.25f, Vector3(0.200f, 0.400f, 0.800f), Vector3(0.750f, 0.800f, 0.880f) },	// 朝・夕方
		{  0.60f, Vector3(0.160f, 0.380f, 0.820f), Vector3(0.620f, 0.780f, 0.950f) },	// 昼
	};
	void SkyColors(float elev, Vector3& zenith, Vector3& horizon)
	{
		const int n = (int)(sizeof(kSkyKeys) / sizeof(kSkyKeys[0]));
		if (elev <= kSkyKeys[0].elev) { zenith = kSkyKeys[0].zenith; horizon = kSkyKeys[0].horizon; return; }
		for (int i = 0; i + 1 < n; i++)
		{
			if (elev <= kSkyKeys[i + 1].elev)
			{
				float t = Smooth(kSkyKeys[i].elev, kSkyKeys[i + 1].elev, elev);
				zenith = Lerp3(kSkyKeys[i].zenith, kSkyKeys[i + 1].zenith, t);
				horizon = Lerp3(kSkyKeys[i].horizon, kSkyKeys[i + 1].horizon, t);
				return;
			}
		}
		zenith = kSkyKeys[n - 1].zenith;
		horizon = kSkyKeys[n - 1].horizon;
	}

	// 地面の上に立てる行列（x, z の所の地面の高さに置く）
	Matrix OnGround(float x, float z, float lift = 0.0f)
	{
		return Matrix::CreateTranslation(x, Kosenjou::GroundHeight(x, z) + lift, z);
	}
}

// 丘（12/7）：ピアノを置く所を少し高く。GroundHeight に足す
static float HillBump(float x, float z)
{
	float dx = x - Kosenjou::kHillX, dz = z - Kosenjou::kHillZ;
	return Kosenjou::kHillHeight * std::exp(-(dx * dx + dz * dz) / (2.0f * Kosenjou::kHillRadius * Kosenjou::kHillRadius));
}
// 丘のてっぺんの近く（ピアノの足元）か：花と草を生やさない
static bool NearHill(float x, float z)
{
	float dx = x - Kosenjou::kHillX, dz = z - Kosenjou::kHillZ;
	return dx * dx + dz * dz < Kosenjou::kHillKeepOut * Kosenjou::kHillKeepOut;
}

// 地面の高さ：ゆるい起伏。cos と |x| だけ使って左右対称にしてある（左右を入れかえても物が浮かない）
float Kosenjou::GroundHeight(float x, float z)
{
	float ax = std::fabs(x);
	return kGroundY
		+ 14.0f * std::cos(ax * 0.0045f) * std::sin(z * 0.0032f + 0.6f)
		+ 6.0f * std::cos(ax * 0.012f + z * 0.009f)
		+ 0.012f * std::max(0.0f, z - 600.0f)	// 奥ほど少し高く（地平線が見えすぎないように）
		+ HillBump(x, z);	// 丘（12/7）
}

Vector3 Kosenjou::TravelerPos()
{
	return Vector3(kTravelerXZ.x, GroundHeight(kTravelerXZ.x, kTravelerXZ.z), kTravelerXZ.z);
}

void Kosenjou::Init()
{
	m_Shadow.Init(kShadowMapSize);
	m_Sky.Init();
	m_LitShader.Create("shader/kosenjouVS.hlsl", "shader/kosenjouPS.hlsl");
	m_FlowerShader.Create("shader/kosenjouFlowerVS.hlsl", "shader/kosenjouPS.hlsl");
	m_ShadowShader.Create("shader/kosenjouShadowVS.hlsl", "shader/kosenjouShadowPS.hlsl");
	m_FireShader.Create("shader/kosenjouFireVS.hlsl", "shader/kosenjouFirePS.hlsl");
	m_FlowerShadowShader.Create("shader/kosenjouFlowerShadowVS.hlsl", "shader/kosenjouShadowPS.hlsl");

	// 定数バッファ（b7）：毎フレーム UpdateSubresource で書きかえる
	D3D11_BUFFER_DESC bd = {};
	bd.ByteWidth = sizeof(KosenjouCB);
	bd.Usage = D3D11_USAGE_DEFAULT;
	bd.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
	Renderer::GetDevice()->CreateBuffer(&bd, nullptr, m_CBuffer.GetAddressOf());

	BuildGround();
	//BuildTraveler();
	BuildWeapons();
	BuildRuins();
	BuildCity();
	BuildFlowers();
	BuildGrass();
	BuildLamps();
}

void Kosenjou::Uninit()
{
	m_Shadow.Uninit();
	m_CBuffer.Reset();
	m_Models.clear();
	m_ShadowCasters.clear();
	m_DrawHooks.clear();
	m_ExtraLights.clear();
}

// ============================================================
// 差し替え：モデル・地面の絵
// ============================================================
int Kosenjou::AddModel(const ModelDesc& desc)
{
	StaticMesh mesh;
	mesh.Load(desc.file, desc.texDir);
	if (mesh.GetSubsets().empty())
	{
		OutputDebugStringA(("[Kosenjou] モデルが読めません: " + desc.file + "\n").c_str());
		return -1;
	}
	auto model = std::make_unique<Model>();
	model->desc = desc;
	model->renderer.Init(mesh);
	model->subsets = mesh.GetSubsets();
	model->materials = mesh.GetMaterials();
	model->textures = mesh.GetTextures();

	if (!desc.texture.empty())
	{
		model->textures.clear();
		for (size_t i = 0; i < model->materials.size(); i++)
		{
			auto tex = std::make_unique<Texture>();
			if (tex->Load(desc.texture))
			{
				model->materials[i].TextureEnable = TRUE;
				model->textures.push_back(std::move(tex));
			}
			else
			{
				model->textures.push_back(nullptr);
			}
		}
	}

	m_Models.push_back(std::move(model));
	return (int)m_Models.size() - 1;
}

void Kosenjou::AddModelLight(int id, const Vector3& localPos, const Color& color, float radius)
{
	if (id < 0 || id >= (int)m_Models.size()) return;
	m_ModelLights.push_back({ id, localPos, color, radius });
}

void Kosenjou::PlaceModel(int id, const Vector3& pos, const Vector3& rotation, float scale, bool onGround)
{
	if (id < 0 || id >= (int)m_Models.size()) return;
	float y = onGround ? GroundHeight(pos.x, pos.z) + pos.y : pos.y;
	Matrix world = Matrix::CreateScale(scale)
		* Matrix::CreateFromYawPitchRoll(rotation.y, rotation.x, rotation.z)
		* Matrix::CreateTranslation(pos.x, y, pos.z);
	m_Models[id]->placements.push_back(world);
}

void Kosenjou::ScatterModel(int id, int count, float rMin, float rMax, float scaleMin, float scaleMax, float tilt, unsigned int seed)
{
	Rng rng(seed);
	Vector3 c = TravelerPos();
	for (int i = 0; i < count; i++)
	{
		float a = rng.Range(0.0f, kPi * 2.0f), r = rng.Range(rMin, rMax);
		Vector3 pos(c.x + std::cos(a) * r, 0.0f, c.z + std::sin(a) * r * 0.8f);
		Vector3 rot(rng.Range(-tilt, tilt), rng.Range(0.0f, kPi * 2.0f), rng.Range(-tilt, tilt));
		PlaceModel(id, pos, rot, rng.Range(scaleMin, scaleMax), true);
	}
}

bool Kosenjou::SetGroundTexture(const std::string& file, float worldSize)
{
	m_HasGroundTex = m_GroundTex.Load(file);
	if (m_HasGroundTex) m_GroundTexSize = std::max(1.0f, worldSize);
	return m_HasGroundTex;
}

// ============================================================
// 形を作る
// ============================================================
void Kosenjou::BuildGround()
{
	// 細かい網目の地面（影がきれいに乗るように、起伏のある板）
	ProcMesh mesh;
	const int nx = 90, nz = 90;
	const float x0 = -1600.0f, x1 = 1600.0f, z0 = -700.0f, z1 = 2600.0f;
	Rng rng(7);
	for (int iz = 0; iz <= nz; iz++)
	{
		for (int ix = 0; ix <= nx; ix++)
		{
			float x = x0 + (x1 - x0) * ix / nx;
			float z = z0 + (z1 - z0) * iz / nz;
			float h = GroundHeight(x, z);
			// 法線：となりの高さの差から
			float e = 4.0f;
			Vector3 n(GroundHeight(x - e, z) - GroundHeight(x + e, z), 2.0f * e, GroundHeight(x, z - e) - GroundHeight(x, z + e));
			n.Normalize();
			// 色のまだら（乾いた土と、うすい草の色）。kSoil で割って「1 のまわり」にしておく
			//   → 絵を貼っていない時は kSoil を掛けて土の色、絵を貼った時は絵の色にうっすらまだらが乗る
			float t = 0.5f + 0.5f * std::sin(x * 0.013f + std::cos(z * 0.011f) * 2.0f) * std::cos(z * 0.017f);
			Vector3 soil(0.36f, 0.30f, 0.22f), grass(0.30f, 0.36f, 0.20f);
			Vector3 c = Lerp3(soil, grass, t) * rng.Range(0.9f, 1.05f);
			c = Vector3(c.x / kSoil.x, c.y / kSoil.y, c.z / kSoil.z);
			// 絵の場所（uv）：1000 ユニットで 1。真ん中は (0, 影の範囲の真ん中)。奥が絵の上
			Vector2 uv(x / 1000.0f, (kShadowCenter.z - z) / 1000.0f);
			mesh.AddVertex(Vector3(x, h, z), n, Color(c.x, c.y, c.z, 0.0f), uv);
		}
	}
	for (int iz = 0; iz < nz; iz++)
		for (int ix = 0; ix < nx; ix++)
		{
			unsigned int i0 = iz * (nx + 1) + ix;
			unsigned int i1 = i0 + (nx + 1);
			mesh.AddQuadIdx(i0, i1, i1 + 1, i0 + 1);
		}
	mesh.Build(m_Ground.vb, m_Ground.ib);
	m_Ground.count = (unsigned int)mesh.indices.size();
}

void Kosenjou::BuildTraveler()
{
	// 旅人：マント（円すい）＋頭（球）＋フード＋地面に立てた剣。シルエットで見せる形
	ProcMesh mesh;
	Vector3 p = TravelerPos();
	const Color cloak(0.32f, 0.07f, 0.08f, 0.0f);	// えんじ色のマント
	const Color dark(0.10f, 0.09f, 0.10f, 0.0f);
	const Color skin(0.85f, 0.70f, 0.60f, 0.0f);
	const Color steel(0.70f, 0.72f, 0.76f, 0.0f);

	// マント（すそが広い）
	mesh.AddCylinder(Matrix::CreateScale(70.0f, 82.0f, 62.0f) * Matrix::CreateTranslation(p), cloak, 18, 0.30f);
	// 肩から上
	mesh.AddCylinder(Matrix::CreateScale(30.0f, 14.0f, 26.0f) * Matrix::CreateTranslation(p + Vector3(0, 80, 0)), cloak, 14, 0.6f);
	// 頭とフード
	mesh.AddSphere(Matrix::CreateScale(24.0f) * Matrix::CreateTranslation(p + Vector3(0, 102, -2)), skin);
	mesh.AddSphere(Matrix::CreateScale(28.0f, 30.0f, 28.0f) * Matrix::CreateTranslation(p + Vector3(0, 106, 2)), dark);
	mesh.AddCone(Matrix::CreateScale(20.0f, 16.0f, 20.0f) * Matrix::CreateRotationX(0.5f) * Matrix::CreateTranslation(p + Vector3(0, 112, 10)), dark);
	// マントのすそ（後ろになびく布）
	mesh.AddPlane(Matrix::CreateScale(50.0f, 60.0f, 1.0f) * Matrix::CreateRotationX(-0.35f) * Matrix::CreateTranslation(p + Vector3(-6, 40, 30)), cloak);
	// 右手で地面に立てた剣
	Vector3 s = p + Vector3(-36.0f, 0.0f, -10.0f);
	Matrix tilt = Matrix::CreateRotationZ(0.08f);
	mesh.AddBox(Matrix::CreateScale(3.5f, 72.0f, 1.2f) * tilt * Matrix::CreateTranslation(s + Vector3(0, 30, 0)), steel);	// 刃
	mesh.AddBox(Matrix::CreateScale(18.0f, 3.0f, 3.0f) * tilt * Matrix::CreateTranslation(s + Vector3(-5, 67, 0)), dark);	// つば
	mesh.AddBox(Matrix::CreateScale(3.0f, 14.0f, 3.0f) * tilt * Matrix::CreateTranslation(s + Vector3(-6, 75, 0)), dark);	// 持つ所

	mesh.Build(m_Traveler.vb, m_Traveler.ib);
	m_Traveler.count = (unsigned int)mesh.indices.size();
}

void Kosenjou::BuildWeapons()
{
	// 古戦場の武器：刺さった剣・槍・ぼろぼろの旗。旅人のまわりに散らばる
	ProcMesh mesh;
	Rng rng(2024);
	Vector3 c = TravelerPos();
	const Color steel(0.58f, 0.60f, 0.64f, 0.0f);
	const Color rust(0.45f, 0.32f, 0.24f, 0.0f);
	const Color wood(0.30f, 0.22f, 0.15f, 0.0f);

	// 剣
	for (int i = 0; i < 22; i++)
	{
		float a = rng.Range(0.0f, kPi * 2.0f), r = rng.Range(70.0f, 420.0f);
		float x = c.x + std::cos(a) * r, z = c.z + std::sin(a) * r * 0.8f;
		float len = rng.Range(40.0f, 70.0f);
		Matrix rot = Matrix::CreateRotationZ(rng.Range(-0.45f, 0.45f)) * Matrix::CreateRotationX(rng.Range(-0.35f, 0.35f)) * Matrix::CreateRotationY(rng.Range(0.0f, kPi));
		Matrix at = OnGround(x, z);
		Color col = (rng.Next() < 0.4f) ? rust : steel;
		mesh.AddBox(Matrix::CreateScale(3.0f, len, 1.0f) * Matrix::CreateTranslation(0, len * 0.5f - 8.0f, 0) * rot * at, col);	// 刃（少し埋まっている）
		mesh.AddBox(Matrix::CreateScale(15.0f, 2.5f, 2.5f) * Matrix::CreateTranslation(0, len - 8.0f, 0) * rot * at, wood);
		mesh.AddBox(Matrix::CreateScale(2.5f, 11.0f, 2.5f) * Matrix::CreateTranslation(0, len - 2.0f, 0) * rot * at, wood);
	}
	// 槍（長くて、大きく傾いている）
	for (int i = 0; i < 9; i++)
	{
		float a = rng.Range(0.0f, kPi * 2.0f), r = rng.Range(120.0f, 500.0f);
		float x = c.x + std::cos(a) * r, z = c.z + std::sin(a) * r * 0.8f;
		float len = rng.Range(150.0f, 210.0f);
		Matrix rot = Matrix::CreateRotationZ(rng.Range(-0.7f, 0.7f)) * Matrix::CreateRotationX(rng.Range(-0.4f, 0.4f));
		Matrix at = OnGround(x, z);
		mesh.AddCylinder(Matrix::CreateScale(3.5f, len, 3.5f) * Matrix::CreateTranslation(0, -10.0f, 0) * rot * at, wood, 6, 1.0f);
		mesh.AddCone(Matrix::CreateScale(7.0f, 18.0f, 3.0f) * Matrix::CreateTranslation(0, len - 10.0f, 0) * rot * at, steel, 4);
		// ぼろぼろの旗（3 本に 1 本）
		if (i % 3 == 0)
		{
			Color flag = (i % 2 == 0) ? Color(0.55f, 0.12f, 0.10f, 0.0f) : Color(0.15f, 0.20f, 0.45f, 0.0f);
			mesh.AddPlane(Matrix::CreateScale(42.0f, 30.0f, 1.0f) * Matrix::CreateTranslation(22.0f, len - 40.0f, 0) * rot * at, flag);
		}
	}
	mesh.Build(m_Weapons.vb, m_Weapons.ib);
	m_Weapons.count = (unsigned int)mesh.indices.size();
}

void Kosenjou::BuildRuins()
{
	// 古戦場のがれき：折れた柱・倒れた柱・石
	ProcMesh mesh;
	Rng rng(4096);
	Vector3 c = TravelerPos();
	const Color stone(0.62f, 0.60f, 0.56f, 0.0f);

	// 折れた柱と、倒れた柱
	for (int i = 0; i < 4; i++)
	{
		float a = rng.Range(0.0f, kPi * 2.0f), r = rng.Range(180.0f, 480.0f);
		float x = c.x + std::cos(a) * r, z = c.z + std::sin(a) * r + 80.0f;
		float h = rng.Range(50.0f, 140.0f), w = rng.Range(36.0f, 50.0f);
		mesh.AddCylinder(Matrix::CreateScale(w, h, w) * OnGround(x, z, -4.0f), stone, 12, 0.92f);
		mesh.AddBox(Matrix::CreateScale(w * 1.3f, 10.0f, w * 1.3f) * OnGround(x, z, 1.0f), stone);	// 台
	}
	{
		float x = c.x - 160.0f, z = c.z + 170.0f;
		mesh.AddCylinder(Matrix::CreateScale(40.0f, 170.0f, 40.0f) * Matrix::CreateRotationZ(kPi * 0.5f) * Matrix::CreateRotationY(0.4f) * OnGround(x, z, 18.0f), stone, 12, 0.95f);
	}
	// 石
	for (int i = 0; i < 30; i++)
	{
		float x = rng.Range(-900.0f, 900.0f), z = rng.Range(-250.0f, 900.0f);
		float s = rng.Range(8.0f, 30.0f);
		mesh.AddSphere(Matrix::CreateScale(s * 1.4f, s * 0.7f, s) * Matrix::CreateRotationY(rng.Range(0.0f, kPi)) * OnGround(x, z, s * 0.1f), stone, 8, 5);
	}

	mesh.Build(m_Ruins.vb, m_Ruins.ib);
	m_Ruins.count = (unsigned int)mesh.indices.size();
}

void Kosenjou::BuildCity()
{
	// 魔法都市：とがった屋根の塔がたくさん。窓と、宙に浮かぶ輪・水晶が、夕方〜夜に光る（色の a = 1 が光る所）
	ProcMesh mesh;
	Rng rng(99);
	const Color wall(0.72f, 0.74f, 0.82f, 0.0f);
	const Color roof(0.25f, 0.30f, 0.52f, 0.0f);
	const Color window(1.0f, 0.78f, 0.45f, 1.0f);	// 光る窓
	const Color magic(0.45f, 0.85f, 1.0f, 1.0f);	// 光る魔法（水色）

	auto tower = [&](float x, float z, float radius, float height, int windows)
		{
			Matrix at = OnGround(x, z, -10.0f);
			mesh.AddCylinder(Matrix::CreateScale(radius * 2.0f, height, radius * 2.0f) * at, wall, 12, 0.85f);
			mesh.AddCone(Matrix::CreateScale(radius * 2.4f, radius * 3.5f, radius * 2.4f) * Matrix::CreateTranslation(0, height, 0) * at, roof, 12);
			// 窓：塔の表面の、ばらばらの高さ・向きに小さな箱
			for (int w = 0; w < windows; w++)
			{
				float a = rng.Range(0.0f, kPi * 2.0f);
				float y = rng.Range(height * 0.15f, height * 0.85f);
				float rr = radius * (1.0f - 0.15f * (y / height));	// 上ほど細いので
				Matrix m = Matrix::CreateScale(4.0f, 8.0f, 2.0f) * Matrix::CreateRotationY(-a + kPi * 0.5f) * Matrix::CreateTranslation(std::cos(a) * rr, y, std::sin(a) * rr) * at;
				mesh.AddBox(m, window);
			}
		};

	// 真ん中の大きな塔と、まわりに浮かぶ輪
	tower(kCityCenter.x, kCityCenter.z, 48.0f, 560.0f, 24);
	{
		Matrix at = OnGround(kCityCenter.x, kCityCenter.z);
		for (int ring = 0; ring < 2; ring++)
		{
			float rr = 110.0f + ring * 45.0f, y = 380.0f + ring * 70.0f;
			for (int i = 0; i < 28; i++)
			{
				float a = kPi * 2.0f * i / 28.0f;
				mesh.AddBox(Matrix::CreateScale(16.0f, 3.0f, 4.0f) * Matrix::CreateRotationY(-a + kPi * 0.5f) * Matrix::CreateTranslation(std::cos(a) * rr, y, std::sin(a) * rr) * at, magic);
			}
		}
	}
	// まわりの塔
	for (int i = 0; i < 26; i++)
	{
		float a = rng.Range(0.0f, kPi * 2.0f), r = rng.Range(90.0f, 330.0f);
		float x = kCityCenter.x + std::cos(a) * r, z = kCityCenter.z + std::sin(a) * r * 0.7f;
		float h = rng.Range(130.0f, 380.0f) * (1.0f - r / 600.0f);
		tower(x, z, rng.Range(18.0f, 34.0f), h, 6 + (int)(h / 50.0f));
	}
	// 浮かぶ水晶（上下に 2 つの円すい）
	for (int i = 0; i < 10; i++)
	{
		float a = rng.Range(0.0f, kPi * 2.0f), r = rng.Range(60.0f, 300.0f);
		float x = kCityCenter.x + std::cos(a) * r, z = kCityCenter.z + std::sin(a) * r * 0.7f;
		float y = rng.Range(260.0f, 520.0f), s = rng.Range(14.0f, 26.0f);
		Matrix at = OnGround(x, z, y);
		mesh.AddCone(Matrix::CreateScale(s, s * 1.6f, s) * at, magic, 6);
		mesh.AddCone(Matrix::CreateScale(s, s * 1.6f, s) * Matrix::CreateRotationX(kPi) * at, magic, 6);
	}
	// 町を囲む城壁
	for (int i = -5; i <= 5; i++)
	{
		float x = kCityCenter.x + i * 60.0f, z = kCityCenter.z - 250.0f + std::fabs((float)i) * 8.0f;
		mesh.AddBox(Matrix::CreateScale(62.0f, 55.0f, 18.0f) * OnGround(x, z, 20.0f), wall);
		if (i % 2 == 0) tower(x, z, 16.0f, 90.0f, 2);
	}

	mesh.Build(m_City.vb, m_City.ib);
	m_City.count = (unsigned int)mesh.indices.size();
}

namespace
{
	// 細い三角の葉（茎・草）を 1 枚：根元は太く、先がとがる
	//   kosenjouFlowerVS.hlsl が「育つ」「風でゆれる」をするので、それに必要な印を頂点に入れる
	//     normal  ：根元の場所（ここを中心に大きくなる）
	//     uv.x    ：0 = 茎・草、1 = 花びら
	//     uv.y    ：茎の高さ（花びらの真ん中がある高さ）
	//     color.a ：咲く順番（0 = 早い、1 = 遅い）
	void AddBlade(ProcMesh& mesh, const Vector3& base, float h, float w, float yaw, float lean, const Color& col, float seed)
	{
		Vector3 side(std::cos(yaw) * w, 0, std::sin(yaw) * w);
		Vector3 tip = base + Vector3(std::cos(yaw + 1.57f) * lean, h, std::sin(yaw + 1.57f) * lean);
		Color c = col; c.w = seed;
		unsigned int a = mesh.AddVertex(base - side, base, c, Vector2(0, h));
		unsigned int b = mesh.AddVertex(base + side, base, c, Vector2(0, h));
		unsigned int t = mesh.AddVertex(tip, base, c, Vector2(0, h));
		mesh.AddTri(a, b, t);
	}
}

void Kosenjou::BuildGrass()
{
	ProcMesh mesh;
	Rng rng(17);
	for (int i = 0; i < kGrassCount; i++)
	{
		float x = rng.Range(-1100.0f, 1100.0f), z = rng.Range(-380.0f, 900.0f);
		if (NearHill(x, z)) continue;	// ピアノの足元には生やさない（12/7）
		Vector3 base(x, GroundHeight(x, z), z);
		float seed = rng.Range(0.0f, 0.5f);	// 草は早く生える
		Color g(rng.Range(0.25f, 0.38f), rng.Range(0.42f, 0.55f), rng.Range(0.16f, 0.24f), 0.0f);
		for (int k = 0; k < 3; k++)
			AddBlade(mesh, base + Vector3(rng.Range(-4, 4), 0, rng.Range(-4, 4)), rng.Range(10.0f, 22.0f), 1.4f, rng.Range(0.0f, kPi), rng.Range(-4.0f, 4.0f), g, seed);
	}
	mesh.Build(m_Grass.vb, m_Grass.ib);
	m_Grass.count = (unsigned int)mesh.indices.size();
}

void Kosenjou::BuildFlowers()
{
	// 花：茎 1 枚＋花びら 5 枚＋真ん中。色と大きさは下の数字で変えられる
	ProcMesh mesh;
	Rng rng(31);
	const Color petalColors[] =
	{
		Color(0.96f, 0.95f, 0.92f, 0.0f),	// 白
		Color(1.00f, 0.72f, 0.80f, 0.0f),	// 桃
		Color(1.00f, 0.86f, 0.35f, 0.0f),	// 黄
		Color(0.78f, 0.66f, 1.00f, 0.0f),	// 薄紫
		Color(0.92f, 0.25f, 0.25f, 0.0f),	// 赤
	};
	const int colorCount = (int)(sizeof(petalColors) / sizeof(petalColors[0]));

	// 花
	for (int i = 0; i < kFlowerCount; i++)
	{
		float x = rng.Range(-1000.0f, 1000.0f), z = rng.Range(-380.0f, 800.0f);
		if (NearHill(x, z)) continue;	// ピアノの足元には生やさない（12/7）
		Vector3 base(x, GroundHeight(x, z), z);
		float h = rng.Range(12.0f, 24.0f);
		float seed = rng.Range(0.25f, 1.0f);
		Color stem(0.25f, 0.45f, 0.18f, 0.0f);
		AddBlade(mesh, base, h, 0.9f, rng.Range(0.0f, kPi), 0.0f, stem, seed);

		// 花びら：花の真ん中から外へ 5 枚、少し上を向けて開く
		Color pc = petalColors[(int)(rng.Next() * colorCount) % colorCount];
		pc.w = seed;
		Vector3 head = base + Vector3(0, h, 0);
		float size = rng.Range(3.5f, 6.0f);
		float rot0 = rng.Range(0.0f, kPi * 2.0f);
		for (int k = 0; k < 5; k++)
		{
			float a = rot0 + kPi * 2.0f * k / 5.0f;
			Vector3 out(std::cos(a), 0.45f, std::sin(a));
			Vector3 side(-std::sin(a), 0, std::cos(a));
			unsigned int i0 = mesh.AddVertex(head, base, pc, Vector2(1, h));
			unsigned int i1 = mesh.AddVertex(head + out * size + side * size * 0.45f, base, pc, Vector2(1, h));
			unsigned int i2 = mesh.AddVertex(head + out * size * 1.3f, base, pc, Vector2(1, h));
			unsigned int i3 = mesh.AddVertex(head + out * size - side * size * 0.45f, base, pc, Vector2(1, h));
			mesh.AddQuadIdx(i0, i1, i2, i3);
		}
		// 真ん中（黄色い小さな玉の代わりに、小さな四角）
		Color cc(1.0f, 0.85f, 0.3f, seed);
		unsigned int j0 = mesh.AddVertex(head + Vector3(-1.2f, 0.6f, -1.2f), base, cc, Vector2(1, h));
		unsigned int j1 = mesh.AddVertex(head + Vector3(1.2f, 0.6f, -1.2f), base, cc, Vector2(1, h));
		unsigned int j2 = mesh.AddVertex(head + Vector3(1.2f, 0.6f, 1.2f), base, cc, Vector2(1, h));
		unsigned int j3 = mesh.AddVertex(head + Vector3(-1.2f, 0.6f, 1.2f), base, cc, Vector2(1, h));
		mesh.AddQuadIdx(j0, j1, j2, j3);
	}

	mesh.Build(m_Flowers.vb, m_Flowers.ib);
	m_Flowers.count = (unsigned int)mesh.indices.size();
}

// ============================================================
// 時間 → 光と空の色
// ============================================================
void Kosenjou::UpdateSky(Camera* cam)
{
	// 太陽：6 時に右（東）の地平線から出て、12 時に一番高く、18 時に左（西）へ沈む
	//   少し奥（+z）から照らすので、影は手前（カメラの方）へ伸びる
	float a = (m_Hour - 6.0f) / 12.0f * kPi;
	Vector3 toSun(std::cos(a), std::sin(a) * 0.85f, 0.45f);
	toSun.Normalize();

	// 月：夜の間、左上の奥にある
	Vector3 toMoon(-0.35f, 0.80f, 0.50f);
	toMoon.Normalize();

	// 手でずらす（12/1）：向きを「東西の角度」と「高さの角度」に分けて、それぞれ足してから向きに戻す
	auto offsetDir = [this](const Vector3& d)
		{
			float az = std::atan2(d.z, d.x) + m_SunYaw;
			float el = std::clamp(std::asin(std::clamp(d.y, -1.0f, 1.0f)) + m_SunPitch, -0.6f, 1.55f);
			return Vector3(std::cos(el) * std::cos(az), std::sin(el), std::cos(el) * std::sin(az));
		};
	toSun = offsetDir(toSun);
	toMoon = offsetDir(toMoon);
	if (m_UseMoonDir) toMoon = m_MoonDir;	// 12/7：タイトルが決めた月の向き
	float elev = toSun.y;

	// 太陽の光の強さ（沈むと 0）と色（低いほど赤い）
	float sunK = Smooth(-0.04f, 0.10f, elev);
	m_NightK = 1.0f - Smooth(0.0f, 0.15f, elev);	// 夕日のころから明かりが灯る
	Vector3 warm(1.0f, 0.50f, 0.22f), noon(1.0f, 0.96f, 0.88f);
	Vector3 sunColor = Lerp3(warm, noon, Smooth(0.0f, 0.45f, elev)) * (kSunPower * sunK);
	Vector3 moonColor = Vector3(0.30f, 0.36f, 0.55f) * (kMoonPower * (1.0f - sunK));

	// 影を作る光の向き：太陽が地平線すれすれでも、影が無限に伸びないように少しだけ上から
	Vector3 sunLight(toSun.x, std::max(elev, 0.06f), toSun.z);
	sunLight.Normalize();
	Vector3 toLight = Lerp3(toMoon, sunLight, sunK);
	toLight.Normalize();

	Vector3 zenith, horizon;
	SkyColors(elev, zenith, horizon);
	float golden = std::exp(-((elev - 0.03f) / 0.12f) * ((elev - 0.03f) / 0.12f));	// 朝日・夕日の時だけ 1 に近い
	Vector3 glow = Lerp3(Vector3(1.0f, 0.45f, 0.15f), Vector3(1.0f, 0.95f, 0.85f), Smooth(0.05f, 0.4f, elev));

	m_CB.toLight = V4(toLight);
	m_CB.lightColor = V4(sunColor + moonColor);
	// まわりの光：空の色（昼は青い）なので、影の中はうっすら青くなる。kAmbientScale を下げると影が濃くなる
	m_CB.skyAmbient = V4((zenith * 0.55f + horizon * 0.30f) * kAmbientScale + Vector3(0.015f, 0.015f, 0.025f) + kNightAmbient * (1.0f - sunK));
	m_CB.groundAmbient = V4((Vector3(0.20f, 0.16f, 0.12f) * (0.15f + 0.45f * sunK) + horizon * 0.08f) * kAmbientScale);
	m_CB.fogColor = V4(horizon * 0.85f + zenith * 0.15f, 0.00008f);
	Vector3 camPos = cam->GetPosition();
	m_CB.cameraPos = V4(camPos, 1.0f);
	m_CB.params = Vector4(m_Time, m_Bloom, m_Shadow.GetTexelSize(), kShadowStrength);
	m_CB.rimColor = V4(glow * (2.0f * m_Rim * std::max(sunK, 0.3f)));
	m_CB.glowColor = Vector4(1.0f, 1.0f, 1.0f, 0.15f + 1.6f * (1.0f - Smooth(-0.05f, 0.25f, elev)));
	m_CB.skyZenith = V4(zenith);
	m_CB.skyHorizon = V4(horizon);
	m_CB.sunDir = V4(toSun, elev);
	m_CB.sunGlow = V4(glow, golden);
	m_CB.extra = Vector4(1.0f - Smooth(-0.15f, 0.02f, elev), 1.0f - sunK, m_Wind, 0.0f);
	m_CB.moonDir = V4(toMoon);

	// 影：影がほしい範囲の箱の 8 つの角が、ちょうど入る光のカメラを作る
	const Vector3 box[8] =
	{
		Vector3(kShadowBoxMin.x, kShadowBoxMin.y, kShadowBoxMin.z), Vector3(kShadowBoxMax.x, kShadowBoxMin.y, kShadowBoxMin.z),
		Vector3(kShadowBoxMin.x, kShadowBoxMax.y, kShadowBoxMin.z), Vector3(kShadowBoxMax.x, kShadowBoxMax.y, kShadowBoxMin.z),
		Vector3(kShadowBoxMin.x, kShadowBoxMin.y, kShadowBoxMax.z), Vector3(kShadowBoxMax.x, kShadowBoxMin.y, kShadowBoxMax.z),
		Vector3(kShadowBoxMin.x, kShadowBoxMax.y, kShadowBoxMax.z), Vector3(kShadowBoxMax.x, kShadowBoxMax.y, kShadowBoxMax.z),
	};
	m_Shadow.SetLightFit(toLight, box, 8);
	m_CB.lightViewProj = m_Shadow.GetLightViewProj().Transpose();	// シェーダーへは転置して送る（Renderer と同じ決まり）
	// ぶつぶつ模様よけ：1 ピクセルの大きさに合わせて決める（ピクセルが小さいほど、ずらしも小さくてすむ）
	const float texel = m_Shadow.GetWorldTexel();
	m_CB.shadowParams = Vector4(texel * 1.5f + 0.3f,				// 法線の方へずらす量（ユニット）
		(texel * 1.5f) / m_Shadow.GetDepthRange(),					// 深さのずらし（深さ 0〜1 で）
		m_Shadow.GetTexelSize() * 1.2f, 0.0f);						// ぼかしの広さ（uv）
}

// ============================================================
// 描く
// ============================================================
// ============================================================
// 夜の明かり（12/1）：篝火と、モデルに付けたたいまつ
// ============================================================
void Kosenjou::BuildLamps()
{
	// 篝火の台：鉄の台・柱・上に開いた皿
	ProcMesh mesh;
	const Color iron(0.16f, 0.14f, 0.13f, 0.0f);
	for (const Vector2& b : kBraziers)
	{
		mesh.AddCylinder(Matrix::CreateScale(30.0f, 6.0f, 30.0f) * OnGround(b.x, b.y), iron, 10, 0.6f);
		mesh.AddCylinder(Matrix::CreateScale(6.0f, kBrazierHeight, 6.0f) * OnGround(b.x, b.y), iron, 8);
		mesh.AddCylinder(Matrix::CreateScale(22.0f, 14.0f, 22.0f) * OnGround(b.x, b.y, kBrazierHeight), iron, 12, 1.7f);
	}
	mesh.Build(m_Lamps.vb, m_Lamps.ib);
	m_Lamps.count = (unsigned int)mesh.indices.size();

	// 炎の板：x = -0.5〜0.5、y = 0〜1 の四角。向きと大きさは kosenjouFireVS で決める
	ProcMesh flame;
	const Vector3 n(0.0f, 0.0f, -1.0f);
	unsigned int v0 = flame.AddVertex(Vector3(-0.5f, 0.0f, 0.0f), n, kFireColor, Vector2(0.0f, 1.0f));
	unsigned int v1 = flame.AddVertex(Vector3(0.5f, 0.0f, 0.0f), n, kFireColor, Vector2(1.0f, 1.0f));
	unsigned int v2 = flame.AddVertex(Vector3(0.5f, 1.0f, 0.0f), n, kFireColor, Vector2(1.0f, 0.0f));
	unsigned int v3 = flame.AddVertex(Vector3(-0.5f, 1.0f, 0.0f), n, kFireColor, Vector2(0.0f, 0.0f));
	flame.AddQuadIdx(v0, v1, v2, v3);
	flame.Build(m_Flame.vb, m_Flame.ib);
	m_Flame.count = (unsigned int)flame.indices.size();
}

void Kosenjou::UpdatePointLights(const Matrix& side)
{
	m_Flames.clear();
	int n = 0;
	// ゆらぎ（炎がちらちらする）：明かりごとにずらす
	auto flicker = [this](int i)
		{
			return 0.85f + 0.10f * std::sin(m_Time * 13.0f + i * 1.7f) + 0.05f * std::sin(m_Time * 29.0f + i * 3.1f);
		};
	auto addLight = [&](const Vector3& pos, const Color& c, float power, float radius)
		{
			if (n >= kMaxPointLights || power <= 0.001f) return;
			float p = power * flicker(n);
			m_CB.pointPos[n] = Vector4(pos.x, pos.y, pos.z, radius);
			m_CB.pointColor[n] = Vector4(c.x * p, c.y * p, c.z * p, 0.0f);
			m_CB.pointDir[n] = Vector4(0.0f, 0.0f, 0.0f, 0.0f);
			n++;
		};

	// 篝火：炎はいつも燃えている（夜ほど大きく）。光は夕方から
	if (Shown(BuiltIn::Lamps))
	{
		for (int i = 0; i < (int)(sizeof(kBraziers) / sizeof(kBraziers[0])); i++)
		{
			const Vector2& b = kBraziers[i];
			float top = GroundHeight(b.x, b.y) + kBrazierHeight + 14.0f;
			Vector3 flamePos = Vector3::Transform(Vector3(b.x, top - 3.0f, b.y), side);	// 炎の根元（皿の中）
			m_Flames.push_back({ flamePos, kBrazierFlame * (0.75f + 0.25f * m_NightK) });
			addLight(flamePos + Vector3(0.0f, 30.0f, 0.0f), kFireColor, kBrazierPower * m_NightK, kBrazierRadius);
		}
	}

	// モデルに付けたたいまつ：夕方から灯る
	for (const ModelLight& ml : m_ModelLights)
	{
		const Model& m = *m_Models[ml.model];
		for (const Matrix& place : m.placements)
		{
			Matrix world = m.desc.followSwap ? place * side : place;
			Vector3 pos = Vector3::Transform(ml.local, world);
			if (m_NightK > 0.01f) m_Flames.push_back({ pos, kTorchFlame * Smooth(0.0f, 0.5f, m_NightK) });
			addLight(pos + Vector3(0.0f, kTorchFlame, 0.0f), ml.color, kTorchPower * m_NightK, ml.radius);
		}
	}
	// 足す明かり
	for (const ExtraLight& e : m_ExtraLights)
	{
		if (n >= kMaxPointLights) break;
		m_CB.pointPos[n] = Vector4(e.pos.x, e.pos.y, e.pos.z, e.radius);
		Vector3 d = e.dir;
		float cosOuter = 0.0f, cosInner = 0.0f;
		if (d.LengthSquared() > 1e-6f)	//向きがある＝スポットライト
		{
			d.Normalize();
			const float outer = std::clamp(e.coneDeg, 1.0f, 89.0f);
			const float inner = std::max(outer - std::max(e.softDeg, 0.5f), 0.0f);
			cosOuter = std::cos(DirectX::XMConvertToRadians(outer));
			cosInner = std::cos(DirectX::XMConvertToRadians(inner));
		}
		m_CB.pointColor[n] = Vector4(e.color.x, e.color.y, e.color.z, cosInner);
		m_CB.pointDir[n] = Vector4(d.x, d.y, d.z, cosOuter);
		n++;
	}
	m_CB.pointInfo = Vector4((float)n, 0.0f, 0.0f, 0.0f);
}

void Kosenjou::DrawPart(Part& part, const Matrix& world, float rimMask, bool glow)
{
	if (part.count == 0) return;
	Matrix w = world;
	Renderer::SetWorldMatrix(&w);

	// 物ごとの値はマテリアルで送る
	//   Specular.x = 逆光の縁を光らせるか  y = 色の a を「光る印」として使うか  z, w = 絵の uv の倍率とずらし
	//   Ambient.w = 足元を暗くするか（地面は 0、物は 1）
	MATERIAL mat = {};
	mat.Diffuse = Color(1, 1, 1, 1);
	mat.Ambient = Color(1, 1, 1, 1);
	mat.Specular = Color(rimMask, glow ? 1.0f : 0.0f, 1.0f, 0.0f);
	mat.TextureEnable = FALSE;
	if (&part == &m_Ground)
	{
		mat.Ambient.w = 0.0f;	// 地面そのものは、足元を暗くしない
		// 地面：絵があれば貼る（uv は 1000 ユニットで 1 → 絵 1 枚が m_GroundTexSize 四方になるように倍率をかける）
		if (m_HasGroundTex)
		{
			mat.TextureEnable = TRUE;
			mat.Specular.z = 1000.0f / m_GroundTexSize;
			mat.Specular.w = 0.5f;	// 絵の真ん中を、影の範囲の真ん中に
			m_GroundTex.SetGPU(0);
		}
		else
		{
			mat.Diffuse = kSoil;	// 絵がない時は土の色
		}
	}
	Renderer::SetMaterial(mat);

	ID3D11DeviceContext* dc = Renderer::GetDeviceContext();
	dc->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
	part.vb.SetGPU();
	part.ib.SetGPU();
	dc->DrawIndexed(part.count, 0, 0);
}

void Kosenjou::DrawModels(const Matrix& side, bool shadowPass)
{
	ID3D11DeviceContext* dc = Renderer::GetDeviceContext();
	for (auto& m : m_Models)
	{
		if (m->placements.empty()) continue;
		if (shadowPass && !m->desc.castShadow) continue;
		m->renderer.BeforeDraw();
		for (const Matrix& place : m->placements)
		{
			Matrix world = m->desc.followSwap ? place * side : place;
			Renderer::SetWorldMatrix(&world);
			for (const SUBSET& sub : m->subsets)
			{
				if (!shadowPass)
				{
					// モデルの色と絵。Specular は DrawPart と同じ使い方（光る印は使わない）
					MATERIAL mat = (sub.MaterialIdx < m->materials.size()) ? m->materials[sub.MaterialIdx] : MATERIAL{};
					bool hasTex = mat.TextureEnable && sub.MaterialIdx < m->textures.size() && m->textures[sub.MaterialIdx];
					mat.TextureEnable = hasTex ? TRUE : FALSE;
					mat.Specular = Color(m->desc.rim, 0.0f, 1.0f, 0.0f);
					mat.Ambient.w = 1.0f;	// 足元を暗くする
					if (hasTex) mat.Diffuse = Color(m->desc.texBright, m->desc.texBright, m->desc.texBright, 1.0f);
					Renderer::SetMaterial(mat);
					if (hasTex) m->textures[sub.MaterialIdx]->SetGPU(0);
				}
				dc->DrawIndexed(sub.IndexNum, sub.IndexBase, sub.VertexBase);
			}
		}
	}
}

void Kosenjou::Draw(Camera* cam)
{
	ID3D11DeviceContext* dc = Renderer::GetDeviceContext();
	Renderer::BindMaterialBuffer();

	// 左右の入れかえ：x を反対にする（地面は左右対称なので、物は地面に乗ったまま）
	Matrix side = m_Swapped ? Matrix::CreateScale(-1.0f, 1.0f, 1.0f) : Matrix::Identity;

	UpdateSky(cam);
	UpdatePointLights(side);	// 夜の明かり（篝火・たいまつ）
	dc->UpdateSubresource(m_CBuffer.Get(), 0, nullptr, &m_CB, 0, 0);
	dc->VSSetConstantBuffers(7, 1, m_CBuffer.GetAddressOf());
	dc->PSSetConstantBuffers(7, 1, m_CBuffer.GetAddressOf());

	Renderer::SetBlendState(BS_NONE);
	Renderer::SetCullMode(CULL_NONE);	// 板（旗・マントのすそ・花）があるので両面を描く

	// ---- 1. 影：光から見た深さだけを描く ----
	m_Shadow.Begin();
	Renderer::SetDepthEnable(true);
	m_ShadowShader.SetGPU();
	if (Shown(BuiltIn::Traveler)) DrawPart(m_Traveler, side, 0.0f);
	if (Shown(BuiltIn::Weapons)) DrawPart(m_Weapons, side, 0.0f);
	if (Shown(BuiltIn::Ruins)) DrawPart(m_Ruins, side, 0.0f);
	if (Shown(BuiltIn::City)) DrawPart(m_City, side, 0.0f);
	if (Shown(BuiltIn::Lamps)) DrawPart(m_Lamps, side, 0.0f);
	DrawModels(side, true);
	// 花と草（12/1）：画面と同じように育って、風でゆれた形で影を落とす
	if (kFlowerShadow)
	{
		m_FlowerShadowShader.SetGPU();
		if (Shown(BuiltIn::Grass)) DrawPart(m_Grass, Matrix::Identity, 0.0f, false);
		if (Shown(BuiltIn::Flowers)) DrawPart(m_Flowers, Matrix::Identity, 0.0f, false);
	}
	for (auto& caster : m_ShadowCasters)	// タイトルのロゴなど（影だけ）
	{
		m_ShadowShader.SetGPU();
		caster();
	}
	m_Shadow.End();

	// ---- 2. 空（カメラの行列に戻してから） ----
	cam->SetCamera(0);
	m_Sky.Draw(cam);

	// ---- 3. 地面と物：影を受けて光る ----
	Renderer::SetDepthEnable(true);
	Renderer::SetCullMode(CULL_NONE);
	m_Shadow.Bind(1);
	m_LitShader.SetGPU();
	DrawPart(m_Ground, Matrix::Identity, 0.0f);
	if (Shown(BuiltIn::Weapons)) DrawPart(m_Weapons, side, 0.0f);
	if (Shown(BuiltIn::Ruins)) DrawPart(m_Ruins, side, 0.0f);
	if (Shown(BuiltIn::City)) DrawPart(m_City, side, 0.0f);
	if (Shown(BuiltIn::Traveler)) DrawPart(m_Traveler, side, 1.0f);	// 旅人だけ逆光の縁を光らせる
	DrawModels(side, false);

	// 篝火の台
	if (Shown(BuiltIn::Lamps)) DrawPart(m_Lamps, side, 0.0f, false);

	// ピアノなど（12/7）：影の絵と b7 がつながったまま、自分のシェーダーで描く
	for (auto& hook : m_DrawHooks) hook();

	// ---- 4. 花と草：育って、風でゆれる ----
	m_FlowerShader.SetGPU();
	if (Shown(BuiltIn::Grass)) DrawPart(m_Grass, Matrix::Identity, 0.0f, false);
	if (Shown(BuiltIn::Flowers)) DrawPart(m_Flowers, Matrix::Identity, 0.0f, false);

	// ---- 5. 炎：ゆらめく火と火の粉（12/1）。加算で重ねる。奥行きは比べるだけで書かない（後ろの炎も透ける） ----
	if (!m_Flames.empty())
	{
		m_FireShader.SetGPU();
		Renderer::SetBlendState(BS_ADDITIVE);
		Renderer::SetDepthEnable(false);
		dc->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
		m_Flame.vb.SetGPU();
		m_Flame.ib.SetGPU();
		for (const Flame& f : m_Flames)
		{
			Matrix w = Matrix::CreateScale(f.size) * Matrix::CreateTranslation(f.pos);
			Renderer::SetWorldMatrix(&w);
			dc->DrawIndexed(m_Flame.count, 0, 0);
		}
		Renderer::SetDepthEnable(true);
		Renderer::SetBlendState(BS_NONE);
	}

	m_Shadow.Unbind(1);
	Renderer::SetCullMode(CULL_BACK);
}
