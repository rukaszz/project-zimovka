#ifndef ZIMOVKA_DEBUG_DEBUGSTATS_HPP_
#define ZIMOVKA_DEBUG_DEBUGSTATS_HPP_

#include <cstddef>
#include <cstdint>

#include "zimovka/stages/StagePhase.hpp"
#include "zimovka/systems/boss/BossAttackStep.hpp"
#include "zimovka/systems/boss/BossStatus.hpp"

namespace zimovka{
/**
 * @brief ゲームのデバッグに用いる情報を管理する構造体
 * 
 */
struct DebugStats{
    // 弾関係の変数
    std::size_t   active_enemy_bullets          = 0;
    std::size_t   enemy_bullet_capacity         = 0;
    std::size_t   player_vs_enemy_bullet_checks = 0;  // player vs 敵弾チェック数
    std::size_t   player_bullet_vs_enemy_checks = 0;  // 自機弾 vs enemy チェック数
    std::size_t   active_player_bullets         = 0;
    std::size_t   player_bullet_capacity        = 0;
    // weapon
    std::uint32_t ammo                     = 0;
    std::uint32_t max_ammo                 = 0;
    std::uint32_t reserve_ammo             = 0;
    std::uint32_t max_reserve_ammo         = 0;
    std::uint32_t cooldown_ticks_remaining = 0;
    std::uint32_t reload_ticks_remaining   = 0;
    // player
    std::uint32_t player_lives            = 0;
    std::uint32_t player_invincible_ticks = 0;
    // boss
    BossStatus     boss_status      = BossStatus::Inactive;
    std::int32_t  boss_hp           = 0;
    std::size_t    boss_index       = 0;
    BossAttackStep boss_attack_step = BossAttackStep::AimedPressure;
    // stage
    StageStatement stage_state               = StageStatement::Normal;
    std::uint64_t  tick_index                = 0;
    std::uint64_t  stage_clear_ticks_elapsed = 0;

    // ゲームの情報
    // 更新遅延によるUpdate実行回数の計測用
    std::size_t max_update_steps    = 0;
    std::size_t zero_update_frames  = 0;
    std::size_t multi_update_frames = 0;
    // 平均値
    float       frame_ms            = 0.0f;   // 待機時間を含む1フレーム時間
    float       processing_ms       = 0.0f;   // FPSキャップを覗いたフレーム時間(待機時間を含む)
    float       update_ms           = 0.0f;
    float       render_ms           = 0.0f;
    // 最大値
    float       max_frame_ms        = 0.0f;
    float       max_processing_ms   = 0.0f;
    float       max_update_ms       = 0.0f;
    float       max_render_ms       = 0.0f;
    // リプレイ記録
    bool        recording           = false;
    std::size_t recorded_frames     = 0; 
};

}   // namespace zimovka

#endif  // ZIMOVKA_DEBUG_DEBUGSTATS_HPP_
