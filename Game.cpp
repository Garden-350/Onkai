#include "Game.h"
#include "Renderer.h"
#include "Input.h"
#include "main.h"
#include "ChartObject.h"
#include "TestPlay.h"
#include "PianoIO.h"

Game* Game::m_Instance;


// コンストラクタ
Game::Game()
{
	m_Scene = nullptr;
}

// デストラクタ
Game::~Game()
{
	delete m_Scene;
	DeleteAllObject();
}

void Game::SetPaused(bool on)
{
	if (m_Paused == on) return;
	if (on) { m_PauseStartClock = std::chrono::steady_clock::now(); m_PauseIndex = 2; }
	const auto paused = std::chrono::steady_clock::now() - m_PauseStartClock;
	m_Paused = on;
	for (auto& o : m_Objects)
		if(auto chart = dynamic_cast<ChartObject*>(o.get()))
		{
			if (on) chart->PauseMusic();
			else chart->ResumeMusic(paused);
		}
}

// 初期化
void Game::Init()
{
	//インスタンス作成
	m_Instance = new Game;
	// 描画初期化処理
	Renderer::Init();

	Input::Create();

	// カメラ初期化
	m_Instance->m_Camera.Init();

	//ポストエフェクト初期か
	m_Instance->m_PostFlash.Init(SCREEN_WIDTH, SCREEN_HEIGHT);

	m_Instance->m_Fps.Init();

	//エディターの方でテストプレイが実行されたらタイトルとセレクトを飛ばして譜面を実行
	TestPlay::ParseCommandLine();
	const TestPlaySettings& test = TestPlay::Get();
	if (test.enabled)
	{
		SetSelectedChart(test.chart);
		SetAutoMode(test.autoMode);
		m_Instance->m_Scene = new Stage1Scene;
		return;
	}

	//最初のシーンを読み込む
	m_Instance->m_Scene = new TitleScene;
}

// 更新
void Game::Update()
{
	m_Instance->m_Fps.BeginFrame();

	//入力処理更新
	Input::Update();

	//FPS表示の切替
	if (Input::GetKeyTrigger(FpsMeter::kToggleKey)) m_Instance->m_Fps.Toggle();

	//ポーズ
	if (Input::GetKeyTrigger(VK_ESCAPE) && dynamic_cast<Stage1Scene*>(m_Instance->m_Scene))
	{
		m_Instance->SetPaused(!m_Instance->m_Paused);
	}

	//カメラ更新
	m_Instance->m_Camera.Update();

	if (m_Instance->m_Paused)
	{
		constexpr int kCount = 3;
		int& idx = m_Instance->m_PauseIndex;
		if (Input::GetKeyTrigger(VK_S)) idx = (idx - 1 + kCount) % kCount;
		if (Input::GetKeyTrigger(VK_F)) idx = (idx + 1) % kCount;

		if (Input::GetKeyTrigger(VK_K) || Input::GetKeyTrigger(VK_RETURN))
		{
			switch (idx)
			{
			case 0: m_Instance->m_Paused = false; m_Instance->ChangeScene(STAGE1); return;
			case 1: m_Instance->m_Paused = false; m_Instance->ChangeScene(SELECT); return;
			case 2: m_Instance->SetPaused(false); break;	//つづける
			}
		}
		else if (Input::GetKeyTrigger(VK_R))
		{
			m_Instance->m_Paused = false;
			m_Instance->ChangeScene(STAGE1);
			return;
		}
		if (m_Instance->m_Paused) return;
	}

	if (Input::GetKeyTrigger(VK_R) && dynamic_cast<ResultScene*>(m_Instance->m_Scene))
	{
		m_Instance->ChangeScene(STAGE1);
	}
	//シーン更新
	m_Instance->m_Scene->Update();

	for (auto& o : m_Instance->m_Objects)
	{
		o->Update();
	}
	erase_if(m_Instance->m_Objects,
		[](const std::unique_ptr<Object>& o)
		{
			if (!o->IsAlive())
			{
				o->Uninit();
				return true;
			}
			return false;
		});

	for (auto& o : m_Instance->m_AddBuffer)
	{
		m_Instance->m_Objects.emplace_back(std::move(o));
	}
	m_Instance->m_AddBuffer.clear();
}

// 描画
void Game::Draw()
{
	// 描画前処理
	//Renderer::DrawStart();
	m_Instance->m_PostFlash.BeginScene();
	
	Camera* cam = &m_Instance->m_Camera;

	//1回目に背景描画　SetWorldOffsetの影響を受ける
	cam->SetLayer(Camera::Layer::World);
	for (auto& o : m_Instance->m_Objects)
		if (o->GetLayer() == Camera::Layer::World)o->Draw(cam);

	//背景の奥行を消す　譜面は背景より手前
	Renderer::ClearCurrentDepth();

	//2回目　譜面描画
	cam->SetLayer(Camera::Layer::Playfield);
	for (auto& o : m_Instance->m_Objects)
		if (o->GetLayer() == Camera::Layer::Playfield)o->Draw(cam);

	float flashAlpha = 0.0f;
	for (auto& o : m_Instance->m_Objects)
	{
		if (auto chart = dynamic_cast<ChartObject*>(o.get()))
		{
			flashAlpha = chart->GetFlashAlpha();
			m_Instance->m_PostFlash.SetHeat(chart->GetHeatSpots());
			break;
		}
	}
	m_Instance->m_PostFlash.EndSceneAndApply(flashAlpha);

	m_Instance->m_Fps.Draw(cam);
	m_Instance->m_Fps.EndFrame();

	// 描画後処理
	Renderer::DrawEnd();
}

// 終了処理
void Game::Uninit()
{
	// カメラ終了処理
	m_Instance->m_Camera.Uninit();
	PianoIO::Get().Uninit();
	
	for (auto& o : m_Instance->m_Objects)
	{
		o->Uninit();
	}
	//入力完了処理
	Input::Release();

	// 描画終了処理
	Renderer::Uninit();

	//インスタンス削除
	delete m_Instance;
}

//インスタンスを取得
Game* Game::GetInstance()
{
	return m_Instance;
}

//シーンを切り替える
void Game::ChangeScene(SceneName sName)
{
	//読み込み済みのシーンがあれば削除
	if (m_Instance->m_Scene != nullptr)
	{
		delete m_Instance->m_Scene;
		m_Instance->m_Scene = nullptr;
	}

	//カメラの角度をリセット
	m_Instance->m_Camera.Init();
	switch (sName)
	{
	case TITLE:
		m_Instance->m_Scene = new TitleScene;
		break;

	case SELECT:
		m_Instance->m_Scene = new SelectScene;
		break;

	case STAGE1:
		m_Instance->m_Scene = new Stage1Scene;
		break;

	case RESULT:
		m_Instance->m_Scene = new ResultScene;
		break;

	case LICENSE:
		m_Instance->m_Scene = new LicenseScene;
		break;
	}
}

void Game::DeleteObject(Object* pt)
{
	if (pt == NULL) return;

	pt->Uninit();

	//要素を削除
	auto same = [pt](const std::unique_ptr<Object>& element) { return element.get() == pt; };
	erase_if(m_Instance->m_Objects, same);
	erase_if(m_Instance->m_AddBuffer, same);
	m_Instance->m_Objects.shrink_to_fit();
}

void Game::DeleteAllObject()
{
	//オブジェクト終了処理
	for (auto& o : m_Instance->m_Objects)
	{
		o->Uninit();
	}

	m_Instance->m_Objects.clear();	//全て削除
	m_Instance->m_Objects.shrink_to_fit();
}
