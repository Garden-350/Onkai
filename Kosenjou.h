#pragma once
#include "Object.h"
#include "Shader.h"
#include "VertexBuffer.h"
#include "IndexBuffer.h"
#include "ShadowMap.h"
#include "SkyDome.h"
#include "MeshRenderer.h"
#include "Texture.h"
#include <wrl/client.h>
#include <SimpleMath.h>
#include <functional>
#include <memory>
#include <string>
#include <vector>

class Kosenjou : public Object
{
public:
	void Init() override;
	void Update() override {}
	void Draw(Camera* cam) override;
	void Uninit() override;

	void SetHour(float hour) { m_Hour = hour; }
	void SetBloom(float bloom01) { m_Bloom = bloom01; }
	void SetSwapped(bool swapped) { m_Swapped = swapped; }
	void SetRim(float rim01) { m_Rim = rim01; }
	void SetWind(float wind) { m_Wind = wind; }
	void SetTime(float sec) { m_Time = sec; }	// 風で花がゆれる用（経過秒）
	// 太陽（夜は月）の向きを手でずらす（12/1）。yaw：東西にまわす角度、pitch：高さを足す角度（どちらもラジアン）
	//   時間で動く向きに足す。空の色・光の色・影は、ずらしたあとの高さで決まる
	void SetSunOffset(float yaw, float pitch) { m_SunYaw = yaw; m_SunPitch = pitch; }

	float GetHour() const { return m_Hour; }

	// ---- 箱で作った物を出す・消す（モデルに差し替えた時に消す） ----
	enum class BuiltIn { Traveler, Weapons, Ruins, City, Flowers, Grass, Lamps, Count };	// Lamps：篝火（12/1）
	void SetBuiltIn(BuiltIn which, bool visible) { m_Show[(int)which] = visible; }

	// ---- 差し替え：モデル（FBX / OBJ）を読んで置く ----
	struct ModelDesc
	{
		std::string file;			// 例："assets/model/sord/Ssord.fbx"
		std::string texDir;			// テクスチャのあるフォルダ。例："assets/model/sord"
		std::string texture;
		float texBright = 1.0f;	// テクスチャの明るさ（1.0 = そのまま）
		bool followSwap = true;		// 左右の入れかえで、一緒に反対側へ行くか
		float rim = 0.0f;			// 逆光の縁を光らせる強さ（旅人なら 1）
		bool castShadow = true;		// 影を落とすか
	};
	// 読めたら番号（0〜）、読めなかったら -1。読んだだけでは出ない（PlaceModel / ScatterModel で置く）
	int AddModel(const ModelDesc& desc);
	// 置く（何回でも呼べる＝同じモデルをいくつでも並べられる）
	//   onGround が true の時、pos.y は「地面からの高さ」。rotation はラジアン（x, y, z）
	void PlaceModel(int id, const DirectX::SimpleMath::Vector3& pos, const DirectX::SimpleMath::Vector3& rotation,
		float scale, bool onGround = true);
	// 旅人のまわりにばらまく（今の箱の剣と同じ置き方）。tilt は傾きの最大（ラジアン）、seed を変えると並びが変わる
	void ScatterModel(int id, int count, float rMin, float rMax, float scaleMin, float scaleMax, float tilt, unsigned int seed);

	// ---- 地面の絵（クレーターなど） ----
	//   worldSize：絵 1 枚が何ユニット四方にかかるか。絵の真ん中が (0, kShadowCenter.z) に来る。それより外は繰り返す
	//   読めなかったら false（今の土と草の色のまま）
	bool SetGroundTexture(const std::string& file, float worldSize);

	// ---- 影だけ足す物（タイトルのロゴなど） ----
	//   影を描く時に呼ばれる。中でワールド行列を決めて、形だけ描く（シェーダーは影用のものがもう付いている）
	void AddShadowCaster(std::function<void()> drawShape) { m_ShadowCasters.push_back(std::move(drawShape)); }

	// ---- 夜の明かり（12/1）：モデルにたいまつを付ける ----
	//   localPos：モデルの中の場所（モデルを読んだままの大きさ。PlaceModel の大きさ・場所・左右の入れかえは自動でかかる）
	//   夕方から灯って、まわりを照らす（影は付けない）。炎の玉も一緒に出る
	void AddModelLight(int id, const DirectX::SimpleMath::Vector3& localPos, const DirectX::SimpleMath::Color& color, float radius);
	static constexpr int kMaxPointLights = 24;	// 明かりの数の上限（シェーダーの配列と同じ）

	// 地面の高さ（左右対称にしてあるので、左右を入れかえても物が浮かない）
	static float GroundHeight(float x, float z);
	static constexpr float kGroundY = -120.0f;

	// 旅人の立つ所（左右を入れかえる前）
	static DirectX::SimpleMath::Vector3 TravelerPos();

	//   丘：ピアノを置く所を、まわりより少し高くする（GroundHeight に足す。shader\kosenjouCommon.hlsl の GroundHeightAt にも同じ数を書く）
	static constexpr float kHillX = 0.0f, kHillZ = 120.0f;	// 丘のてっぺん（x, z）
	static constexpr float kHillHeight = 70.0f;			// 丘の高さ（70 ≒ 1.3m）
	static constexpr float kHillRadius = 260.0f;			// 丘の広がり
	static constexpr float kHillKeepOut = 100.0f;			// てっぺんからこの半径には、花と草を生やさない（ピアノの足元）
	static DirectX::SimpleMath::Vector3 HillTop() { return DirectX::SimpleMath::Vector3(kHillX, GroundHeight(kHillX, kHillZ), kHillZ); }
	// 月の向き（地面 → 月）を決める。呼ばなければ今まで通り（左上の奥）
	void SetMoonDir(const DirectX::SimpleMath::Vector3& toMoon) { m_MoonDir = toMoon; m_MoonDir.Normalize(); m_UseMoonDir = true; }
	// 地面と物を描いたあとに呼ばれる（影の絵・b7 がつながったまま。ピアノなど、自分のシェーダーで描く物）
	void AddDrawHook(std::function<void()> draw) { m_DrawHooks.push_back(std::move(draw)); }
	// 足す明かり（光の柱など）。たいまつのあとに入る（合わせて kMaxPointLights 個まで。ゆらがない）
	struct ExtraLight 
	{
		DirectX::SimpleMath::Vector3 pos;
		DirectX::SimpleMath::Vector3 color;
		float radius = 0.0f;
		DirectX::SimpleMath::Vector3 dir = DirectX::SimpleMath::Vector3(0.0f, 0.0f, 0.0f);
		float coneDeg = 30.0f;	//光の円錐の半分の角度
		float softDeg = 8.0f;	//縁のぼかし
	};
	void SetExtraLights(const std::vector<ExtraLight>& lights) { m_ExtraLights = lights; }

	void SetEnvProbe(const DirectX::SimpleMath::Vector3& pos) { m_EnvPos = pos; m_EnvWanted = true; m_EnvReady = false; m_EnvWait = 0; }
	void RecaptureEnv() { m_EnvReady = false; m_EnvWait = 0; }	// 時間や物を変えた時に、写し直す

	DirectX::SimpleMath::Vector3 GetSunDir() const { return DirectX::SimpleMath::Vector3(m_CB.sunDir.x, m_CB.sunDir.y, m_CB.sunDir.z); }		// 地面 → 太陽
	DirectX::SimpleMath::Vector3 GetSunGlow() const { return DirectX::SimpleMath::Vector3(m_CB.sunGlow.x, m_CB.sunGlow.y, m_CB.sunGlow.z); }	// 太陽のまわりの光の色
	DirectX::SimpleMath::Vector3 GetFogColor() const { return DirectX::SimpleMath::Vector3(m_CB.fogColor.x, m_CB.fogColor.y, m_CB.fogColor.z); }	// かすみの色

private:
	// シェーダーに送る値（b7）。シェーダーの kosenjouCommon.hlsl と同じ並びにする
	struct KosenjouCB
	{
		DirectX::SimpleMath::Matrix lightViewProj;	// 光から見た行列（転置して入れる）
		DirectX::SimpleMath::Vector4 toLight;		// xyz：地面 → 光（昼は太陽、夜は月）
		DirectX::SimpleMath::Vector4 lightColor;	// rgb：光の色と強さ
		DirectX::SimpleMath::Vector4 skyAmbient;	// 上から来るまわりの明るさ
		DirectX::SimpleMath::Vector4 groundAmbient;	// 下（地面の照り返し）から来るまわりの明るさ
		DirectX::SimpleMath::Vector4 fogColor;		// rgb：遠くのかすみの色、w：濃さ
		DirectX::SimpleMath::Vector4 cameraPos;		// xyz：カメラの場所
		DirectX::SimpleMath::Vector4 params;		// x：時間（秒） y：花の開き z：シャドウマップ 1 ピクセルの大きさ w：影の濃さ
		DirectX::SimpleMath::Vector4 rimColor;		// rgb：逆光の縁の色
		DirectX::SimpleMath::Vector4 glowColor;		// w：窓や水晶が光る強さ（夕方〜夜ほど強い）
		DirectX::SimpleMath::Vector4 skyZenith;		// 空のてっぺんの色
		DirectX::SimpleMath::Vector4 skyHorizon;	// 地平線の色
		DirectX::SimpleMath::Vector4 sunDir;		// xyz：地面 → 太陽（空に太陽を描く）、w：太陽の高さ
		DirectX::SimpleMath::Vector4 sunGlow;		// rgb：太陽のまわりの光の色、w：夕焼けの強さ
		DirectX::SimpleMath::Vector4 extra;			// x：星の量 y：月の明るさ z：風の強さ
		DirectX::SimpleMath::Vector4 moonDir;		// xyz：地面 → 月
		DirectX::SimpleMath::Vector4 shadowParams;	// x：法線の方へずらす量（ユニット） y：深さのずらし z：ぼかしの広さ（uv）
		DirectX::SimpleMath::Vector4 pointPos[kMaxPointLights];		// 夜の明かり xyz：場所 w：届く距離
		DirectX::SimpleMath::Vector4 pointColor[kMaxPointLights];	// rgb：色×強さ
		DirectX::SimpleMath::Vector4 pointInfo;						// x：明かりの数
		DirectX::SimpleMath::Vector4 pointDir[kMaxPointLights];		//スポットライトが向く方向
	};

	// 描く物 1 つぶん
	struct Part
	{
		VertexBuffer<VERTEX_3D> vb;
		IndexBuffer ib;
		unsigned int count = 0;
	};

	// 読んだモデル 1 つぶん（置いた場所の数だけ描く）
	struct Model
	{
		ModelDesc desc;
		MeshRenderer renderer;
		std::vector<SUBSET> subsets;
		std::vector<MATERIAL> materials;
		std::vector<std::unique_ptr<Texture>> textures;
		std::vector<DirectX::SimpleMath::Matrix> placements;	// 置いた場所（ワールド行列）
	};

	void BuildGround();
	void BuildTraveler();
	void BuildWeapons();
	void BuildRuins();
	void BuildCity();
	void BuildFlowers();
	void BuildGrass();
	void UpdateSky(Camera* cam);	// m_Hour から、光と空の色を決めて m_CB に入れる
	// 箱で作った物を描く。rimMask：逆光の縁、glow：色の a を光る印として使うか
	void DrawPart(Part& part, const DirectX::SimpleMath::Matrix& world, float rimMask, bool glow = true);
	void DrawModels(const DirectX::SimpleMath::Matrix& side, bool shadowPass);
	bool Shown(BuiltIn which) const { return m_Show[(int)which]; }

	// 夜の明かり
	struct ModelLight { int model; DirectX::SimpleMath::Vector3 local; DirectX::SimpleMath::Color color; float radius; };
	struct Flame { DirectX::SimpleMath::Vector3 pos; float size; };
	void BuildLamps();
	void UpdatePointLights(const DirectX::SimpleMath::Matrix& side);	// 明かりの場所と強さを m_CB に入れる（炎の玉の場所も m_Flames に）
	std::vector<ModelLight> m_ModelLights;
	std::vector<Flame> m_Flames;
	Part m_Lamps;	// 篝火の台（鉄の柱と皿）
	Part m_Flame;	// 炎の板（大きさ 1。場所ごとに動かして、シェーダーでカメラの方へ向ける）
	Shader m_FireShader;	// 炎（ゆらめく火・火の粉。加算で描く）
	float m_NightK = 0.0f;	// 0 = 昼、1 = 夜（明かりの強さ）
	float m_SunYaw = 0.0f;	// 太陽を手でずらす（SetSunOffset）
	float m_SunPitch = 0.0f;

	ShadowMap m_Shadow;
	SkyDome m_Sky;
	Shader m_LitShader;		// 影を受けて光る（地面・物）
	Shader m_FlowerShader;	// 花と草（育つ・風でゆれる）
	Shader m_ShadowShader;	// 光から深さだけ描く
	Shader m_FlowerShadowShader;	// 花と草の影（育ち具合と風を合わせて深さを描く）

	Microsoft::WRL::ComPtr<ID3D11Buffer> m_CBuffer;
	KosenjouCB m_CB = {};

	Part m_Ground;
	Part m_Traveler;
	Part m_Weapons;
	Part m_Ruins;
	Part m_City;
	Part m_Flowers;
	Part m_Grass;

	bool m_Show[(int)BuiltIn::Count] = { true, true, true, true, true, true, true };
	std::vector<std::unique_ptr<Model>> m_Models;
	std::vector<std::function<void()>> m_ShadowCasters;

	Texture m_GroundTex;
	bool m_HasGroundTex = false;
	float m_GroundTexSize = 1600.0f;

	float m_Hour = 6.0f;
	float m_Bloom = 0.0f;
	bool m_Swapped = false;
	float m_Rim = 0.0f;
	float m_Wind = 1.0f;
	float m_Time = 0.0f;

	// 丘の上のピアノ
	DirectX::SimpleMath::Vector3 m_MoonDir = DirectX::SimpleMath::Vector3(0.0f, 0.3f, 1.0f);
	bool m_UseMoonDir = false;
	std::vector<std::function<void()>> m_DrawHooks;
	std::vector<ExtraLight> m_ExtraLights;

	static constexpr int kEnvSize = 128;	// 1 面の大きさ（ピクセル）
	void CreateEnvResources();
	void CaptureEnv(Camera* cam, const DirectX::SimpleMath::Matrix& side);	// 6 方向に写して、ぼかした絵（ミップ）も作る
	void DrawWorld(const DirectX::SimpleMath::Matrix& side);			// 地面・物・花（ピアノなどのフックは描かない）
	Microsoft::WRL::ComPtr<ID3D11Texture2D> m_EnvTex;
	Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> m_EnvSRV;
	Microsoft::WRL::ComPtr<ID3D11RenderTargetView> m_EnvRTV[6];
	Microsoft::WRL::ComPtr<ID3D11Texture2D> m_EnvDepth;
	Microsoft::WRL::ComPtr<ID3D11DepthStencilView> m_EnvDSV;
	Microsoft::WRL::ComPtr<ID3D11SamplerState> m_EnvSampler;
	DirectX::SimpleMath::Vector3 m_EnvPos;
	bool m_EnvWanted = false;	// SetEnvProbe が呼ばれたか
	bool m_EnvReady = false;	// 写し終わったか
	int m_EnvWait = 0;			// 写すまで待ったフレーム（影と空が落ち着いてから写す）
	int m_EnvMips = 1;
};
