#ifndef ZIMOVKA_TESTS_TESTSTAGE1DATA_HPP_
#define ZIMOVKA_TESTS_TESTSTAGE1DATA_HPP_

/**
 * @file TestStage1Data.hpp
 * @brief テスト専用ステージ設定 (プロダクションコードからは使用禁止)
 *
 * UpdatePipeline のテストに使用する最小ステージ設定を定義する.
 *
 * TestStage1
 * - BOSS_SPAWN_TICK = 0  : 1 tick 目で即ボスを起動する
 * - EVENTS = {}          : 通常敵スポーンなし → 自然なゲームオーバーが発生しない
 * - stage_clear_duration_ticks = 10 : クリア演出を短縮しタイムアウトを回避する
 *
 * HitStage
 * - 自機の真上に敵1体を配置し AimedSpread 1発 (500px/s) を繰り返す
 * - W=640, H=720 環境での自機初期位置 (320, 576) へ向けて弾を発射する
 * - 初弾ディレイ 60 tick, 以降 90 tick 間隔
 * - 衝突は tick_index≒115, hit_applied は tick_index≒123
 * - BOSS_SPAWN_TICK = 10000 : テスト範囲ではボスが出現しない
 *
 * 使用例:
 * @code
 *   // ボスフェーズテスト
 *   pipeline.StartRun(640.0f, 720.0f, 42, TestStage1::MakeConfig());
 *   pipeline.UpdateTick(dt, no_input);  // tick_index=0 → StartBossPhase 発火
 *
 *   // 被弾テスト
 *   pipeline.StartRun(640.0f, 720.0f, 42, HitStage::MakeConfig());
 *   // UpdateTick を繰り返すと約 123 tick 後に hit_applied == true になる
 * @endcode
 */

#include <array>
#include "zimovka/events/EnemySpawnEvent.hpp"
#include "zimovka/stages/StageConfig.hpp"
#include "zimovka/systems/enemy/EnemyAttackPattern.hpp"
#include "zimovka/systems/enemy/EnemySpawnParams.hpp"

namespace TestStage1{

// 通常敵スポーンなし(空配列)
inline constexpr std::array<zimovka::EnemySpawnEvent, 0> EVENTS{};

// BOSS_SPAWN_TICK=0 : 1 tick 目の UpdateTick で tick_index_=0 >= 0 となり即座に Boss フェーズへ移行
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

// ─────────────────────────────────────────────────────────────────────────────
// HitStage: 被弾テスト用ステージ設定
// ─────────────────────────────────────────────────────────────────────────────
namespace HitStage{

// 自機の真上 (320, 100) に敵を1体配置する
// 自機初期位置: (W*0.5, H*0.8) = (320, 576) @ W=640, H=720
// 弾道: (0, 1) 方向, 速度 500 px/s
//   - 初弾ディレイ 60: tick_index=59 で初回発射
//   - 衝突: tick_index≒115, hit_applied: tick_index≒123
//   - 追加被弾: 無敵終了後さらに約 270 tick 周期
// hp=100 により AdvanceToHitApplied 中の自機弾発射で敵が死なない
inline constexpr zimovka::EnemySpawnParams ENEMY_PARAMS{
    .position                 = {320.0f, 100.0f},
    .hp                       = 100,
    .attack_pattern           = zimovka::EnemyAttackPattern::AimedSpread,
    .fire_bullet_count        = 1,
    .fire_spread_rad          = 0.0f,
    .fire_bullet_speed        = 500.0f,
    .initial_fire_delay_ticks = 60,
    .fire_interval_ticks      = 90,
};

inline constexpr std::array<zimovka::EnemySpawnEvent, 1> EVENTS{{
    {.tick = 0, .params = ENEMY_PARAMS}
}};

// BOSS_SPAWN_TICK=10000: テスト範囲(〜700tick)でボスが出現しない
inline constexpr std::uint64_t BOSS_SPAWN_TICK            = 10000;
inline constexpr std::uint64_t STAGE_CLEAR_DURATION_TICKS = 10;

inline zimovka::StageConfig MakeConfig(){
    return {
        .boss_spawn_tick            = BOSS_SPAWN_TICK,
        .stage_clear_duration_ticks = STAGE_CLEAR_DURATION_TICKS,
        .spawn_events               = EVENTS,
    };
}

}   // namespace HitStage

#endif  // ZIMOVKA_TESTS_TESTSTAGE1DATA_HPP_
