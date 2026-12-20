#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>
#include <string>

#include "zimovka/events/GameplayTickEvents.hpp"
#include "zimovka/input/Action.hpp"
#include "zimovka/input/InputState.hpp"
#include "zimovka/statistics/RunStatisticsCollector.hpp"

#include "TestStage1Data.hpp"

using zimovka::Action;
using zimovka::GameplayTickEvents;
using zimovka::InputState;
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

} // namespace

// ──────────────────────────────────────────────────────
// Reset
// ──────────────────────────────────────────────────────
/**
 * @brief Reset()後は全フィールドがゼロになること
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

// ──────────────────────────────────────────────────────
// OutputStatsCsv
// ──────────────────────────────────────────────────────
/**
 * @brief 存在しないディレクトリを指定した場合はfalseが返る
 * 
 */
TEST(RunStatisticsCollectorTest, OutputStatsCsv_InvalidDirectory_ReturnsFalse){
    RunStatisticsCollector collector;
    EXPECT_FALSE(collector.OutputStatsCsv("/nonexistent_zimovka_dir/stats"));
}

/**
 * @brief 有効なディレクトリを指定した場合はCSVファイルが生成されること
 *
 * ファイル名にタイムスタンプが付くためstemの前方一致で検索する
 */
TEST(RunStatisticsCollectorTest, OutputStatsCsv_ValidDirectory_CreatesFile){
    RunStatisticsCollector collector;
    // 一時フォルダパス構成
    // POSIXベースOSでは/tmpやTEMPなどか返る
    const auto tmp  = std::filesystem::temp_directory_path();
    const std::string stem = "zimovka_runstats_test";
    const std::string csv_path = (tmp / stem).string();

    ASSERT_TRUE(collector.OutputStatsCsv(csv_path));

    bool found = false;
    // 一時フォルダを探索して，zimovka_runstats_test_<timestamp>.csvのファイルを見つける
    for(const auto& entry : std::filesystem::directory_iterator(tmp)){
        const std::string fname = entry.path().filename().string();
        if(fname.starts_with(stem) && fname.ends_with(".csv")){
            found = true;
            std::filesystem::remove(entry.path());  // テスト用CSVは見つけたら消す
            break;
        }
    }
    EXPECT_TRUE(found) << "CSV file was not found in " << tmp;
}

/**
 * @brief 出力CSVの1行目がヘッダー行であること
 *
 * 必須フィールド名が含まれることを確認する
 */
TEST(RunStatisticsCollectorTest, OutputStatsCsv_HeaderContainsExpectedFields){
    RunStatisticsCollector collector;
    // 一時フォルダパス構成
    const auto tmp  = std::filesystem::temp_directory_path();
    const std::string stem = "zimovka_header_test";
    ASSERT_TRUE(collector.OutputStatsCsv((tmp / stem).string()));

    std::string header;
    for(const auto& entry : std::filesystem::directory_iterator(tmp)){
        const std::string fname = entry.path().filename().string();
        if(fname.starts_with(stem) && fname.ends_with(".csv")){
            std::ifstream ifs(entry.path(), std::ios::binary);
            // データを受け取ったらファイルは消す
            std::getline(ifs, header);
            std::filesystem::remove(entry.path());
            break;
        }
    }
    ASSERT_FALSE(header.empty());
    EXPECT_NE(header.find("simulated_ticks"),      std::string::npos);
    EXPECT_NE(header.find("shots_fired"),          std::string::npos);
    EXPECT_NE(header.find("reload_started"),       std::string::npos);
    EXPECT_NE(header.find("reload_completed"),     std::string::npos);
    EXPECT_NE(header.find("confirmed_hits"),       std::string::npos);
    EXPECT_NE(header.find("ammo_exhaustion_count"),std::string::npos);
    EXPECT_NE(header.find("reserve_ammo"),         std::string::npos);
}
