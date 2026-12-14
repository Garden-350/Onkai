#pragma once
#include "Object.h"
#include "Texture2D.h"
#include "ScreenFade.h"

class PauseOverlay : public Object
{
public:
	void Init() override;
	void Update() override {};
	void Draw(Camera* cam) override;
	void Uninit() override {};

	Camera::Layer GetLayer() const override { return Camera::Layer::Playfield; }
private:
	ScreenFade m_Fade;
	static constexpr int kCount = 3;
	Texture2D m_Items[kCount];
};

