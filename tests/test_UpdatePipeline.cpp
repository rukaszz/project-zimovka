#include <gtest/gtest.h>

#include <cstdint>

#include "zimovka/core/DeterministicRng.hpp"
#include "zimovka/engine/update/UpdatePipeline.hpp"
#include "zimovka/input/InputState.hpp"
#include "zimovka/stages/StageConfig.hpp"
#include "zimovka/stages/StagePhase.hpp"
#include "zimovka/stages/Stage1Data.hpp"
#include "TestStage1Data.hpp"

using zimovka::DeterministicRng;
using zimovka::InputState;
using zimovka::StageConfig;
using zimovka::StageStatement;
using zimovka::UpdatePipeline;

static constexpr float W = 640.0f;
static constexpr float H = 720.0f;
static constexpr float DT = 1.0f / 60.0f;
static constexpr DeterministicRng::Seed SEED = 123u;

/**
 * @brief 各システムのAPIの公開範囲で検証が限られることに留意する
 * 
 */

/**
 * @brief StageConfigのBoss出現タイミングの確認
 * 
 */
TEST(UpdatePipelineTest, BossStartsAtConfigredTick){
    const StageConfig config{
        .boss_spawn_tick = 2, 
        .stage_clear_duration_ticks = 10, 
        .spawn_events = {},
    };

    UpdatePipeline pipeline;
    // ステージ開始
    pipeline.StartRun(W, H, SEED, config);

    const InputState no_input{};
    // この時点では0Tick
    ASSERT_EQ(pipeline.GetTickIndex(), 0u);

    // 0Tick目の更新
    pipeline.UpdateTick(DT, no_input);
    EXPECT_EQ(
        pipeline.GetStagePhase().stage_state, 
        StageStatement::Normal
    );
    // 1Tick目の更新
    pipeline.UpdateTick(DT, no_input);
    EXPECT_EQ(
        pipeline.GetStagePhase().stage_state, 
        StageStatement::Normal
    );
    // UpdateTick終了時点でtick_index==2
    ASSERT_EQ(pipeline.GetTickIndex(), 2u);

    // 2Tick目の更新: ここでボス戦
    pipeline.UpdateTick(DT, no_input);
    EXPECT_EQ(
        pipeline.GetStagePhase().stage_state, 
        StageStatement::Boss
    );
    EXPECT_TRUE(
        pipeline.GetBossSystem().IsNotInactive()
    );
}
