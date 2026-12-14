#include "ChartLoader.h"
#include "SimpleJson.h"
#include "Layout.h"	//レーンの形（12/14 白黒レーン）
#include <algorithm>
#include <cmath>
#undef min
#undef max

using namespace DirectX::SimpleMath;

namespace
{
	// ChartObject.cpp の無名namespaceから移設（judgeCirclesのX座標変換にのみ使う定数）
	constexpr float kXScale = 1.7f;	//540にこの値を掛ける
	constexpr float kEditorRawCenterX = -85.0f;

	// ============================================================
	// InitBeamScatter : ビームの「収束前バラけ位置」をランダムに決める。
	//   プレイヤー予測位置の周囲、上下左右にランダムなオフセットを複数用意し、
	//   探索中(Homing状態)にこの位置から線が伸びるように見せる。
	//   （ChartObjectのメンバに依存しない純粋関数なので、そのままローカル関数として移設）
	// ============================================================
	void InitBeamScatter(ChartHomingBeam& beam)
	{
		for (int i = 0; i < ChartHomingBeam::kScatterCount; i++)
		{
			float angle = ((float)rand() / RAND_MAX) * DirectX::XM_2PI;
			float radius = 150.0f + ((float)rand() / RAND_MAX) * 250.0f;    // 150〜400の範囲でばらける
			float heightOffset = ((float)rand() / RAND_MAX - 0.5f) * 200.0f; // 高さ方向のばらつき

			beam.scatterOffsets[i] = Vector3(
				cosf(angle) * radius,
				heightOffset,
				sinf(angle) * radius
			);
		}
	}
}

namespace ChartLoader
{
	// ============================================================
	// Load : charts/<name>.json を読み込んでパースする。
	//   ChartObject::LoadChart から丸ごと移設したロジック。
	//   audioFile の実際の再生準備（sound.LoadDynamic）は
	//   Soundメンバを持たないここでは行わず、呼び出し側(ChartObject)に委ねる
	//   （result.audioFile に読み込むべきファイル名だけを詰めて返す）。
	// ============================================================
	ChartLoadResult Load(const std::string& name, const std::vector<ChartJudgeCircle>& defaultJudgeCircles)
	{
		ChartLoadResult result;
		result.judgeCircles = defaultJudgeCircles;

		JsonValue root;
		std::string err;
		if (!SimpleJson::ParseFile("charts/" + name + ".json", root, &err))
		{
			OutputDebugStringA(("[ChartLoader] Load failed: " + err + "\n").c_str());
			result.success = false;
			return result;
		}

		// ── メタ情報（bpm/beatsPerBarはトップ直下 or "meta"の下のどちらにも対応）──
		if (root.Has("bpm")) result.bpm = root["bpm"].AsFloat(result.bpm);
		else if (root.Has("meta") && root["meta"].Has("bpm")) result.bpm = root["meta"]["bpm"].AsFloat(result.bpm);

		if (root.Has("beatsPerBar")) result.beatsPerBar = root["beatsPerBar"].AsInt(result.beatsPerBar);
		else if (root.Has("meta") && root["meta"].Has("beatsPerBar")) result.beatsPerBar = root["meta"]["beatsPerBar"].AsInt(result.beatsPerBar);

		//曲の最初の拍が何秒か
		if (root.Has("offset")) result.offset = root["offset"].AsFloat(0.0f);
		else if (root.Has("meta") && root["meta"].Has("offset")) result.offset = root["meta"]["offset"].AsFloat(0.0f);

		//レーンの形："meta":{"layout":"w7b2"} など。書いていなければ今まで通りの 6 本
		{
			std::string layout;
			if (root.Has("meta") && root["meta"].Has("layout")) layout = root["meta"]["layout"].AsString("");
			else if (root.Has("layout")) layout = root["layout"].AsString("");
			Layout::SetFromName(layout);
			if (!Layout::IsLegacy())
			{
				//判定円は形から決める（譜面の judgeCircles は使わない）
				result.judgeCircles.clear();
				result.judgeCircles.resize(Layout::Count());
				for (int i = 0; i < Layout::Count(); i++)
				{
					result.judgeCircles[i].lane = i;
					ChartCircleKeyframe key;
					key.time = 0.0f;
					const Vector3 p = Layout::JudgePos(i);
					key.x = p.x; key.y = p.y; key.z = p.z;
					result.judgeCircles[i].keyframe.push_back(key);
				}
			}
		}

		//レーンの区切り（なければ全部のレーンがずっと奥から）
		result.tracks.resize(Layout::Count());
		for (int i = 0; i < Layout::Count(); i++) result.tracks[i].key = i;
		if (root.Has("tracks") && root["tracks"].IsArray())
		{
			for (const auto& t : root["tracks"].arrayValue)
			{
				int key = t["key"].AsInt(-1);
				if (key < 0 || key >= Layout::Count()) continue;
				auto& track = result.tracks[key];
				track.sections.clear();
				if (t.Has("sections") && t["sections"].IsArray())
				{
					for (const auto& s : t["sections"].arrayValue)
					{
						TrackSection sec;
						sec.fromMeasure = s["fromMeasure"].AsInt(1);
						sec.dir = LaneDirUtil::FromString(s["dir"].AsString("back"));
						//判定円の位置
						if (s.Has("judge"))
						{
							sec.hasJudge = true;
							sec.judge = Vector3(s["judge"]["x"].AsFloat(0.0f),
								s["judge"]["y"].AsFloat(0.0f),
								s["judge"]["z"].AsFloat(0.0f));
						}
						track.sections.push_back(sec);
					}
					std::sort(track.sections.begin(), track.sections.end(),
						[](const TrackSection& a, const TrackSection& b) { return a.fromMeasure < b.fromMeasure; });
				}
			}
		}

		//カメラの区切り　なければ今のカメラを使用
		if (root.Has("camera") && root["camera"].IsArray())
		{
			for (const auto& c : root["camera"].arrayValue)
			{
				CameraKey key;
				key.fromMeasure = c["fromMeasure"].AsInt(1);
				key.preset = c["preset"].AsString("default");
				key.blendBeats = c["blendBeats"].AsFloat(2.0f);
				if (c.Has("start") && c.Has("end"))
				{
					key.hasTime = true;
					key.startTime = c["start"].AsFloat(0.0f);
					key.endTime = c["end"].AsFloat(0.0f);
				}
				if (c.Has("eye") && c.Has("target"))
				{
					key.hasCustom = true;
					key.eye = Vector3(c["eye"]["x"].AsFloat(0.0f), c["eye"]["y"].AsFloat(0.0f), c["eye"]["z"].AsFloat(0.0f));
					key.target = Vector3(c["target"]["x"].AsFloat(0.0f), c["target"]["y"].AsFloat(0.0f), c["target"]["z"].AsFloat(0.0f));
				}
				result.cameraKeys.push_back(key);
			}
			const float beatSec = (result.bpm > 0.0f) ? 60.0f / result.bpm : 0.5f;
			const float barSec = beatSec * (float)std::max(1, result.beatsPerBar);
			auto arriveTime = [&](const CameraKey& k)
				{
					return k.hasTime ? k.endTime : result.offset + (float)(k.fromMeasure - 1) * barSec;
				};
			std::sort(result.cameraKeys.begin(), result.cameraKeys.end(),
				[&](const CameraKey& a, const CameraKey& b) { return arriveTime(a) < arriveTime(b); });
		}

		//演出("gimmicks")時刻は秒、入り・抜けは拍で書いてある
		if (root.Has("gimmicks") && root["gimmicks"].IsArray())
		{
			const float spb = (result.bpm > 0.0f) ? 60.0f / result.bpm : 0.5f;	//1拍の秒数
			for (const auto& g : root["gimmicks"].arrayValue)
			{
				GimmickEvent e;
				std::string type = g["type"].AsString("");
				if (type == "speed") e.type = GimmickType::Speed;
				else if (type == "rise") e.type = GimmickType::Rise;
				else continue;	//まだ作っていない種類は読み飛ばす

				e.start = g["start"].AsFloat(0.0f);
				e.end = g["end"].AsFloat(0.0f);
				e.easeIn = g["easeIn"].AsFloat(0.0f) * spb;
				e.easeOut = g["easeOut"].AsFloat(0.0f) * spb;
				e.speed = g["speed"].AsFloat(1.0f);
				e.height = std::clamp(g["height"].AsFloat(1.0f), 0.05f, 10.0f);	//下から戻る：何秒前の高さまで上がるか
				e.wait = std::clamp(g["wait"].AsFloat(0.5f), 0.0f, 10.0f);		//下から戻る：上がった所で待つ秒数
				e.riseSec = std::clamp(g["riseSec"].AsFloat(0.15f), 0.0f, 2.0f);	//下から戻る：下から上がるのにかける秒数
				//かかるレーン："lanes":[0,1,2]。書いていなければ全レーン（今までの譜面もそのまま）
				e.lanes = (1u << Layout::kMaxLanes) - 1u;	//全部のレーン（12/14 白黒レーン）
				if (g.Has("lanes") && g["lanes"].IsArray())
				{
					e.lanes = 0u;
					for (const auto& l : g["lanes"].arrayValue)
					{
						int lane = l.AsInt(-1);
						if (lane >= 0 && lane < Gimmick::kLanes) e.lanes |= 1u << lane;	//そのレーンのビットを立てる
					}
					if (e.lanes == 0u) continue;	//レーンが1本もない演出は読み飛ばす
				}

				if (e.end <= e.start) continue;
				result.gimmicks.push_back(e);
			}
		}

		//キー音
		if (root.Has("keys") && root["keys"].IsArray())
		{
			for (const auto& k : root["keys"].arrayValue)
			{
				KeyEvent e;
				e.time = k["time"].AsFloat(0.0f);
				e.tonic = ((k["tonic"].AsInt(0) % 12) + 12) % 12;
				e.minor = (k["mode"].AsString("major") == "minor");
				result.keys.push_back(e);
			}
		}

		//レーンの動き("lanes")
		if (root.Has("lanes") && root["lanes"].IsArray())
		{
			for (const auto& jl : root["lanes"].arrayValue)
			{
				LaneShow::Lane l;
				l.id = jl["id"].AsInt(-1);
				l.key = std::clamp(jl["key"].AsInt(0), 0, 5);
				l.parent = jl["parent"].AsInt(-1);
				l.birth = jl["birth"].AsFloat(-1.0f);
				if (l.id < 0) continue;
				for (int c = 0; c < LaneShow::ChannelCount; c++)
				{
					const char* name = LaneShow::ChannelJson(c);
					if (!jl.Has(name) || !jl[name].IsArray()) continue;
					for (const auto& k : jl[name].arrayValue)
					{
						std::string e = k["ease"].AsString("smooth");
						LaneShow::Key key;
						key.time = k["t"].AsFloat(0.0f);
						key.value = k["v"].AsFloat(LaneShow::ChannelDefault(c));
						key.ease = (e == "step") ? LaneShow::Ease::Step : (e == "linear" || e == "liner") ? LaneShow::Ease::Linner : LaneShow::Ease::Smooth;
						l.ch[c].keys.push_back(key);
					}
					l.ch[c].Sort();
				}
				if (jl.Has("cuts") && jl["cuts"].IsArray())
				{
					for (const auto& k : jl["cuts"].arrayValue)
					{
						LaneShow::Cut cut;
						cut.time = k["time"].AsFloat(0.0f);
						cut.at = std::clamp(k["at"].AsFloat(0.5f), 0.0f, 1.0f);
						cut.mode = (k["mode"].AsString("short") == "curtain") ? LaneShow::CutMode::Curtain : LaneShow::CutMode::Short;
						cut.burn = std::clamp(k["burn"].AsFloat(0.45f), 0.12f, 2.0f);
						cut.from = std::clamp(k["from"].AsInt(0), -1, 1);
						l.cuts.push_back(cut);
					}
					std::sort(l.cuts.begin(), l.cuts.end(), [](const LaneShow::Cut& a, const LaneShow::Cut& b)
						{
							return a.time < b.time;
						});
				}
				result.lanes.push_back(l);
			}
		}

		// ── 音声ファイル名の読み込み ──
		if (root.Has("audioFile"))
			result.audioFile = root["audioFile"].AsString("");
		else if (root.Has("meta") && root["meta"].Has("audioFile"))
			result.audioFile = root["meta"]["audioFile"].AsString("");
		else
			result.audioFile = "";

		// ── ノーツ読み込み ──
		if (root.Has("notes") && root["notes"].IsArray())
		{
			for (const auto& n : root["notes"].arrayValue)
			{
				ChartNote note;
				note.lane = n["lane"].AsInt(0);
				note.type = n["type"].AsInt(0);
				note.time = n["time"].AsFloat(0.0f);

				//白黒の形（12/14 白黒レーン）："layer":"black" なら黒（lane 0＝左・1＝右）。"width" は白の幅
				if (!Layout::IsLegacy())
				{
					const bool black = n.Has("layer") && n["layer"].AsString("white") == "black";
					if (black) note.lane = Layout::White() + std::clamp(note.lane, 0, Layout::Black() - 1);
					else note.lane = std::clamp(note.lane, 0, Layout::White() - 1);
					note.width = black ? 1 : std::clamp(n["width"].AsInt(1), 1, Layout::White() - note.lane);
					if (note.IsFlick()) note.type = (int)ChartNoteType::TAP;	//フリックは作らない。タップとして読む
				}

				if (n.Has("spawnTime"))
					note.spawnTime = n["spawnTime"].AsFloat(-1.0f);

				// arrivalTime（ロングノーツの先端到達時刻。無ければtimeと同じにしておく）
				if (n.Has("arrivalTime"))
					note.arrivalTime = n["arrivalTime"].AsFloat(note.time);
				else
					note.arrivalTime = note.time;

				// フリック終点レーン（無ければ未設定=-1）
				if (n.Has("flickLaneTo"))
					note.flickLaneTo = n["flickLaneTo"].AsInt(-1);
				else
					note.flickLaneTo = -1;

				// ロングノーツの保持時間（無ければ arrivalTime と time の差から逆算）
				if (n.Has("holdDuration"))
					note.holdDuration = n["holdDuration"].AsFloat(0.0f);
				else
					note.holdDuration = std::max(0.0f, note.time - note.arrivalTime);

				// 出現位置（無ければレーン番号から自動配置）
				if (n.Has("spawnPos"))
				{
					const auto& sp = n["spawnPos"];
					note.spawnPos = Vector3(-sp["x"].AsFloat(), sp["y"].AsFloat(), sp["z"].AsFloat());
				}
				else if (!Layout::IsLegacy())
				{
					note.spawnPos = Layout::JudgePos(note.lane);	//白黒の形は形から決める（ハイウェイで奥に出し直す）（12/14 白黒レーン）
				}
				else
				{
					float laneX = -310.0f + (1660.0f / 6.0f) * note.lane + (1660.0f / 12.0f);
					note.spawnPos = Vector3(-laneX, -55.0f, -210.0f);
				}

				// 判定位置（無ければレーン番号から自動配置）
				if (n.Has("judgePos"))
				{
					const auto& jp = n["judgePos"];
					note.judgePos = Vector3(-jp["x"].AsFloat(), jp["y"].AsFloat(), jp["z"].AsFloat());
				}
				else if (!Layout::IsLegacy())
				{
					note.judgePos = Layout::JudgePos(note.lane);	//（12/14 白黒レーン）
				}
				else
				{
					float laneX = -310.0f + (660.0f / 6.0f) * note.lane + (660.0f / 12.0f);
					note.judgePos = Vector3(-laneX, -55.0f, -210.0f);
				}

				// ベジェ曲線の制御点（あれば）
				if (n.Has("path") && n["path"].IsArray())
				{
					for (const auto& p : n["path"].arrayValue)
					{
						note.controlPoints.emplace_back(
							-p["x"].AsFloat(), p["y"].AsFloat(), p["z"].AsFloat()
						);
					}
				}

				// フィナーレ演出用：螺旋パラメータ（無ければ0=螺旋なし）
				if (n.Has("spiralTurns"))
					note.spiralTurns = n["spiralTurns"].AsFloat(0.0f);
				if (n.Has("spiralRadius"))
					note.spiralRadius = n["spiralRadius"].AsFloat(0.0f);

				//移動するロングの曲がり点
				if (n.Has("turns") && n["turns"].IsArray())
				{
					for (const auto& tr : n["turns"].arrayValue)
					{
						LaneTurn t;
						t.time = tr["time"].AsFloat(0.0f);
						t.lane = tr["lane"].AsInt(note.lane);
						if (t.lane < 0 || t.lane >= (Layout::IsLegacy() ? 6 : Layout::White())) continue;	//白黒の形では曲がるのは白の中だけ（12/14 白黒レーン）
						note.turns.push_back(t);
					}
					std::sort(note.turns.begin(), note.turns.end(),
						[](const LaneTurn& a, const LaneTurn& b) { return a.time < b.time; });
				}

				// 状態フラグの初期化
				note.judged = false;
				note.approcachPlayed = false;
				note.nextTickTime = note.arrivalTime;	//最初のチェックポイントをarrivalTimeに設定

				result.notes.push_back(note);
			}
			// 判定時刻の昇順にソート（描画・判定処理を楽にするため）
			std::sort(result.notes.begin(), result.notes.end(),
				[](const ChartNote& a, const ChartNote& b) {return a.time < b.time; });
		}

		// ── 判定円のキーフレーム読み込み ──
		if (Layout::IsLegacy() && root.Has("judgeCircles") && root["judgeCircles"].IsArray())	//白黒の形では使わない（12/14 白黒レーン）
		{
			for (const auto& jc : root["judgeCircles"].arrayValue)
			{
				int lane = jc["lane"].AsInt(-1);
				if (lane < 0 || lane >= (int)result.judgeCircles.size()) continue;

				auto& circle = result.judgeCircles[lane];
				circle.keyframe.clear();

				if (jc.Has("keyframe") && jc["keyframe"].IsArray())
				{
					for (const auto& k : jc["keyframe"].arrayValue)
					{
						ChartCircleKeyframe key;
						key.time = k["time"].AsFloat();
						float raw = k["x"].AsFloat();
						float spread = raw - kEditorRawCenterX;              // 中心からのズレ量だけ取り出す
						key.x = -(kEditorRawCenterX + spread * kXScale);     // 中心は固定、広がりだけ拡大

						key.y = k["y"].AsFloat() - 480.0f;
						key.z = k["z"].AsFloat();
						circle.keyframe.push_back(key);
					}
				}
				// 時刻順にソート
				std::sort(circle.keyframe.begin(), circle.keyframe.end(),
					[](const ChartCircleKeyframe& a, const ChartCircleKeyframe& b) {
						return a.time < b.time;
					});
			}
		}

		// ── ホーミングビームの読み込み ──
		if (root.Has("homingBeams") && root["homingBeams"].IsArray())
		{
			for (const auto& b : root["homingBeams"].arrayValue)
			{
				ChartHomingBeam beam;
				beam.chargeTime = b["chargeTime"].AsFloat(0.0f);
				beam.lockTime = b["lockTime"].AsFloat(0.0f);
				beam.hitTime = b["hitTime"].AsFloat(0.0f);
				InitBeamScatter(beam); // 探索中に表示するバラけた線の初期位置を決めておく
				result.homingBeams.push_back(beam);
			}
			// ロック時刻の昇順にソート
			std::sort(result.homingBeams.begin(), result.homingBeams.end(),
				[](const ChartHomingBeam& a, const ChartHomingBeam& b) { return a.lockTime < b.lockTime; });
		}

		result.success = true;
		return result;
	}
}
