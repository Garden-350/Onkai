#include "KeySound.h"
#include "PianoIO.h"
#include <algorithm>

namespace
{
	//調整用
	constexpr int kLaneStep[KeySound::kLanes] = { 0,2,4,7,9,12 };	//レーンごとの段（長調に主音から何半音上か）　ペンタトニック=ドレミソラ+上のド
	constexpr int kBaseNote = 60;	//真ん中のド。主音がファ＃より上なら一オクターブ下げて使用
	constexpr float kTapHold = 0.3f;	//タップの音を何秒で離すか
	constexpr float kLongTail = 0.25f;	//ロングを離してから何秒で止めるか
	constexpr float kLongGap = 0.5f;	//ロングの継続判定（0.2ごと）がこれ以上開いたら新規
	constexpr float kRankVel[3] = { 0.58f, 0.34f, 0.1f };
	constexpr float kLongVel = 0.55f;	//ロングの始まりの強さ

	int MajorTonic(const KeyEvent& k) { return k.minor ? (k.tonic + 3) % 12 : k.tonic; }
}

void KeySound::Init()
{
	PianoIO::Get().Init("assets/sound/piano.sf2");
	PianoIO::Get().Pedal(false);
}

void KeySound::SetKeys(const std::vector<KeyEvent>& keys)
{
	StopAll();
	m_Keys = keys;
	for (KeyEvent& k : m_Keys) k.tonic = ((k.tonic % 12) + 12) % 12;
	std::stable_sort(m_Keys.begin(), m_Keys.end(), [](const KeyEvent& a, const KeyEvent& b) { return a.time < b.time; });
}

const KeyEvent* KeySound::KeyAt(float t) const
{
	if (m_Keys.empty()) return nullptr;
	//tより後に始まる最初の物の一つ前
	auto it = std::upper_bound(m_Keys.begin(), m_Keys.end(), t, [](float v, const KeyEvent& k) {return v < k.time; });
	if (it == m_Keys.begin()) return &m_Keys.front();
	return &*(it - 1);
}

int KeySound::NoteFor(float musicTime, int lane) const
{
	const KeyEvent* k = KeyAt(musicTime);
	if (!k || lane < 0 || lane >= kLanes) return -1;
	int tonic = MajorTonic(*k);
	int root = kBaseNote + tonic;
	if (tonic >= 6) root -= 12;	//ファ＃からシは下のオクターブ
	return root + kLaneStep[lane];
}

void KeySound::Play(int note, float vel01, float offTime, int lane, bool isLong)
{
	//同じ音が鳴っていたら先に止めてから鳴らしなおす
	for (size_t i = 0; i < m_Held.size();)
	{
		if (m_Held[i].note == note)
		{
			PianoIO::Get().NoteOff(note);
			m_Held[i] = m_Held.back();
			m_Held.pop_back();
		}
		else i++;
	}
	float v = std::clamp(vel01 * m_Volume, 1.0f / 127.0f, 1.0f);	//0は離すになるので1以上
	PianoIO::Get().NoteOn(note, v);
	m_Held.push_back({ note,offTime, lane,isLong });
}

void KeySound::OnHit(float musicTime, int lane, int rank, bool isLong)
{
	if (!m_Enabled || lane < 0 || lane >= kLanes) return;
	int note = NoteFor(musicTime, lane);
	if (note < 0) return;	//keysがない譜面

	if (!isLong)
	{
		float vel = kRankVel[std::clamp(rank, 0, 2)];
		Play(note, vel, musicTime + kTapHold, lane, false);
		return;
	}

	//ロング：0.2ごとに来る。つながっている間は音を伸ばすだけ、始まり（と曲がって別のレーンに来た時）だけ鳴らす
	bool fresh = (musicTime - m_LastLongTick[lane] > kLongGap) || (musicTime < m_LastLongTick[lane]);
	m_LastLongTick[lane] = musicTime;
	if (fresh)
	{
		Play(note, kLongVel, musicTime + kLongTail, lane, true);
		return;
	}
	for (Held& h : m_Held)
		if (h.isLong && h.lane == lane)h.offTime = musicTime + kLongTail;
}

void KeySound::Update(float musicTime)
{
	if (musicTime < m_LastTime - 0.5f) StopAll();	//時間が戻った
	m_LastTime = musicTime;

	for (size_t i = 0; i < m_Held.size();)
	{
		if (musicTime >= m_Held[i].offTime)
		{
			PianoIO::Get().NoteOff(m_Held[i].note);
			m_Held[i] = m_Held.back();
			m_Held.pop_back();
		}
		else i++;
	}
}

void KeySound::StopAll()
{
	for (const Held& h : m_Held) PianoIO::Get().NoteOff(h.note);
	m_Held.clear();
	for (float& t : m_LastLongTick) t = -100.0f;
}