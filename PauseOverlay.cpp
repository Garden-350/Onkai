#include "PauseOverlay.h"
#include "Game.h"

using namespace DirectX::SimpleMath;

void PauseOverlay::Init()
{
	m_Fade.Init();
	m_Fade.SetColor(Vector3(1.0f, 1.0f, 1.0f));
	m_Fade.SetAlpha(0.5f);

	const char* paths[kCount] =
	{ "assets/UI/pause_retry.png", "assets/UI/pause_select.png", "assets/UI/pause_continue.png" };
	for (int i = 0; i < kCount; i++)
	{
		m_Items[i].Init();
		m_Items[i].SetTexture(paths[i]);
		m_Items[i].SetPosition((float)(i - 1) * 520.0f, 0.0f, 0.0f);
		m_Items[i].SetScale(480.0f, 140.0f, 0.0f);
	}
}

void PauseOverlay::Draw(Camera* cam)
{
	if (!Game::GetInstance()->IsPaused()) return;

	m_Fade.Draw(cam);
	const int sel = Game::GetInstance()->GetPauseIndex();
	Renderer::SetBlendState(BS_ALPHABLEND);
	for (int i = 0; i < kCount; i++)
	{
		const bool on = (i == sel);
		const float s = on ? 1.1f : 0.9f;	//選んでるもののスケール
		m_Items[i].SetScale(480.0f * s, 140.0f * s, 0.0f);
		m_Items[i].SetAlpha(on ? 1.0f : 0.45f);
		m_Items[i].Draw(cam);
	}
	Renderer::SetBlendState(BS_NONE);
	cam->SetCamera(0);
}
