#include <gtest/gtest.h>

#include <cstdint>

#include "zimovka/core/DeterministicRng.hpp"
#include "zimovka/engine/update/UpdatePipeline.hpp"
#include "zimovka/input/Action.hpp"
#include "zimovka/input/InputState.hpp"
#include "zimovka/stages/StageConfig.hpp"
#include "TestStage1Data.hpp"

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
 * @brief 被弾確定(bomb.hit_applied == true)になるまで UpdateTick を繰り返す
 *
 * HitStage 設定では初回 hit_applied は約 tick_index=123 (default timeout=300 で十分)
 * 追加被弾は無敵時間(180tick)後の次弾到達まで約270tick 周期
 *
 * @param pipeline 対象パイプライン
 * @param timeout_ticks タイムアウト(超過時は ADD_FAILURE + 空 events を返す)
 * @return 被弾確定した tick の GameplayTickEvents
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
    ADD_FAILURE() << "No player hit applied within " << timeout_ticks << " ticks";
    return {};
}

// ─────────────────────────────────────────────────────────────────────────────
// UpdatePipelinePlayerTest
// ─────────────────────────────────────────────────────────────────────────────

/**
 * @brief リスポーン演出中は Shoot 入力があっても自機弾を発射しない
 *
 * UpdatePipeline は UpdateTick 冒頭で IsSpawning() を確認し, スポーン中は
 * UpdateWeapons() を呼ばないことで発射を抑制する.
 */
TEST(UpdatePipelinePlayerTest, Respawn_DisablesWeaponFire){
    UpdatePipeline pipeline;
    pipeline.StartRun(W, H, SEED, HitStage::MakeConfig());

    // 1回被弾して自機のリスポーン演出中の状態にする
    AdvanceToHitApplied(pipeline);
    ASSERT_TRUE(pipeline.GetPlayerSystem().IsSpawning())
        << "Player should be spawning after first hit";

    // リスポーン中に Shoot 入力
    InputState shoot_input{};
    shoot_input.SetHeld(Action::Shoot, true);
    pipeline.UpdateTick(DT, shoot_input);

    // リスポーン演出中は発射禁止 → 自機弾数は 0 のまま
    EXPECT_EQ(pipeline.GetPlayerBullets().CountActive(), 0u);
}

/**
 * @brief 被弾確定(hit_applied)で残機が1減少する
 */
TEST(UpdatePipelinePlayerTest, Lives_DecrementOnConfirmedHit){
    UpdatePipeline pipeline;
    pipeline.StartRun(W, H, SEED, HitStage::MakeConfig());
    ASSERT_EQ(pipeline.GetPlayerLives(), 3u);

    AdvanceToHitApplied(pipeline);

    EXPECT_EQ(pipeline.GetPlayerLives(), 2u);
}

/**
 * @brief 食らいボムで被弾をキャンセルすると残機が減少しない
 *
 * 被弾検出tick (raw_player_hit=true) の後 grace 期間(GRACE_TICKS=8) 中に
 * Bomb 入力があれば has_pending_hit がキャンセルされ残機は維持される.
 */
TEST(UpdatePipelinePlayerTest, Lives_BombCancelPreservesLife){
    UpdatePipeline pipeline;
    pipeline.StartRun(W, H, SEED, HitStage::MakeConfig());
    ASSERT_EQ(pipeline.GetPlayerLives(), 3u);

    // has_pending_hit が立つまで前進 (被弾検出 tick の直後)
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

    // grace 期間内に Bomb 入力 → 被弾キャンセル
    InputState bomb_input{};
    bomb_input.SetPressed(Action::Bomb);
    bomb_input.SetHeld(Action::Bomb, true);
    const auto ev = pipeline.UpdateTick(DT, bomb_input);

    EXPECT_TRUE(ev.bomb.hit_cancelled);
    EXPECT_FALSE(ev.bomb.hit_applied);
    EXPECT_EQ(pipeline.GetPlayerLives(), 3u);
}

/**
 * @brief 最終機で被弾確定したとき player_hit と game_over_started の両方が立つ
 *
 * UpdatePipeline は hit_applied 時に残機0になると game_over_started = true を
 * 発行し, 以降の UpdateTick を無効化する.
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

    EXPECT_EQ(pipeline.GetPlayerLives(), 0u);
    EXPECT_TRUE(ev.player_hit);
    EXPECT_TRUE(ev.game_over_started);
}

/**
 * @brief ゲームオーバー後は UpdateTick がシミュレーションを更新しない
 *
 * IsGameOver() == true のとき UpdateTick は tick_index_ を進めずに
 * 空の GameplayTickEvents を返す早期リターンを行う.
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

    // ゲームオーバー後に Shoot 入力を含む UpdateTick
    InputState shoot_input{};
    shoot_input.SetHeld(Action::Shoot, true);
    const auto ev = pipeline.UpdateTick(DT, shoot_input);

    // tick_index は進まない
    EXPECT_EQ(pipeline.GetTickIndex(), tick_before);
    // イベントは発行されない
    EXPECT_FALSE(ev.player_hit);
    EXPECT_FALSE(ev.game_over_started);
    // 弾は発射されない
    EXPECT_EQ(pipeline.GetPlayerBullets().CountActive(), 0u);
}

/**
 * @brief StartRun は残機・リスポーン状態を初期値にリセットする
 *
 * 被弾後のリスポーン中に StartRun を呼ぶと残機=3, 非スポーン状態に戻る.
 */
TEST(UpdatePipelinePlayerTest, StartRun_ResetsPlayerLivesAndRespawn){
    UpdatePipeline pipeline;
    pipeline.StartRun(W, H, SEED, HitStage::MakeConfig());

    // 1 回被弾してリスポーン中の「汚れた」状態にする
    AdvanceToHitApplied(pipeline);
    ASSERT_EQ(pipeline.GetPlayerLives(), 2u);
    ASSERT_TRUE(pipeline.GetPlayerSystem().IsSpawning());

    // StartRun で全状態をリセット
    pipeline.StartRun(W, H, SEED, HitStage::MakeConfig());

    EXPECT_EQ(pipeline.GetPlayerLives(), 3u);
    EXPECT_FALSE(pipeline.IsGameOver());
    EXPECT_FALSE(pipeline.GetPlayerSystem().IsSpawning());
}

/**
 * @brief ボス撃破と最後の被弾が同一 Tick に発生した場合はボス撃破が優先される
 *
 * このシナリオはボスへの自機弾注入と自機への敵弾注入を同一 Tick に行う必要があり,
 * BulletSystem への直接注入なしにプロダクションコードのみで再現することが困難.
 * BossSystem::Update および CollisionSystem の単体テストで同等のケースを検証済み.
 */
TEST(UpdatePipelinePlayerTest, BossDefeat_PreservesLastLifeOnSameTick){
    GTEST_SKIP()
        << "ボス撃破と同Tickの被弾の同時処理はBulletSystemへの直接注入が必要であり, "
           "プロダクションコードを変更しないテスト実装が困難なためスキップ. "
           "BossSystemおよびCollisionSystemの単体テストで同等の検証を実施済み.";
}
