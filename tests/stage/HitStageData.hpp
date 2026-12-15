#ifndef ZIMOVKA_TESTS_STAGE_HITSTAGEDATA_HPP_
#define ZIMOVKA_TESTS_STAGE_HITSTAGEDATA_HPP_

/**
 * @file HitStageData.hpp
 * @brief 被弾テスト専用ステージ設定
 *
 * HitStage
 * - 自機の真上に敵1体を配置しAimedSpread1発(500px/s)を繰り返す
 * - W=640, H=720 環境での自機初期位置(320, 576)へ向けて弾を発射する
 * - 初弾は遅延60tickを入れ, 以降90tick間隔
 * - 衝突はtick_index≒115, hit_appliedはtick_index≒123
 * - BOSS_SPAWN_TICK = 10000: テスト範囲ではボスが出現しない
 * - hp=100 により AdvanceToHitApplied 中の自機弾発射で敵が死なない
 *
 * 使用例:
 * @code
 *   pipeline.StartRun(640.0f, 720.0f, 42, HitStage::MakeConfig());
 *   // UpdateTick を繰り返すと約 123 tick 後に hit_applied == true になる
 * @endcode
 */

#include <array>

#include "zimovka/events/EnemySpawnEvent.hpp"
#include "zimovka/stages/StageConfig.hpp"
#include "zimovka/systems/enemy/EnemyAttackPattern.hpp"
#include "zimovka/systems/enemy/EnemySpawnParams.hpp"

namespace HitStage{

// 自機の真上 (320, 100) に敵を1体配置する
// 自機初期位置: (W*0.5, H*0.8) = (320, 576) @ W=640, H=720
// 弾道: (0, 1) 方向, 速度 500 px/s
//   - 初弾ディレイ 60: tick_index=59で初回発射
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

#endif  // ZIMOVKA_TESTS_STAGE_HITSTAGEDATA_HPP_
