#pragma once
#include <vector>

//ペンタトニック

struct KeyEvent
{
	float time = 0.0f;	//この秒から
	int tonic = 0;		//主音0=ド
	bool minor = false;	//trueなら短調
};

class KeySound
{
public:
	static constexpr int kLanes = 6;

	//判定がヒットした時
	void OnHit(float musitTime, int lane, int rank, bool isLong);
	void Update(float musicTime);
	void StopAll();

	void Init();	//LoadChartで一回
	void SetKeys(const std::vector<KeyEvent>& keys);
	void SetEnabled(bool on) { m_Enabled = on; if (!on) StopAll(); }
	void SetVolume(float v01) { m_Volume = v01; }

	bool HasKeys() const { return !m_Keys.empty(); }
	int NoteFor(float musicTime, int lane) const;	//そのレーンで鳴る音(midiの番号。60=真ん中のド)

private:
	const KeyEvent* KeyAt(float t) const;
	void Play(int note, float vel01, float offTime, int lane, bool isLong);

	struct Held 
	{
		int note; 
		float offTime;
		int lane;
		bool isLong;
	};

	std::vector<KeyEvent> m_Keys;
	std::vector<Held> m_Held;
	float m_LastLongTick[kLanes] = { -100.0f,-100.0f,-100.0f,-100.0f,-100.0f,-100.0f };
	bool m_Enabled = true;
	float m_Volume = 0.7f;
	float m_LastTime = 0.0f;
};

