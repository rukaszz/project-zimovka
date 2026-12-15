#include <gtest/gtest.h>

#include <cstdint>

#include "zimovka/core/DeterministicRng.hpp"
#include "zimovka/engine/update/UpdatePipeline.hpp"
#include "zimovka/input/Action.hpp"
#include "zimovka/input/InputState.hpp"
#include "zimovka/stages/StageConfig.hpp"
#include "stage/HitStageData.hpp"

using zimovka::Action;
using zimovka::DeterministicRng;
using zimovka::GameplayTickEvents;
using zimovka::InputState;
using zimovka::UpdatePipeline;

static constexpr float W    = 640.0f;
static constexpr float H    = 720.0f;
static constexpr float DT   = 1.0f / 60.0f;
static constexpr DeterministicRng::Seed SEED = 123u;

/**
 * @brief 被弾確定(bomb.hit_applied == true)になるまでUpdateTickを繰り返す
 *
 * HitStageの設定では初回hit_appliedは約tick_index=123
 * 追加被弾は無敵時間(180tick)後の次弾到達まで約270tick 周期
 *
 * @param pipeline 対象パイプライン
 * @param timeout_ticks タイムアウト(超過時は ADD_FAILURE + 空 events を返す)
 * @return 被弾確定したtickのGameplayTickEvents
 */
static GameplayTickEvents AdvanceToHitApplied(
    UpdatePipeline& pipeline,
    std::uint32_t   timeout_ticks = 300
)
{
    const InputState no_input{};
    for(std::uint32_t i = 0; i < timeout_ticks; ++i){
        auto ev = pipeline.UpdateTick(DT, no_input);
        if(ev.bomb.hit_applied){
            return ev;
        }
    }
    // ここに到達したらヒットしていない
    ADD_FAILURE() << "No player hit applied within " << timeout_ticks << " ticks";
    return {};
}

// ─────────────────────────────────────────────────────────────────────────────
// UpdatePipelinePlayerTest
// ─────────────────────────────────────────────────────────────────────────────
/**
 * @brief リスポーン演出中はShoot入力があっても自機弾を発射しない
 *
 * UpdatePipelineはUpdateTick冒頭でIsSpawning()を確認する
 * スポーン中はUpdateWeapons() を呼ばないので射撃できない
 */
TEST(UpdatePipelinePlayerTest, Respawn_DisablesWeaponFire){
    UpdatePipeline pipeline;
    pipeline.StartRun(W, H, SEED, HitStage::MakeConfig());

    // 1回被弾して自機のリスポーン演出中の状態にする
    const auto hit_events = AdvanceToHitApplied(pipeline);
    ASSERT_TRUE(hit_events.bomb.hit_applied);
    ASSERT_TRUE(pipeline.GetPlayerSystem().IsSpawning())
        << "Player should be spawning after first hit";

    // PlayerWeaponの弾数を保存
    const auto ammo_before = pipeline.GetPlayerWeaponSystem().GetState().ammo;
    ASSERT_GT(ammo_before, 0u);

    // リスポーン中にShoot入力
    InputState shoot_input{};
    shoot_input.SetPressed(Action::Shoot);
    shoot_input.SetHeld(Action::Shoot, true);

    // リスポーンの演出時間を取得
    const auto spawn_duration = pipeline.GetPlayerSystem()
                                        .GetPlayer()
                                        .entering_state
                                        .enter_duration_ticks;
    ASSERT_GT(spawn_duration, 0u);
    
    // リスポーン演出中のTickを全て確認していく
    for(std::uint32_t i = 0;i < spawn_duration; ++i){
        SCOPED_TRACE(i + 1);
        // イベントと弾数をチェックして発射されていないか検知する
        const auto ev = pipeline.UpdateTick(DT, shoot_input);
        // 発射されない
        EXPECT_FALSE(ev.weapon.shot_fired);
        EXPECT_EQ(pipeline.GetPlayerWeaponSystem().GetState().ammo, ammo_before);
    }
    // 演出完了→発射可能
    ASSERT_FALSE(pipeline.GetPlayerSystem().IsSpawning());
    const auto ev = pipeline.UpdateTick(DT, shoot_input);
    EXPECT_TRUE(ev.weapon.shot_fired);
    // 発射したので過去の状態ammo_before-1にしている
    EXPECT_EQ(pipeline.GetPlayerWeaponSystem().GetState().ammo, ammo_before - 1);
}

/**
 * @brief 被弾確定(hit_applied)で残機が1減少する
 */
TEST(UpdatePipelinePlayerTest, Lives_DecrementOnConfirmedHit){
    UpdatePipeline pipeline;
    pipeline.StartRun(W, H, SEED, HitStage::MakeConfig());
    ASSERT_EQ(pipeline.GetPlayerLives(), 3u);
    // Player被弾
    AdvanceToHitApplied(pipeline);

    EXPECT_EQ(pipeline.GetPlayerLives(), 2u);
}

/**
 * @brief 食らいボムで被弾をキャンセルすると残機が減少しない
 *
 * 被弾検出tick(raw_player_hit=true)の後grace期間(GRACE_TICKS=8)中に
 * Bomb入力があればhas_pending_hitがキャンセルされ残機は減らない
 */
TEST(UpdatePipelinePlayerTest, Lives_BombCancelPreservesLife){
    UpdatePipeline pipeline;
    pipeline.StartRun(W, H, SEED, HitStage::MakeConfig());
    ASSERT_EQ(pipeline.GetPlayerLives(), 3u);

    // has_pending_hitが立つまで前進(HitStageは真上にEnemyが湧く)
    const InputState no_input{};
    bool pending_found = false;
    for(std::uint32_t i = 0; i < 300; ++i){
        pipeline.UpdateTick(DT, no_input);
        if(pipeline.GetBombSystem().GetState().HasPendingHit()){
            pending_found = true;
            break;
        }
    }
    ASSERT_TRUE(pending_found) << "has_pending_hit not detected within 300 ticks";

    // grace期間内にBomb入力 → 被弾キャンセル
    InputState bomb_input{};
    bomb_input.SetPressed(Action::Bomb);
    bomb_input.SetHeld(Action::Bomb, true);
    const auto ev = pipeline.UpdateTick(DT, bomb_input);

    EXPECT_TRUE(ev.bomb.hit_cancelled);
    EXPECT_FALSE(ev.bomb.hit_applied);
    EXPECT_EQ(pipeline.GetPlayerLives(), 3u);
}

/**
 * @brief 最終機で被弾確定したときplayer_hitとgame_over_startedの両方が立つ
 *
 * UpdatePipelineはhit_applied時に残機0になるとgame_over_started = true
 * game_over_started = true以降のUpdateTickは無効になる
 */
TEST(UpdatePipelinePlayerTest, LastHit_EmitsHitAndGameOverEvents){
    UpdatePipeline pipeline;
    pipeline.StartRun(W, H, SEED, HitStage::MakeConfig());

    // 1 回目: 残機 3 → 2
    AdvanceToHitApplied(pipeline);
    ASSERT_EQ(pipeline.GetPlayerLives(), 2u);
    // 2 回目: 残機 2 → 1
    AdvanceToHitApplied(pipeline);
    ASSERT_EQ(pipeline.GetPlayerLives(), 1u);
    // 3 回目 (最終機): 残機 1 → 0, GameOver
    const auto ev = AdvanceToHitApplied(pipeline);

    // ゲームオーバー
    EXPECT_EQ(pipeline.GetPlayerLives(), 0u);
    EXPECT_TRUE(pipeline.IsGameOver());
    EXPECT_TRUE(ev.player_hit);
    EXPECT_TRUE(ev.game_over_started);
}

/**
 * @brief ゲームオーバー後はUpdateTickがシミュレーションを更新しない
 *
 * IsGameOver() == trueのときUpdateTickはtick_index_を進めず
 * 空のGameplayTickEventsを返す早期リターンとなる
 */
TEST(UpdatePipelinePlayerTest, GameOver_StopsSimulation){
    UpdatePipeline pipeline;
    pipeline.StartRun(W, H, SEED, HitStage::MakeConfig());

    // 3 回被弾させてゲームオーバーにする
    AdvanceToHitApplied(pipeline);
    AdvanceToHitApplied(pipeline);
    AdvanceToHitApplied(pipeline);
    ASSERT_TRUE(pipeline.IsGameOver());
    ASSERT_EQ(pipeline.GetPlayerLives(), 0u);

    const std::uint64_t tick_before = pipeline.GetTickIndex();
    const auto position_before = pipeline.GetPlayerSystem().GetPlayerPosition();
    const auto ammo_before = pipeline.GetPlayerWeaponSystem().GetState().ammo;

    // ゲームオーバー後にShoot・移動入力を含むUpdateTickを実行
    InputState input{};
    input.SetPressed(Action::Shoot);
    input.SetHeld(Action::Shoot, true);
    input.SetHeld(Action::MoveRight, true);

    const auto ev = pipeline.UpdateTick(DT, input);

    // GameOver(残機zero)：tick_indexは進まない
    EXPECT_EQ(pipeline.GetTickIndex(), tick_before);
    EXPECT_EQ(pipeline.GetPlayerLives(), 0u);
    // 座標をチェック
    EXPECT_FLOAT_EQ(
        pipeline.GetPlayerSystem().GetPlayerPosition().x,
        position_before.x
    );
    EXPECT_FLOAT_EQ(
        pipeline.GetPlayerSystem().GetPlayerPosition().y,
        position_before.y
    );
    // 残弾をチェック
    EXPECT_EQ(
        pipeline.GetPlayerWeaponSystem().GetState().ammo,
        ammo_before
    );
    // イベントを確認
    EXPECT_FALSE(ev.weapon.shot_fired);
    EXPECT_FALSE(ev.player_hit);
    EXPECT_FALSE(ev.game_over_started);
}

/**
 * @brief StartRunは残機・リスポーン状態を初期値にリセットする
 *
 * 被弾後のリスポーン中にStartRunを呼ぶと残機=3, 非スポーン状態に戻る
 */
TEST(UpdatePipelinePlayerTest, StartRun_ResetsPlayerLivesAndRespawn){
    UpdatePipeline pipeline;
    pipeline.StartRun(W, H, SEED, HitStage::MakeConfig());

    // 1回被弾してPlayerの状態を変化させる
    AdvanceToHitApplied(pipeline);
    EXPECT_TRUE(pipeline.GetPlayerSystem().IsInvincible());
    ASSERT_EQ(pipeline.GetPlayerLives(), 2u);
    ASSERT_TRUE(pipeline.GetPlayerSystem().IsSpawning());

    // StartRunで全状態をリセット
    pipeline.StartRun(W, H, SEED, HitStage::MakeConfig());

    EXPECT_EQ(pipeline.GetPlayerLives(), 3u);
    EXPECT_FALSE(pipeline.GetPlayerSystem().IsInvincible());
    EXPECT_FALSE(pipeline.IsGameOver());
    EXPECT_FALSE(pipeline.GetPlayerSystem().IsSpawning());
}
