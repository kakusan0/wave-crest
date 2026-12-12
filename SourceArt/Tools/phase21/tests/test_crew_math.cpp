// Phase 21a: unit tests for Source/MyProject/CrewMath.h (no engine needed).
// Build (Windows, VS developer prompt): cl /EHsc /std:c++17 /utf-8 /I ..\..\..\..\Source\MyProject test_crew_math.cpp
#include "CrewMath.h"
#include <cmath>
#include <cstdio>

using namespace CrewMath;
static int Fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL line %d: %s\n", __LINE__, #c); ++Fails; } } while (0)

static int Parse(const wchar_t* T, FCmd* Out) { return ParseQuick(T, Out, 8); }
static const FCmd* Find(const FCmd* C, int N, ECmd T)
{
	for (int I = 0; I < N; ++I) { if (C[I].Type == T) { return &C[I]; } }
	return nullptr;
}

int main()
{
	FCmd C[8];
	int N;

	// the plan's example: rudder word + heading = turn that way to the heading, plus depth and engine
	N = Parse(L"面舵、針路 090、深さ 150、強速", C);
	CHECK(N == 3);
	CHECK(Find(C, N, ECmd::Heading) && Find(C, N, ECmd::Heading)->Value == 90.f && Find(C, N, ECmd::Heading)->Turn == 1);
	CHECK(Find(C, N, ECmd::Depth) && Find(C, N, ECmd::Depth)->Value == 150.f);
	CHECK(Find(C, N, ECmd::Engine) && Find(C, N, ECmd::Engine)->Value == 3.f);
	CHECK(!Find(C, N, ECmd::Rudder));

	// rudder alone, with degrees, full, back to midships
	N = Parse(L"取舵15度", C);
	CHECK(N == 1 && C[0].Type == ECmd::Rudder && C[0].Value == -15.f);
	N = Parse(L"おもかじいっぱい", C);
	CHECK(N == 1 && C[0].Value == 30.f);
	N = Parse(L"面舵", C);
	CHECK(N == 1 && C[0].Value == 15.f);
	N = Parse(L"舵中央", C);
	CHECK(N == 1 && C[0].Type == ECmd::Rudder && C[0].Value == 0.f);

	// numbers: full-width, kanji both ways, kana read-out
	N = Parse(L"針路０４５", C);
	CHECK(N == 1 && C[0].Value == 45.f && C[0].Turn == 0);
	N = Parse(L"深さ百五十", C);
	CHECK(N == 1 && C[0].Value == 150.f);
	N = Parse(L"針路一八〇", C);
	CHECK(N == 1 && C[0].Value == 180.f);
	N = Parse(L"取舵、針路まるきゅうまる", C);
	CHECK(N == 1 && C[0].Type == ECmd::Heading && C[0].Value == 90.f && C[0].Turn == -1);

	// steady
	N = Parse(L"ヨーソロー", C);
	CHECK(N == 1 && C[0].Type == ECmd::Heading && C[0].Value < 0.f);
	N = Parse(L"針路270ようそろ", C);
	CHECK(N == 1 && C[0].Value == 270.f);

	// depth words
	N = Parse(L"潜望鏡深度", C);
	CHECK(N == 1 && C[0].Type == ECmd::Depth && C[0].Value == 18.f);
	N = Parse(L"浮上", C);
	CHECK(N == 1 && C[0].Type == ECmd::Depth && C[0].Value == 0.f);
	N = Parse(L"緊急浮上", C);
	CHECK(N == 1 && C[0].Type == ECmd::EmergencyBlow);

	// engine: longest word wins
	N = Parse(L"後進全速", C);
	CHECK(N == 1 && C[0].Value == -3.f);
	N = Parse(L"前進微速", C);
	CHECK(N == 1 && C[0].Value == 1.f);
	N = Parse(L"機関停止", C);
	CHECK(N == 1 && C[0].Type == ECmd::Engine && C[0].Value == 0.f);

	// weapons, sonar, targets
	N = Parse(L"魚雷発射", C);
	CHECK(N == 1 && C[0].Type == ECmd::Fire && C[0].Weapon == EWeapon::Torpedo);
	N = Parse(L"目標S2、ミサイル発射", C);
	CHECK(N == 2 && C[0].Type == ECmd::Target && C[0].Index == 1 && C[1].Weapon == EWeapon::Missile);
	N = Parse(L"デコイ発射", C);
	CHECK(N == 1 && C[0].Type == ECmd::Decoy);
	N = Parse(L"機雷敷設", C);
	CHECK(N == 1 && C[0].Weapon == EWeapon::Mine);
	N = Parse(L"アクティブ・ソナー", C);
	CHECK(N == 1 && C[0].Type == ECmd::Sonar && C[0].bOn);
	N = Parse(L"次の目標", C);
	CHECK(N == 1 && C[0].Type == ECmd::Target && C[0].Index == -1);
	N = Parse(L"撃ち方やめ", C);
	CHECK(N == 1 && C[0].Type == ECmd::Cancel);
	N = Parse(L"状況報告", C);
	CHECK(N == 1 && C[0].Type == ECmd::Report);

	// not understood: for the LLM
	CHECK(Parse(L"あの船の後ろにつけ", C) == 0);
	CHECK(Parse(L"SSN", C) == 0);

	// validation
	FBoatState S;
	S.DepthM = 50.f;
	S.ReachM = 120.f;
	FCmd V;
	V.Type = ECmd::Depth; V.Value = 150.f;
	CHECK(Validate(V, S) == EVerdict::TooDeepForFloor);
	V.Value = 100.f;
	CHECK(Validate(V, S) == EVerdict::Ok);
	S.ReachM = 10000.f;
	V.Value = 600.f;
	CHECK(Validate(V, S) == EVerdict::Ok);                     // past the test depth (490 m): allowed, with a warning
	V.Value = 800.f;
	CHECK(Validate(V, S) == EVerdict::BelowCrush);             // past the collapse depth (730 m)
	V.Type = ECmd::Rudder; V.Value = 40.f;
	CHECK(Validate(V, S) == EVerdict::Clamped && V.Value == 30.f);
	V.Type = ECmd::Engine; V.Value = 5.f;
	CHECK(Validate(V, S) == EVerdict::Clamped && V.Value == 3.f);
	V.Type = ECmd::Heading; V.Value = 360.f;
	CHECK(Validate(V, S) == EVerdict::Ok && V.Value == 0.f);
	V.Type = ECmd::Fire; V.Weapon = EWeapon::Missile;
	CHECK(Validate(V, S) == EVerdict::MissileTooDeep);
	S.DepthM = 18.f;
	CHECK(Validate(V, S) == EVerdict::NoTarget);
	S.NumContacts = 2;
	CHECK(Validate(V, S) == EVerdict::Ok);
	V.Weapon = EWeapon::Torpedo; S.bTubeFree = false;
	CHECK(Validate(V, S) == EVerdict::TubesBusy);
	V.Type = ECmd::Target; V.Index = 6;
	CHECK(Validate(V, S) == EVerdict::Ok);   // numbers are checked against the sonar's list in the pawn
	S.NumContacts = 0;
	CHECK(Validate(V, S) == EVerdict::NoContact);
	S.NumContacts = 2;
	S.bEmergencyBlow = true;
	V.Type = ECmd::Depth; V.Value = 40.f;
	CHECK(Validate(V, S) == EVerdict::Blowing);

	// heading error: the short way, or the ordered way until within 10 degrees
	CHECK(std::fabs(HeadingErrorDeg(350.f, 10.f, 0) - 20.f) < 1e-3f);
	CHECK(std::fabs(HeadingErrorDeg(10.f, 350.f, 0) + 20.f) < 1e-3f);
	CHECK(std::fabs(HeadingErrorDeg(0.f, 270.f, 1) - 270.f) < 1e-3f);
	CHECK(std::fabs(HeadingErrorDeg(0.f, 90.f, -1) + 270.f) < 1e-3f);
	CHECK(std::fabs(HeadingErrorDeg(0.f, 355.f, 1) + 5.f) < 1e-3f);

	// the helmsman brings the boat round to the ordered heading without overshooting (the pawn's turn model)
	for (const float Kn : { 4.f, 12.f, 28.f })
	{
		using namespace SubmarineMath;
		const float Speed = Kn * KnToMs;
		float Hdg = 0.f, Rudder = 0.f, MaxPast = 0.f;
		int Turn = 1;
		const float Want = 270.f;   // come right the long way
		for (int I = 0; I < 20 * 1200; ++I)
		{
			const float Dt = 0.05f;
			const float Yaw = YawRateDegS(Speed, Rudder);
			float Err = HeadingErrorDeg(Hdg, Want, Turn);
			if (std::fabs(Err) < 10.f) { Turn = 0; }
			Rudder = StepRudder(Rudder, HelmRudderDeg(Err, Yaw), Dt);
			Hdg = std::fmod(Hdg + YawRateDegS(Speed, Rudder) * Dt + 360.f, 360.f);
			if (Turn == 0) { const float E = HeadingErrorDeg(Hdg, Want, 0); MaxPast = E < MaxPast ? E : MaxPast; }
		}
		const float Left = HeadingErrorDeg(Hdg, Want, 0);
		std::printf("helm %.0f kn: off by %.2f deg after 20 min, overshoot %.2f deg\n", Kn, Left, -MaxPast);
		CHECK(std::fabs(Left) < 0.5f);
		CHECK(-MaxPast < 1.5f);
	}
	// 21c: whole sentence understood or not (partly understood goes to the AI)
	{
		bool W = false;
		CHECK(ParseQuick(L"面舵、針路 090、深さ 150、強速", C, 8, &W) == 3 && W);
		CHECK(ParseQuick(L"針路をまるきゅうまるにしろ", C, 8, &W) == 1 && W);
		CHECK(ParseQuick(L"深さ百メートルだ", C, 8, &W) == 1 && W);
		CHECK(ParseQuick(L"ヨーソロー", C, 8, &W) == 1 && W);
		CHECK(ParseQuick(L"後進いっぱい", C, 8, &W) == 1 && W && C[0].Value == -3.f);
		CHECK(ParseQuick(L"全速で南へ", C, 8, &W) == 1 && !W);
		CHECK(ParseQuick(L"コンテナ船にミサイルを撃て", C, 8, &W) == 1 && !W);
		CHECK(ParseQuick(L"アクティブを止めろ、パッシブに戻せ", C, 8, &W) >= 1 && !W);
		CHECK(ParseQuick(L"おはよう副長", C, 8, &W) == 0 && !W);
	}

	// 21e: misheard words put back by their reading (the speech engine's katakana)
	{
		auto Fix = [](const wchar_t* K, bool bDigit = false) { return FixByReading(K, bDigit); };
		CHECK(Fix(L"オオシンイッパイ") == L"後進いっぱい");          // 往診いっぱい
		CHECK(Fix(L"ホオシンイッパイ") == L"後進いっぱい");          // 方針一杯
		CHECK(Fix(L"トルカズイッパイ") == L"取舵いっぱい");          // 取る数いっぱい
		CHECK(Fix(L"トリカジイッパイ") == L"取舵いっぱい");          // 鳥火事いっぱい
		CHECK(Fix(L"オリカジイッパイ") == L"取舵いっぱい");
		CHECK(Fix(L"モモカジ") == L"面舵");                        // 桃火事
		CHECK(Fix(L"オモカジ") == L"面舵");
		CHECK(Fix(L"チンロ") == L"針路");                          // 陳路
		CHECK(Fix(L"ミギニ") == L"みぎに");
		CHECK(Fix(L"ヘンシンシロ") == L"変針しろ");                // 変身しろ
		CHECK(Fix(L"デス", true) == L"S");                         // デス3
		CHECK(Fix(L"デス", false) == L"です");
		CHECK(Fix(L"ゼンシンゼンソク") == L"前進全速");
		CHECK(Fix(L"タンカアヲオエ") == L"タンカーを追え");
		CHECK(Fix(L"タンカアヲオイ") == L"タンカーを追い");           // not タンカー方位 (21e in game)
		CHECK(Fix(L"ドヘンシンシロ") == L"ど変針しろ");               // 度変身しろ: the ど stays
		CHECK(Fix(L"オモカシ") == L"面舵");                           // おもかし (kana only, read without the engine)
		CHECK(Fix(L"チョオソク") == L"強速");                         // 潮速
		CHECK(Fix(L"ヨーソロー") == L"ヨーソロー");                   // the long-vowel mark (kana run read without the engine)
		CHECK(Fix(L"タンカー") == L"タンカー");
		CHECK(Fix(L"ゼンジュンコオミサイルハッシャ") == L"ぜん巡航ミサイル発射");   // 全巡航ミサイル (real microphone): not 前進
		CHECK(Fix(L"ゼンシンハンソク") == L"前進半速");
		CHECK(AddsOrderWord(L"全身", Fix(L"ゼンシン")));                 // 全身、半速 (real microphone): 前進
		CHECK(AddsOrderWord(L"要素ロー", Fix(L"ヨウソロー")));            // 要素ロー -> ヨーソロー
		CHECK(Fix(L"ケイロ") == L"針路" && AddsOrderWord(L"経路", L"針路"));
		CHECK(!AddsOrderWord(L"前進", Fix(L"ゼンシン")));                 // written right: left alone
		CHECK(!AddsOrderWord(L"原則", Fix(L"ゲンソク")));                 // 減速 is not an order word to bring in
		CHECK(SailorDigits(L"面舵、経路、マルキュウマル") == L"面舵、経路、090");
		CHECK(SailorDigits(L"針路ヒトハチマル") == L"針路180");
		CHECK(SailorDigits(L"まるにさん") == L"まるにさん");             // only the sailor's names, three of them
		CHECK(SailorDigits(L"サンマル") == L"サンマル");
		CHECK(Fix(L"スイチョクハッシャノジュンコオミサイルハッシャ") == L"垂直発射の巡航ミサイル発射");   // not 潜航 (real microphone, 12-06)
		CHECK(Fix(L"トルスウイッパイ").find(L"追い") == std::wstring::npos);   // 取る数いっぱい: ウイ is not 追い (exact words only)
		CHECK(Fix(L"センボオキョオシンド") == L"潜望鏡深度");
		CHECK(Fix(L"ゲンソクシロ") == L"減速しろ");               // not 全速
		CHECK(Fix(L"フカクモグレ") == L"ふかくもぐれ");
		bool bCh = false;
		FixByReading(L"オオシンイッパイ", false, &bCh);
		CHECK(bCh);
		bCh = false;
		FixByReading(L"コオシンイッパイ", false, &bCh);
		CHECK(!bCh);
		bCh = false;
		FixByReading(L"ヨーソロー", false, &bCh);
		CHECK(!bCh);                                              // heard right: the run keeps how it was written
		bool W = false;
		CHECK(ParseQuick(Fix(L"オオシンイッパイ").c_str(), C, 8, &W) == 1 && W && C[0].Value == -3.f);
		CHECK(ParseQuick((Fix(L"トリカジイッパイ")).c_str(), C, 8, &W) == 1 && W && C[0].Type == ECmd::Rudder && C[0].Value == -30.f);

		// input speech harness regression: never corrupt natural bridge phrases into false order words
		bCh = false;
		const std::wstring DiveClause = FixByReading(L"センコオカノオナスイイキマデイッテ", false, &bCh);
		CHECK(!bCh);
		CHECK(DiveClause.find(L"潜望鏡") == std::wstring::npos);
		CHECK(DiveClause.find(L"可能") != std::wstring::npos && DiveClause.find(L"水域") != std::wstring::npos);
		CHECK(!AddsOrderWord(L"潜行可能な水域まで行って", DiveClause));
		CHECK(Fix(L"シンロヲヘンコオシロ").find(L"潜航") == std::wstring::npos && Fix(L"シンロヲヘンコオシロ").find(L"変更") != std::wstring::npos);
		CHECK(Fix(L"ソノママシンコオシロ").find(L"潜航") == std::wstring::npos && Fix(L"ソノママシンコオシロ").find(L"進行") != std::wstring::npos);
		CHECK(Fix(L"ヒガシノホオコオヘススメ").find(L"報告") == std::wstring::npos && Fix(L"ヒガシノホオコオヘススメ").find(L"方向") != std::wstring::npos);
		CHECK(Fix(L"ヒジョオジタイ").find(L"浮上") == std::wstring::npos && Fix(L"ヒジョオジタイ").find(L"非常") != std::wstring::npos);
		CHECK(Fix(L"コオソクデハシレ").find(L"強速") == std::wstring::npos && Fix(L"コオソクデハシレ").find(L"高速") != std::wstring::npos);
		CHECK(Fix(L"ゴエイカンヲネラエ") == L"護衛艦を狙え");
	}

	// fire at a point: bearing and range
	{
		auto Fix = [](const wchar_t* K) { return FixByReading(K, false); };
		FCmd C[8];
		bool W = false;
		int N = ParseQuick(L"方位 090、距離 5 km に魚雷発射", C, 8, &W);
		CHECK(N == 1 && W && C[0].Type == ECmd::Fire && C[0].Weapon == EWeapon::Torpedo && C[0].AimBearing == 90.f && C[0].AimKm == 5.f);
		N = ParseQuick(L"北東 3 キロにミサイル発射", C, 8, &W);
		CHECK(N == 1 && W && C[0].Weapon == EWeapon::Missile && C[0].AimBearing == 45.f && C[0].AimKm == 3.f);
		N = ParseQuick(L"方位ひとはちまる、2000 メートルに機雷敷設", C, 8, &W);
		CHECK(N == 1 && W && C[0].Weapon == EWeapon::Mine && C[0].AimBearing == 180.f && C[0].AimKm == 2.f);
		N = ParseQuick(L"距離 4 キロに魚雷撃て", C, 8, &W);
		CHECK(N == 1 && W && C[0].AimBearing < 0.f && C[0].AimKm == 4.f);   // straight ahead
		N = ParseQuick(L"方位 270", C, 8, &W);
		CHECK(N == 1 && W && C[0].Type == ECmd::Heading && C[0].Value == 270.f);   // no fire: still a heading
		N = ParseQuick(L"面舵、方位 090、距離 5 キロに魚雷発射", C, 8, &W);
		CHECK(N == 2 && Find(C, N, ECmd::Rudder) && Find(C, N, ECmd::Fire) && Find(C, N, ECmd::Fire)->AimBearing == 90.f);
		N = ParseQuick(L"北東へ", C, 8, &W);
		CHECK(N == 0 && !W);
		FBoatState S;
		S.NumContacts = 0;
		FCmd M;
		M.Type = ECmd::Fire;
		M.Weapon = EWeapon::Missile;
		CHECK(Validate(M, S) == EVerdict::NoTarget);
		M.AimKm = 5.f;
		M.AimBearing = 370.f;
		CHECK(Validate(M, S) == EVerdict::Ok && M.AimBearing == 10.f);
		M.Weapon = EWeapon::Mine;
		M.AimKm = 9.f;
		CHECK(Validate(M, S) == EVerdict::Clamped && M.AimKm == MineAimMaxKm);
		CHECK(Fix(L"ホオイマルキュウマルキョリゴキロニギョライハッシャ") == L"方位090距離5キロに魚雷発射" ||
			Fix(L"ホオイマルキュウマルキョリゴキロニギョライハッシャ").find(L"距離") != std::wstring::npos);
		const std::wstring F = Fix(L"ホクトオサンキロニミサイルハッシャ");
		CHECK(F.find(L"北東") != std::wstring::npos && F.find(L"キロ") != std::wstring::npos);
	}

	// 21f: tasks
	{
		FCmd C[8];
		bool W = false;
		int N = ParseQuick(L"哨戒しろ", C, 8, &W);
		CHECK(N == 1 && W && C[0].Type == ECmd::Task && C[0].Task == ETask::Patrol);
		N = ParseQuick(L"S3 を追尾", C, 8, &W);
		CHECK(N == 2 && Find(C, N, ECmd::Task) && Find(C, N, ECmd::Task)->Task == ETask::Follow && Find(C, N, ECmd::Target));
		N = ParseQuick(L"回避", C, 8, &W);
		CHECK(N == 1 && C[0].Task == ETask::Evade);
		N = ParseQuick(L"帰港せよ", C, 8, &W);
		CHECK(N == 1 && W && C[0].Task == ETask::GoToPort);
		FBoatState S;
		FCmd T;
		T.Type = ECmd::Task;
		T.Task = ETask::Follow;
		S.NumContacts = 0;
		CHECK(Validate(T, S) == EVerdict::NoContact);
		S.NumContacts = 2;
		CHECK(Validate(T, S) == EVerdict::Ok);
		T.Task = ETask::Patrol;
		S.NumContacts = 0;
		CHECK(Validate(T, S) == EVerdict::Ok);
		CHECK(FollowEngineOrder(10.f) == 3 && FollowEngineOrder(4.f) == 2 && FollowEngineOrder(3.f) == 1 && FollowEngineOrder(1.f) == 0);
		CHECK(PatrolLegHeading(300.f, 1) == 30.f && PatrolLegHeading(0.f, 4) == 0.f);
		// 20l: TMA legs alternate across the bearing; a plotted track is trailed 3 km astern
		CHECK(TmaLegHeading(350.f, 0, 50.f) == 40.f && TmaLegHeading(10.f, 1, 50.f) == 320.f && TmaLegHeading(90.f, 2, 40.f) == 130.f);
		CHECK(!TmaGoodEnough(1) && TmaGoodEnough(2));
		CHECK(std::fabs(TrailHeadingDeg(10000.f, 0.f, 0.f, 0.f)) < 0.01f);                    // still target: straight at it
		CHECK(std::fabs(TrailHeadingDeg(10000.f, 3000.f, 0.f, 7.f) - 0.f) < 0.01f);           // heading east: aim 3 km west of it
		CHECK(std::fabs(TrailHeadingDeg(0.f, 10000.f, 7.f, 0.f) - 106.7f) < 0.2f);
		CHECK(TaskDepth(100.f, 20.f, 0.f) == 0.f && TaskDepth(100.f, 500.f, 0.f) == 100.f && TaskDepth(100.f, 60.f, 0.f) == 50.f);
		CHECK(CaptainChoice(0, 1e9f, false) == ETask::Patrol && CaptainChoice(2, 1.5f, true) == ETask::Evade
			&& CaptainChoice(2, 1.5f, false) == ETask::Follow && CaptainChoice(1, 9.f, true) == ETask::Follow);
		// 20i + 21f: AI captain evades escort threat / enemy torpedo and drops decoy with beam evasion
		CHECK(CaptainChoice(1, 5.f, false, true, false) == ETask::Evade);
		CHECK(CaptainChoice(0, 1e9f, false, false, true) == ETask::Evade);
		// captain's destination (GoToPort) takes priority over Follow/Patrol, while survival (Evade) still overrides
		CHECK(CaptainChoice(2, 5.f, false, false, false, true) == ETask::GoToPort);
		CHECK(CaptainChoice(0, 1e9f, false, false, false, true) == ETask::GoToPort);
		CHECK(CaptainChoice(2, 1.5f, true, false, false, true) == ETask::Evade);
		CHECK(CaptainChoice(1, 5.f, false, true, false, true) == ETask::Evade);
		CHECK(CaptainChoice(0, 1e9f, false, false, true, true) == ETask::Evade);
		CHECK(CaptainShouldDropDecoy(1800.f, 0.f) && !CaptainShouldDropDecoy(3000.f, 0.f) && !CaptainShouldDropDecoy(1200.f, 5.f));
		CHECK(CaptainTorpEvadeHeadingDeg(350.f) == 80.f && CaptainTorpEvadeHeadingDeg(90.f) == 180.f);

		// voice destination without opening world map (Japanese aliases & ASCII port names)
		N = ParseQuick(L"横浜に向かえ", C, 8, &W);
		CHECK(N == 1 && W && C[0].Type == ECmd::Voyage && C[0].PortName == L"Yokohama");
		N = ParseQuick(L"シンガポールへ航海", C, 8, &W);
		CHECK(N == 1 && W && C[0].Type == ECmd::Voyage && C[0].PortName == L"Singapore");
		N = ParseQuick(L"真珠湾に帰港", C, 8, &W);
		CHECK(N == 1 && W && C[0].Type == ECmd::Voyage && C[0].PortName == L"Pearl Harbor");
		N = ParseQuick(L"ホノルル", C, 8, &W);
		CHECK(N == 1 && W && C[0].Type == ECmd::Voyage && C[0].PortName == L"Honolulu");
		N = ParseQuick(L"Busan へ行け", C, 8, &W);
		CHECK(N == 1 && W && C[0].Type == ECmd::Voyage && C[0].PortName == L"Busan");
		CHECK(Validate(C[0], S) == EVerdict::Ok);

		// conditional dive (dive_when_deep) & voice mode switch
		N = ParseQuick(L"潜行", C, 8, &W);
		CHECK(N == 1 && W && C[0].Type == ECmd::Depth && C[0].Value == 40.f);
		N = ParseQuick(L"潜行可能な水域まで行って、潜行して、", C, 8, &W);
		CHECK(N == 1 && C[0].Type == ECmd::Task && C[0].Task == ETask::DiveWhenDeep && C[0].Value == 40.f);
		S.ReachM = 8.f;   // shallow harbour: DiveWhenDeep is accepted where direct Depth 40 would be TooDeepForFloor
		CHECK(Validate(C[0], S) == EVerdict::Ok);
		N = ParseQuick(L"沖に出て深さ150まで潜航しろ", C, 8, &W);
		CHECK(N == 1 && C[0].Type == ECmd::Task && C[0].Task == ETask::DiveWhenDeep && C[0].Value == 150.f);
		CHECK(Validate(C[0], S) == EVerdict::Ok);
		N = ParseQuick(L"艦長モード", C, 8, &W);
		CHECK(N == 1 && W && C[0].Type == ECmd::Mode && C[0].bOn);
		N = ParseQuick(L"副長モード", C, 8, &W);
		CHECK(N == 1 && W && C[0].Type == ECmd::Mode && !C[0].bOn);
	}

	// v0.24: the captain's answer to the XO's proposal, and the tactical layer's rules
	{
		FCmd C[8];
		bool W = false;
		for (const wchar_t* Yes : { L"よし、やれ", L"よしやれ", L"許可する", L"実行", L"実行せよ", L"承認" })
		{
			const int N = ParseQuick(Yes, C, 8, &W);
			CHECK(N == 1 && W && C[0].Type == ECmd::Approve && C[0].bOn);
		}
		for (const wchar_t* No : { L"却下", L"待て", L"不許可" })
		{
			const int N = ParseQuick(No, C, 8, &W);
			CHECK(N == 1 && W && C[0].Type == ECmd::Approve && !C[0].bOn);
		}
		FBoatState S;
		FCmd A; A.Type = ECmd::Approve;
		CHECK(Validate(A, S) == EVerdict::Ok);
		FCmd I; I.Type = ECmd::Intent;
		CHECK(Validate(I, S) == EVerdict::Unknown);
		I.Text = L"隠密で釜山へ";
		CHECK(Validate(I, S) == EVerdict::Ok);

		// when to ask the LLM: captain mode needs standing orders (event or every 30 s); XO mode only on events, one at a time
		CHECK(!TacticalShouldAsk(true, false, true, 100.f, false, 0.f));
		CHECK(TacticalShouldAsk(true, true, true, 0.f, false, 0.f));
		CHECK(!TacticalShouldAsk(true, true, false, 10.f, false, 0.f));
		CHECK(TacticalShouldAsk(true, true, false, TacticalPeriodS, false, 0.f));
		CHECK(TacticalShouldAsk(false, false, true, 0.f, false, 0.f));
		CHECK(!TacticalShouldAsk(false, false, true, 0.f, true, 0.f));
		CHECK(!TacticalShouldAsk(false, false, true, 0.f, false, 5.f));
		CHECK(!TacticalShouldAsk(false, true, false, 100.f, false, 0.f));

		// the LLM captain may steer, but weapons are proposed to the player and it cannot change its own mode or orders
		FCmd F; F.Type = ECmd::Fire;
		CHECK(CaptainTierUse(F) == ETierUse::Propose);
		FCmd D; D.Type = ECmd::Depth;
		CHECK(CaptainTierUse(D) == ETierUse::Run);
		FCmd M; M.Type = ECmd::Mode;
		CHECK(CaptainTierUse(M) == ETierUse::Drop);
		CHECK(CaptainTierUse(I) == ETierUse::Drop);
		FCmd T; T.Type = ECmd::Task; T.Task = ETask::Evade;
		CHECK(CaptainTierUse(T) == ETierUse::Run);

		// the ready-made answer to an incoming torpedo: decoy, beam it, full ahead, deep (not past the floor)
		FCmd P[4];
		CHECK(TorpProposal(350.f, 3000.f, P) == 4);
		CHECK(P[0].Type == ECmd::Decoy && P[1].Type == ECmd::Heading && P[1].Value == 80.f);
		CHECK(P[2].Type == ECmd::Engine && P[2].Value == 3.f && P[3].Type == ECmd::Depth && P[3].Value == 380.f);
		TorpProposal(0.f, 120.f, P);
		CHECK(P[3].Value == 110.f);

		// the reflex guard on the LLM's depth
		CHECK(TacticalDepthGuard(1800.f, 100.f, false) == 490.f);
		CHECK(TacticalDepthGuard(300.f, 150.f, true) == 150.f);
		CHECK(TacticalDepthGuard(80.f, 150.f, true) == 80.f);
		CHECK(TacticalDepthGuard(-5.f, 50.f, false) == 0.f);
	}

	// v0.31: the set course (設定針路) by voice, and the helmsman's turn to it on the rudder
	{
		bool W = false;
		N = ParseQuick(L"設定針路に戻せ", C, 8, &W);
		CHECK(N == 1 && C[0].Type == ECmd::Course && C[0].Value < 0.f && W);   // not 「舵戻せ」 (midships)
		N = ParseQuick(L"設定針路をとれ", C, 8, &W);
		CHECK(N == 1 && C[0].Type == ECmd::Course && C[0].Value < 0.f && W);
		N = ParseQuick(L"設定進路に戻してくれ", C, 8, &W);
		CHECK(N == 1 && C[0].Type == ECmd::Course && C[0].Value < 0.f && W);
		N = ParseQuick(L"航路に戻れ", C, 8, &W);
		CHECK(N == 1 && C[0].Type == ECmd::Course && C[0].Value < 0.f && W);
		N = ParseQuick(L"針路 090 に設定", C, 8, &W);
		CHECK(N == 1 && C[0].Type == ECmd::Course && C[0].Value == 90.f && W);
		N = ParseQuick(L"針路をまるきゅうまるに設定しろ", C, 8, &W);
		CHECK(N == 1 && C[0].Type == ECmd::Course && C[0].Value == 90.f && W);
		N = ParseQuick(L"設定針路 270", C, 8, &W);
		CHECK(N == 1 && C[0].Type == ECmd::Course && C[0].Value == 270.f && W);
		N = ParseQuick(L"設定針路に戻せ、前進全速", C, 8, &W);
		CHECK(N == 2 && Find(C, N, ECmd::Course) && Find(C, N, ECmd::Engine) && Find(C, N, ECmd::Engine)->Value == 3.f && !Find(C, N, ECmd::Rudder));
		N = ParseQuick(L"舵戻せ", C, 8, &W);
		CHECK(N == 1 && C[0].Type == ECmd::Rudder && C[0].Value == 0.f);   // midships is still midships
		N = ParseQuick(L"針路 090", C, 8, &W);
		CHECK(N == 1 && C[0].Type == ECmd::Heading && C[0].Value == 90.f);
		FCmd V; V.Type = ECmd::Course; V.Value = 450.f;
		CHECK(Validate(V, FBoatState()) == EVerdict::Ok && V.Value == 90.f);

		// the rudder taken for the turn, by how far there is to turn
		CHECK(CourseTurnRudderDeg(5.f) == 10.f && CourseTurnRudderDeg(-30.f) == -15.f && CourseTurnRudderDeg(80.f) == 20.f
			&& CourseTurnRudderDeg(-150.f) == -30.f);
		CHECK(CourseAimAlongKm(10.f, 100.f) == 16.f && CourseAimAlongKm(97.f, 100.f) == 100.f);
		CHECK(HelmKeepsSetCourse(true, true, ETask::None) && !HelmKeepsSetCourse(true, true, ETask::Evade)
			&& !HelmKeepsSetCourse(false, true, ETask::None) && !HelmKeepsSetCourse(true, false, ETask::None));

		// the turn on the rudder: never more rudder than taken, the order moved as the A / D keys move it, no overshoot
		using namespace SubmarineMath;
		for (const float Want : { 30.f, 120.f, 300.f })
		{
			const float Speed = 12.f * KnToMs;
			float Hdg = 0.f, Rudder = 0.f, Ordered = 0.f, MaxRudder = 0.f, MaxPast = 0.f;
			const float Taken = CourseTurnRudderDeg(HeadingErrorDeg(Hdg, Want, 0));
			bool bDone = false;
			float DoneAt = -1.f;
			for (int I = 0; I < 20 * 600; ++I)
			{
				const float Dt = 0.05f;
				const float Yaw = YawRateDegS(Speed, Rudder);
				const float Err = HeadingErrorDeg(Hdg, Want, 0);
				if (!bDone && CourseTurnDone(Err, Yaw)) { bDone = true; DoneAt = I * Dt; }
				Ordered = StepRudder(Ordered, CourseTurnHelmDeg(Err, Yaw, Taken), Dt, HelmOrderRateDegS);
				Rudder = StepRudder(Rudder, Ordered, Dt);
				MaxRudder = std::fabs(Rudder) > MaxRudder ? std::fabs(Rudder) : MaxRudder;
				Hdg = std::fmod(Hdg + YawRateDegS(Speed, Rudder) * Dt + 360.f, 360.f);
				const float E = HeadingErrorDeg(Hdg, Want, 0);
				if (E * Taken < 0.f) { MaxPast = std::fabs(E) > MaxPast ? std::fabs(E) : MaxPast; }
			}
			std::printf("course turn to %.0f: rudder %.0f (max %.1f), steady after %.0f s, overshoot %.2f deg\n", Want, Taken, MaxRudder, DoneAt, MaxPast);
			CHECK(bDone && MaxRudder <= std::fabs(Taken) + 0.01f && MaxPast < 1.5f);
			CHECK(std::fabs(HeadingErrorDeg(Hdg, Want, 0)) < 0.5f);
		}
	}

	// v0.31: several targets in one fire order
	{
		FCmd C[8];
		bool W = false;
		int N = ParseQuick(L"S3 と S5 に魚雷発射", C, 8, &W);
		CHECK(N == 4 && W && C[0].Type == ECmd::Target && C[0].Index == 2 && C[1].Type == ECmd::Fire && C[1].Value == 0.f
			&& C[2].Type == ECmd::Target && C[2].Index == 4 && C[3].Type == ECmd::Fire);
		N = ParseQuick(L"S1、S2、S4 に魚雷 1 本ずつ発射", C, 8, &W);
		CHECK(N == 6 && W && C[0].Index == 0 && C[2].Index == 1 && C[4].Index == 3 && C[5].Type == ECmd::Fire);
		N = ParseQuick(L"S3 と S5 にそれぞれ 2 本ずつ魚雷を撃て", C, 8, &W);
		CHECK(N == 4 && W && C[1].Type == ECmd::Fire && C[1].Value == 2.f && C[3].Value == 2.f);
		N = ParseQuick(L"S4 に魚雷 2 本発射", C, 8, &W);
		CHECK(N == 2 && W && C[0].Index == 3 && C[1].Type == ECmd::Fire && C[1].Value == 2.f);
		N = ParseQuick(L"S2 と S6 にミサイル発射、前進全速", C, 8, &W);
		CHECK(N == 5 && W && C[1].Weapon == EWeapon::Missile && C[3].Weapon == EWeapon::Missile && C[2].Index == 5 && C[4].Type == ECmd::Engine);
		N = ParseQuick(L"S2 に魚雷 2 本", C, 8, &W);
		CHECK(N == 2 && W && C[0].Index == 1 && C[1].Type == ECmd::Fire && C[1].Value == 2.f);
		N = ParseQuick(L"S1 と S2 にミサイル 1 発ずつ", C, 8, &W);
		CHECK(N == 4 && W && C[1].Type == ECmd::Fire && C[1].Weapon == EWeapon::Missile && C[2].Index == 1);
		N = ParseQuick(L"S2 に魚雷", C, 8, &W);   // no count, no fire word: only the target (as before)
		CHECK(N == 1 && C[0].Type == ECmd::Target);
		// unchanged: one target, the selected one, a point
		N = ParseQuick(L"S3 に魚雷発射", C, 8, &W);
		CHECK(N == 2 && W && C[0].Index == 2 && C[1].Type == ECmd::Fire && C[1].Value == 0.f);
		N = ParseQuick(L"魚雷発射", C, 8, &W);
		CHECK(N == 1 && W && C[0].Type == ECmd::Fire);
		N = ParseQuick(L"方位 090、距離 5 キロに魚雷発射", C, 8, &W);
		CHECK(N == 1 && C[0].Type == ECmd::Fire && C[0].AimKm == 5.f);
		N = ParseQuick(L"S3 を目標に", C, 8, &W);
		CHECK(N == 1 && C[0].Type == ECmd::Target && C[0].Index == 2);
	}

	// v0.32: the passage to a destination (surfaced by the coast / among ships, dived in open empty water)
	{
		CHECK(TransitSurfaced(false, 12.f, 0, false));          // by the coast
		CHECK(TransitSurfaced(false, 80.f, 4, false));          // among ships
		CHECK(!TransitSurfaced(false, 80.f, 1, false));         // open, empty water
		CHECK(TransitSurfaced(true, 22.f, 1, false));           // the margin: still surfaced at 22 km
		CHECK(!TransitSurfaced(true, 30.f, 1, false));          // dives past 25 km with few ships
		CHECK(!TransitSurfaced(false, 5.f, 6, true));           // ordered to stay hidden
		CHECK(IntentIsStealth(L"\u898B\u3064\u304B\u3089\u306A\u3044\u3088\u3046\u91DC\u5C71\u3078") && !IntentIsStealth(L"\u91DC\u5C71\u3078"));
		// a ship head-on 6 km ahead at 7 m/s, the boat north at 6 m/s: altered to starboard
		FTraffic H; H.X = 6000.f; H.Y = 0.f; H.VX = -7.f; H.VY = 0.f;
		float T = 0.f;
		CHECK(CpaM(H, 0.f, 6.f, T) < 1.f && T > 400.f && T < 500.f);
		const float Off = AvoidOffsetDeg(&H, 1, 0.f, 6.f);
		std::printf("head-on: offset %+.0f, cpa then %.0f m\n", Off, WorstCpaM(&H, 1, Off, 6.f));
		CHECK(Off > 0.f && WorstCpaM(&H, 1, Off, 6.f) >= CpaSafeM);
		// a ship 3 km off to port going the same way: nothing to do
		FTraffic P; P.X = 0.f; P.Y = -3000.f; P.VX = 6.f; P.VY = 0.f;
		CHECK(AvoidOffsetDeg(&P, 1, 0.f, 6.f) == 0.f);
		// a ship crossing from starboard to port ahead: kept clear of
		FTraffic C; C.X = 4000.f; C.Y = 4000.f; C.VX = 0.f; C.VY = -6.f;
		const float OffC = AvoidOffsetDeg(&C, 1, 0.f, 6.f);
		std::printf("crossing: offset %+.0f, cpa then %.0f m\n", OffC, WorstCpaM(&C, 1, OffC, 6.f));
		CHECK(OffC != 0.f && WorstCpaM(&C, 1, OffC, 6.f) >= CpaSafeM);
		// the alteration is held while it still clears (no swinging), and dropped once the course clears well
		CHECK(AvoidOffsetHoldDeg(&H, 1, 0.f, 6.f, 40.f) == 40.f);
		CHECK(AvoidOffsetHoldDeg(&P, 1, 0.f, 6.f, 30.f) == 0.f);
		// AvoidHeadingDeg: no swinging on a borderline pass, even with the velocity estimate wobbling
		{
			bool bAv = false;
			float Hold = AvoidHeadingDeg(&H, 1, 0.f, 6.f, false, 0.f, bAv);
			CHECK(bAv && Hold > 0.f && Hold < 90.f);
			int Changes = 0;
			for (int K = 0; K < 40; ++K)
			{
				FTraffic W = H;
				W.VY = (K % 2 ? 0.4f : -0.4f);   // a wobble in the estimate
				W.X -= K * 13.f * 0.5f;          // half a second on
				bool bA2 = false;
				const float Nh = AvoidHeadingDeg(&W, 1, 0.f, 6.f, true, Hold, bA2);
				Changes += std::fabs(Nh - Hold) > 1.f ? 1 : 0;
				Hold = Nh;
			}
			std::printf("borderline pass: held %.0f, %d changes in 40 steps\n", Hold, Changes);
			CHECK(Changes <= 2);
			// past the ship and opening: back on the course
			FTraffic Past; Past.X = -3000.f; Past.Y = 1500.f; Past.VX = -7.f;
			bool bA3 = true;
			CHECK(AvoidHeadingDeg(&Past, 1, 0.f, 6.f, true, Hold, bA3) == 0.f && !bA3);
		}
		// a ship far off (20 km) is not looked at
		FTraffic F; F.X = 20000.f; F.VX = -7.f;
		CHECK(AvoidOffsetDeg(&F, 1, 0.f, 6.f) == 0.f);
	}

	std::printf("%s (%d failures)\n", Fails ? "FAILED" : "all passed", Fails);
	return Fails ? 1 : 0;
}
