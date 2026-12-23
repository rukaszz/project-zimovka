#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>
#include <string>

#include "zimovka/app/RunOutcome.hpp"
#include "zimovka/events/GameplayTickEvents.hpp"
#include "zimovka/input/Action.hpp"
#include "zimovka/input/InputState.hpp"
#include "zimovka/statistics/RunStatisticsCollector.hpp"

#include "TestStage1Data.hpp"

using zimovka::Action;
using zimovka::GameplayTickEvents;
using zimovka::InputState;
using zimovka::RunOutcome;
using zimovka::RunStatisticsCollector;
using zimovka::UpdatePipeline;

namespace{

/**
 * @brief ObserveTick用の共通ヘルパ
 * UpdatePipelineをStartRun済みの状態で提供する
 *
 */
struct PipelineFixture{
    UpdatePipeline pipeline;
    PipelineFixture(){
        pipeline.StartRun(640.0f, 720.0f, 42, TestStage1::MakeConfig());
    }
};

// AppendRunToCsv用ヘルパ
// RunStatisticsCollector::PARENT_CSV_PATH に合わせたパス
const std::filesystem::path CSV_DIR{"./docs/gameplay_stats"};

/**
 * @brief CSV_DIRを存在させる(なければ作る)
 */
void EnsureCsvDir(){
    std::filesystem::create_directories(CSV_DIR);
}

/**
 * @brief CSV_DIR内のsession*.csvを全て削除する
 * テスト前後のクリーンアップに使用する
 */
void CleanupSessionCsvFiles(){
    if(!std::filesystem::exists(CSV_DIR)){
        return;
    }
    for(const auto& entry : std::filesystem::directory_iterator(CSV_DIR)){
        const std::string name = entry.path().filename().string();
        if(name.starts_with("session") && name.ends_with(".csv")){
            std::filesystem::remove(entry.path());
        }
    }
}

/**
 * @brief CSV_DIR内のsession*.csvを1件探す
 * @return 見つかったパス (見つからなければ空パス)
 */
std::filesystem::path FindSessionCsvFile(){
    if(!std::filesystem::exists(CSV_DIR)){
        return {};
    }
    for(const auto& entry : std::filesystem::directory_iterator(CSV_DIR)){
        const std::string name = entry.path().filename().string();
        if(name.starts_with("session") && name.ends_with(".csv")){
            return entry.path();
        }
    }
    return {};
}

} // namespace

// ──────────────────────────────────────────────────────
// Reset
// ──────────────────────────────────────────────────────
/**
 * @brief Reset()後はstats_の全フィールドがゼロになること
 * run_index_カウンタはリセットされないが，stats_.run_index_はゼロになる
 *
 */
TEST(RunStatisticsCollectorTest, Reset_ClearsAllFields){
    RunStatisticsCollector collector;
    PipelineFixture fix;

    // いくつかのTickを回して統計に値を入れる
    GameplayTickEvents ev;
    ev.weapon.shot_fired     = true;
    ev.player_hit            = true;
    ev.weapon.reload_started = true;
    collector.ObserveTick({}, ev, fix.pipeline);
    collector.ObserveTick({}, ev, fix.pipeline);
    // ここで初期化
    collector.Reset();
    // 初期化後の状態をチェック
    const auto& s = collector.GetStatistics();
    EXPECT_EQ(s.run_index_,            0u);
    EXPECT_EQ(s.run_outcome,           0u);
    EXPECT_EQ(s.simulated_ticks,       0u);
    EXPECT_EQ(s.shoot_pressed,         0u);
    EXPECT_EQ(s.shots_fired,           0u);
    EXPECT_EQ(s.shot_spawn_failures,   0u);
    EXPECT_EQ(s.reload_started,        0u);
    EXPECT_EQ(s.reload_completed,      0u);
    EXPECT_EQ(s.confirmed_hits,        0u);
    EXPECT_EQ(s.ammo_exhaustion_count, 0u);
    EXPECT_EQ(s.ammo_exhausted_ticks,  0u);
}

// ──────────────────────────────────────────────────────
// Finish
// ──────────────────────────────────────────────────────
/**
 * @brief Finish()でrun_index_が0, 1, 2と順番に付与されること
 * Reset()を挟んでもカウンタは継続する
 *
 */
TEST(RunStatisticsCollectorTest, Finish_SetsRunIndex){
    RunStatisticsCollector collector;

    collector.Finish(RunOutcome::Cleared);
    EXPECT_EQ(collector.GetStatistics().run_index_, 0u);

    collector.Reset();
    collector.Finish(RunOutcome::Gameover);
    EXPECT_EQ(collector.GetStatistics().run_index_, 1u);

    collector.Reset();
    collector.Finish(RunOutcome::Aborted);
    EXPECT_EQ(collector.GetStatistics().run_index_, 2u);
}

/**
 * @brief Finish()でrun_outcomeがRunOutcomeのenumと対応する値になること
 *
 */
TEST(RunStatisticsCollectorTest, Finish_SetsRunOutcome){
    RunStatisticsCollector collector;

    collector.Finish(RunOutcome::Cleared);
    EXPECT_EQ(collector.GetStatistics().run_outcome,
              static_cast<std::uint8_t>(RunOutcome::Cleared));

    collector.Reset();
    collector.Finish(RunOutcome::Gameover);
    EXPECT_EQ(collector.GetStatistics().run_outcome,
              static_cast<std::uint8_t>(RunOutcome::Gameover));

    collector.Reset();
    collector.Finish(RunOutcome::Aborted);
    EXPECT_EQ(collector.GetStatistics().run_outcome,
              static_cast<std::uint8_t>(RunOutcome::Aborted));
}

// ──────────────────────────────────────────────────────
// ObserveTick
// ──────────────────────────────────────────────────────
/**
 * @brief 毎Tickでsimulated_ticksが1ずつ増えることを確認
 *
 */
TEST(RunStatisticsCollectorTest, ObserveTick_IncrementsSimulatedTicks){
    RunStatisticsCollector collector;
    PipelineFixture fix;
    // Tick: 1
    collector.ObserveTick({}, {}, fix.pipeline);
    EXPECT_EQ(collector.GetStatistics().simulated_ticks, 1u);
    // Tick: 2
    collector.ObserveTick({}, {}, fix.pipeline);
    EXPECT_EQ(collector.GetStatistics().simulated_ticks, 2u);
}

/**
 * @brief shot_firedイベントでshots_firedが増える
 *
 */
TEST(RunStatisticsCollectorTest, ObserveTick_CountsShotFired){
    RunStatisticsCollector collector;
    PipelineFixture fix;
    // 発射
    GameplayTickEvents ev_fire;
    ev_fire.weapon.shot_fired = true;
    // イベントを渡して記録
    collector.ObserveTick({}, ev_fire, fix.pipeline);
    EXPECT_EQ(collector.GetStatistics().shots_fired, 1u);
    // イベントを渡していないとき，何も駆らわ無い
    collector.ObserveTick({}, {}, fix.pipeline); // shot_fired=false
    EXPECT_EQ(collector.GetStatistics().shots_fired, 1u);
}

/**
 * @brief Shoot押下フレームでshoot_pressedが増え，非押下では増えない
 *
 */
TEST(RunStatisticsCollectorTest, ObserveTick_CountsShootPressedFromInput){
    RunStatisticsCollector collector;
    PipelineFixture fix;
    // 発射
    InputState shoot_input;
    shoot_input.SetPressed(Action::Shoot);
    shoot_input.SetHeld(Action::Shoot, true);
    // 発射入力を記録
    collector.ObserveTick(shoot_input, {}, fix.pipeline);
    EXPECT_EQ(collector.GetStatistics().shoot_pressed, 1u);
    // 非押下のTick
    collector.ObserveTick({}, {}, fix.pipeline);
    EXPECT_EQ(collector.GetStatistics().shoot_pressed, 1u);
}

/**
 * @brief reload_started/reload_completedイベントがそれぞれ正しくカウントされる
 *
 */
TEST(RunStatisticsCollectorTest, ObserveTick_CountsReloadEvents){
    RunStatisticsCollector collector;
    PipelineFixture fix;

    GameplayTickEvents ev;
    ev.weapon.reload_started   = true;
    ev.weapon.reload_completed = true;
    collector.ObserveTick({}, ev, fix.pipeline);
    EXPECT_EQ(collector.GetStatistics().reload_started,   1u);
    EXPECT_EQ(collector.GetStatistics().reload_completed, 1u);
    // イベントなし
    collector.ObserveTick({}, {}, fix.pipeline);
    EXPECT_EQ(collector.GetStatistics().reload_started,   1u);
    EXPECT_EQ(collector.GetStatistics().reload_completed, 1u);
}

/**
 * @brief player_hitイベントでconfirmed_hitsが増え，それ以外では増えない
 *
 */
TEST(RunStatisticsCollectorTest, ObserveTick_CountsConfirmedHits){
    RunStatisticsCollector collector;
    PipelineFixture fix;

    GameplayTickEvents ev;
    ev.player_hit = true;
    collector.ObserveTick({}, ev, fix.pipeline);
    EXPECT_EQ(collector.GetStatistics().confirmed_hits, 1u);
    // イベントなし
    collector.ObserveTick({}, {}, fix.pipeline);
    EXPECT_EQ(collector.GetStatistics().confirmed_hits, 1u);
}

/**
 * @brief shot_spawn_failuresはspawn_failedイベントでカウントされる
 *
 */
TEST(RunStatisticsCollectorTest, ObserveTick_ShotSpawnFailures_UsesSpawnFailed){
    RunStatisticsCollector collector;
    PipelineFixture fix;

    // spawn_failed=true, reload_started=falseの場合 → failures が増える
    GameplayTickEvents ev_fail;
    ev_fail.weapon.spawn_failed   = true;
    ev_fail.weapon.reload_started = false;
    collector.ObserveTick({}, ev_fail, fix.pipeline);
    EXPECT_EQ(collector.GetStatistics().shot_spawn_failures, 1u);

    // reload_started=trueのみの場合 → failuresは増えない
    GameplayTickEvents ev_reload;
    ev_reload.weapon.spawn_failed   = false;
    ev_reload.weapon.reload_started = true;
    collector.ObserveTick({}, ev_reload, fix.pipeline);
    EXPECT_EQ(collector.GetStatistics().shot_spawn_failures, 1u); // 増えていない
}

/**
 * @brief 弾薬が十分にある状態ではammo_exhaustion_count/ammo_exhausted_ticksが増えない
 *
 */
TEST(RunStatisticsCollectorTest, ObserveTick_NoExhaustion_WhenAmmoAvailable){
    RunStatisticsCollector collector;
    PipelineFixture fix;

    // TestStage1::MakeConfig()の初期状態はmax_ammo > 0
    // かつ initial_reserve_ammo > 0 → 自動リロードなど発生しない
    for(int i = 0; i < 10; ++i){
        collector.ObserveTick({}, {}, fix.pipeline);
    }
    EXPECT_EQ(collector.GetStatistics().ammo_exhaustion_count, 0u);
    EXPECT_EQ(collector.GetStatistics().ammo_exhausted_ticks,  0u);
}

/**
 * @brief ObserveTick後にmagazine_ammo/reserve_ammoがpipelineの状態に追従する
 *
 */
TEST(RunStatisticsCollectorTest, ObserveTick_UpdatesMagazineAndReserveSnapshot){
    RunStatisticsCollector collector;
    PipelineFixture fix;

    collector.ObserveTick({}, {}, fix.pipeline);
    // pipelineの値を取得
    const auto& expected = fix.pipeline.GetPlayerWeaponSystem().GetState();
    // 収集した値とpipelineの値が同じ
    EXPECT_EQ(collector.GetStatistics().magazine_ammo, expected.ammo);
    EXPECT_EQ(collector.GetStatistics().reserve_ammo,  expected.reserve_ammo);
}

/**
 * @brief 枯渇中にReset()→再び枯渇を観測すると1回目としてカウントされるか
 * Reset()はwas_ammo_exhausted_フラグをfalseにリセットするため，
 * 次の枯渇は新規イベントとして記録される
 *
 */
TEST(RunStatisticsCollectorTest, ObserveTick_CountsExhaustionAndRecovery){
    // ボスが長時間出現しない設定でPipelineを起動
    UpdatePipeline pipeline;
    {
        zimovka::StageConfig cfg;
        cfg.boss_spawn_tick            = 100'000;
        cfg.stage_clear_duration_ticks = 10;
        pipeline.StartRun(640.0f, 720.0f, 42, cfg);
    }

    RunStatisticsCollector collector;

    // 連続射撃で弾薬を枯渇させる (ammo=0 && reserve_ammo=0にさせる)
    InputState shoot_input;
    shoot_input.SetPressed(Action::Shoot);
    shoot_input.SetHeld(Action::Shoot, true);

    const float dt = 1.0f / 60.0f;
    constexpr int max_ticks = 2000;
    bool reached_exhaustion = false;
    // ループで弾を消費
    for(int i = 0; i < max_ticks; ++i){
        const auto events = pipeline.UpdateTick(dt, shoot_input);
        collector.ObserveTick(shoot_input, events, pipeline);

        const auto& state = pipeline.GetPlayerWeaponSystem().GetState();
        if(state.ammo == 0 && state.reserve_ammo == 0){
            reached_exhaustion = true;
            break;
        }
    }

    ASSERT_TRUE(reached_exhaustion)
        << "Could not exhaust ammo within " << max_ticks << " ticks";
    EXPECT_EQ(collector.GetStatistics().ammo_exhaustion_count, 1u);

    // 枯渇状態のままReset() → was_ammo_exhausted_がfalseにリセットされる
    collector.Reset();
    ASSERT_EQ(collector.GetStatistics().ammo_exhaustion_count, 0u);

    // 再度ObserveTick()→pipelineはまだ枯渇状態→弾切れ1回目として記録される
    const auto events_after = pipeline.UpdateTick(dt, shoot_input);
    collector.ObserveTick(shoot_input, events_after, pipeline);
    EXPECT_EQ(collector.GetStatistics().ammo_exhaustion_count, 1u);
}

// ──────────────────────────────────────────────────────
// AppendRunToCsv
// ──────────────────────────────────────────────────────
/**
 * @brief MakeCsvPath()を呼ばない場合，session_csv_path_が空のためfalseが返る
 *
 */
TEST(RunStatisticsCollectorTest, AppendRunToCsv_EmptyPath_ReturnsFalse){
    RunStatisticsCollector collector;
    // MakeCsvPath()を呼ばない → session_csv_path_が空 → 出力失敗
    collector.Finish(RunOutcome::Aborted);
    EXPECT_FALSE(collector.AppendRunToCsv());
}

/**
 * @brief MakeCsvPath()でCSVパスが初期化され，AppendRunToCsv()でファイルが生成されること
 *
 */
TEST(RunStatisticsCollectorTest, AppendRunToCsv_ValidDirectory_CreatesFile){
    EnsureCsvDir();
    CleanupSessionCsvFiles();

    RunStatisticsCollector collector;
    collector.MakeCsvPath();  // セッション開始時のパス初期化
    collector.Reset();
    collector.Finish(RunOutcome::Cleared);
    ASSERT_TRUE(collector.AppendRunToCsv());

    const auto csv_path = FindSessionCsvFile();
    EXPECT_FALSE(csv_path.empty()) << "session CSV was not created in " << CSV_DIR;

    CleanupSessionCsvFiles();
}

/**
 * @brief 出力CSVの1行目がヘッダー行であること
 * 必須フィールド名が含まれることを確認する
 *
 */
TEST(RunStatisticsCollectorTest, AppendRunToCsv_HeaderContainsExpectedFields){
    EnsureCsvDir();
    CleanupSessionCsvFiles();

    RunStatisticsCollector collector;
    collector.MakeCsvPath();
    collector.Reset();
    collector.Finish(RunOutcome::Cleared);
    ASSERT_TRUE(collector.AppendRunToCsv());

    const auto csv_path = FindSessionCsvFile();
    ASSERT_FALSE(csv_path.empty());

    std::string header;
    {
        std::ifstream ifs(csv_path, std::ios::binary);
        std::getline(ifs, header);
    }
    CleanupSessionCsvFiles();

    ASSERT_FALSE(header.empty());
    EXPECT_NE(header.find("run_index"),             std::string::npos);
    EXPECT_NE(header.find("run_outcome"),           std::string::npos);
    EXPECT_NE(header.find("simulated_ticks"),       std::string::npos);
    EXPECT_NE(header.find("shots_fired"),           std::string::npos);
    EXPECT_NE(header.find("reload_started"),        std::string::npos);
    EXPECT_NE(header.find("reload_completed"),      std::string::npos);
    EXPECT_NE(header.find("confirmed_hits"),        std::string::npos);
    EXPECT_NE(header.find("ammo_exhaustion_count"), std::string::npos);
    EXPECT_NE(header.find("reserve_ammo"),          std::string::npos);
}

/**
 * @brief 複数Runを追記すると，ヘッダ1行+データN行になること
 * MakeCsvPath()はセッション中1回だけ呼べばよい
 *
 */
TEST(RunStatisticsCollectorTest, AppendRunToCsv_MultipleRuns_AppendsRows){
    EnsureCsvDir();
    CleanupSessionCsvFiles();

    RunStatisticsCollector collector;
    collector.MakeCsvPath();  // セッション開始時に1回だけ呼ぶ

    // Run 0
    collector.Reset();
    collector.Finish(RunOutcome::Cleared);
    ASSERT_TRUE(collector.AppendRunToCsv());

    // Run 1: MakeCsvPath()は不要(2回目以降は何もしない)
    collector.Reset();
    collector.Finish(RunOutcome::Gameover);
    ASSERT_TRUE(collector.AppendRunToCsv());

    // Run 2
    collector.Reset();
    collector.Finish(RunOutcome::Aborted);
    ASSERT_TRUE(collector.AppendRunToCsv());

    // ヘッダ1行 + データ3行 = 4行
    const auto csv_path = FindSessionCsvFile();
    ASSERT_FALSE(csv_path.empty());
    std::ifstream ifs(csv_path, std::ios::binary);
    int line_count = 0;
    std::string line;
    while(std::getline(ifs, line)){
        ++line_count;
    }
    CleanupSessionCsvFiles();

    EXPECT_EQ(line_count, 4);
}

/**
 * @brief 2回目のAppendRunToCsvでは既存ファイルにヘッダが追加されない
 *
 */
TEST(RunStatisticsCollectorTest, AppendRunToCsv_SecondCall_NoExtraHeader){
    EnsureCsvDir();
    CleanupSessionCsvFiles();

    RunStatisticsCollector collector;
    collector.MakeCsvPath();

    collector.Reset();
    collector.Finish(RunOutcome::Cleared);
    ASSERT_TRUE(collector.AppendRunToCsv());

    collector.Reset();
    collector.Finish(RunOutcome::Gameover);
    ASSERT_TRUE(collector.AppendRunToCsv());

    // "run_index" の出現回数が1回 (ヘッダのみ)
    const auto csv_path = FindSessionCsvFile();
    ASSERT_FALSE(csv_path.empty());
    std::ifstream ifs(csv_path, std::ios::binary);
    int header_count = 0;
    std::string line;
    while(std::getline(ifs, line)){
        if(line.find("run_index") != std::string::npos){
            ++header_count;
        }
    }
    CleanupSessionCsvFiles();

    EXPECT_EQ(header_count, 1);
}
