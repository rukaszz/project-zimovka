#ifndef ZIMOVKA_TESTS_TESTSTAGE1DATA_HPP_
#define ZIMOVKA_TESTS_TESTSTAGE1DATA_HPP_

/**
 * @file TestStage1Data.hpp
 * @brief ボスフェーズテスト専用ステージ設定
 *
 * TestStage1
 * - BOSS_SPAWN_TICK = 0  : 1tick目で即ボスを起動する
 * - EVENTS = {}          : 通常敵スポーンなし → 自然なゲームオーバーが発生しない
 * - stage_clear_duration_ticks = 10: クリア演出を短縮しタイムアウトを回避する
 *
 * 使用例:
 * @code
 *   // ボスフェーズテスト
 *   pipeline.StartRun(640.0f, 720.0f, 42, TestStage1::MakeConfig());
 *   pipeline.UpdateTick(dt, no_input);  // tick_index=0 → StartBossPhase 発火
 * @endcode
 *
 * 被弾テスト用ステージは tests/stage/HitStageData.hpp を参照
 */

#include <array>

#include "zimovka/events/EnemySpawnEvent.hpp"
#include "zimovka/stages/StageConfig.hpp"

namespace TestStage1{

// 通常敵スポーンなし(空配列)
inline constexpr std::array<zimovka::EnemySpawnEvent, 0> EVENTS{};

// BOSS_SPAWN_TICK=0: 1tick目のUpdateTickでtick_index_=0 >= 0となり即座にBossフェーズへ移行
inline constexpr std::uint64_t BOSS_SPAWN_TICK            = 0;
inline constexpr std::uint64_t STAGE_CLEAR_DURATION_TICKS = 10;

inline zimovka::StageConfig MakeConfig(){
    return {
        .boss_spawn_tick            = BOSS_SPAWN_TICK,
        .stage_clear_duration_ticks = STAGE_CLEAR_DURATION_TICKS,
        .spawn_events               = EVENTS,
    };
}

}   // namespace TestStage1

#endif  // ZIMOVKA_TESTS_TESTSTAGE1DATA_HPP_
