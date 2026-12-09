#ifndef ZIMOVKA_ENGINE_UPDATE_UPDATEPIPELINE_HPP_
#define ZIMOVKA_ENGINE_UPDATE_UPDATEPIPELINE_HPP_

#include "zimovka/core/DeterministicRng.hpp"
#include "zimovka/events/BulletCancelEvents.hpp"
#include "zimovka/events/GameplayTickEvents.hpp"
#include "zimovka/events/PlayerWeaponEvents.hpp"
#include "zimovka/events/BossTickEvents.hpp"
#include "zimovka/input/InputState.hpp"
#include "zimovka/stages/StageConfig.hpp"
#include "zimovka/stages/StagePhase.hpp"
#include "zimovka/systems/bullet/BulletSystem.hpp"
#include "zimovka/systems/collision/CollisionSystem.hpp"
#include "zimovka/systems/enemy/EnemySystem.hpp"
#include "zimovka/systems/spawn/EnemySpawner.hpp"
#include "zimovka/systems/bomb/PlayerBombSystem.hpp"
#include "zimovka/systems/boss/BossSystem.hpp"
#include "zimovka/systems/pattern/PatternSystem.hpp"
#include "zimovka/systems/player/PlayerSystem.hpp"
#include "zimovka/systems/player/PlayerState.hpp"
#include "zimovka/systems/player/PlayerWeaponSystem.hpp"

namespace zimovka{
/**
 * @brief 1固定Tickあたりの更新順序を管理し各システムのUpdate()を呼び出す
 *
 * 更新順: 自機移動 → 武器/発射 → 弾移動 → 衝突解決
 */
class UpdatePipeline{
private:
    // ワールドのサイズ
    float world_width_  = 0.0f;
    float world_height_ = 0.0f;
    // 決定論的乱数
    DeterministicRng gameplay_rng_{0};
    // 更新tick
    std::uint64_t tick_index_ = 0;
    // ステージ設定(StartRun時に設定される)
    std::uint64_t boss_spawn_tick_             = 0;
    std::uint64_t stage_clear_duration_ticks_  = 0;
    // ステージ進行管理
    StagePhase stage_phase_;
    // プレイヤー関連
    PlayerSystem       player_system_;
    PlayerState        player_state_;
    PlayerWeaponSystem player_weapon_system_;
    // 敵
    EnemySystem  enemy_system_;
    // ボス設定
    BossConfig   boss_config_;
    // ボス
    BossSystem   boss_system_;
    // 弾プール: enemy/playerを別プールで管理する
    BulletSystem enemy_bullets_{1200};
    BulletSystem player_bullets_{100};
    // 弾幕パターン
    PatternSystem pattern_system_;
    // 当たり判定
    CollisionSystem collision_system_;
    // ボム
    PlayerBombSystem bomb_system_;
    // 敵スポーン管理
    EnemySpawner enemy_spawner_;

    // 初期化
    void Initialize(float width, float height, const StageConfig& config);
    // 各段階のUpdate(UpdateTick()から順番に呼ばれる)
    void UpdatePlayer(float dt, const InputState& input);
    PlayerWeaponEvents UpdateWeapons(const InputState& input);
    void UpdateEnemy(float dt);
    BossTickEvents UpdateBoss(float dt);
    void UpdateProjectiles(float dt);
    void ResolveCollisions(
        bool& player_hit_out, 
        EnemyHitEvents& enemy_hit_out, 
        BossHitEvents& boss_hit_out, 
        BulletCancelEvents& bullet_cancel_out
    );
    PlayerBombEvents UpdateBomb(const InputState& input, bool player_hit);
    // ボス戦開始処理
    void StartBossPhase();

public:
    // 実行開始API
    void StartRun(
        float width, 
        float height, 
        DeterministicRng::Seed seed, 
        const StageConfig& config
    );
    // 固定タイムステップ更新
    GameplayTickEvents UpdateTick(float dt, const InputState& input);

    // ── getter ───────────────────────────
    const PlayerSystem& GetPlayerSystem() const noexcept{
        return player_system_;
    }
    std::uint32_t GetPlayerLives() const noexcept{
        return player_state_.remaining_lives;
    }
    const EnemySystem& GetEnemySystem() const noexcept{
        return enemy_system_;
    }
    const BossSystem& GetBossSystem() const noexcept{
        return boss_system_;
    }
    const BulletSystem& GetPlayerBullets() const noexcept{
        return player_bullets_;
    }
    const PlayerWeaponSystem& GetPlayerWeaponSystem() const noexcept{
        return player_weapon_system_;
    }
    const BulletSystem& GetEnemyBullets() const noexcept{
        return enemy_bullets_;
    }
    const CollisionSystem& GetCollisionSystem() const noexcept{
        return collision_system_;
    }
    const PlayerBombSystem& GetBombSystem() const noexcept{
        return bomb_system_;
    }
    std::uint64_t GetTickIndex() const noexcept{
        return tick_index_;
    }
    DeterministicRng::Seed GetRngSeed() const noexcept{
        return gameplay_rng_.GetSeed();
    }
    std::size_t GetSpawnerNextEventIndex() const noexcept{
        return enemy_spawner_.GetNextEventIndex();
    }
    const StagePhase& GetStagePhase() const noexcept{
        return stage_phase_;
    }
    [[nodiscard]]
    bool IsGameOver() const noexcept{
        return player_state_.remaining_lives == 0;
    }
    std::uint64_t GetRngDrawCount() const noexcept{
        return gameplay_rng_.GetDrawCount();    // Replayのデバッグ用
    }
    // StageConfigの参照用
    [[nodiscard]]
    std::uint64_t GetStageClearDurationTicks() const noexcept {
        return stage_clear_duration_ticks_;
    }
};

}   // namespace zimovka

#endif  // ZIMOVKA_ENGINE_UPDATE_UPDATEPIPELINE_HPP_
