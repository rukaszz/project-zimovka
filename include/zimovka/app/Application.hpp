#ifndef ZIMOVKA_APP_APPLICATION_HPP_
#define ZIMOVKA_APP_APPLICATION_HPP_

#include <chrono>
#include <cstddef>
#include <string>

#include "zimovka/app/GameScreen.hpp"
#include "zimovka/app/RunOutcome.hpp"
#include "zimovka/config/ScreenLayout.hpp"
#include "zimovka/engine/rendering/RenderPipeline.hpp"
#include "zimovka/platform/SdlContext.hpp"
#include "zimovka/engine/update/UpdatePipeline.hpp"
#include "zimovka/input/InputSystem.hpp"
#include "zimovka/replay/RunRecorder.hpp"
#include "zimovka/rendering/overlay/GameTextOverlay.hpp"
#include "zimovka/rendering/PrimitiveRenderer.hpp"
#include "zimovka/rendering/sprite/SpriteDrawParams.hpp"
#include "zimovka/rendering/sprite/SpriteRenderer.hpp"
#include "zimovka/rendering/texture/TextureStore.hpp"

#include "zimovka/statistics/RunStatisticsCollector.hpp"
#include "zimovka/debug/DebugStats.hpp"
#include "zimovka/debug/DebugAccumulator.hpp"

namespace zimovka{
/**
 * @brief ゲームのメインループを管理するクラス
 * 
 */
class Application{
public:
    // ターゲットFPSと1フレームの目標時間(ms)
    static constexpr int   TARGET_RENDER_FPS    = 60;
    static constexpr int   MAX_UPDATE_PER_FRAME = 5;
    // 画面サイズ
    static constexpr float WINDOW_WIDTH  = ScreenLayout::LOGICAL_WIDTH;
    static constexpr float WINDOW_HEIGHT = ScreenLayout::LOGICAL_HEIGHT;
    // 固定ランダムシード
    static constexpr std::uint32_t INITIAL_SEED = 0x12345678u;
    // デバッグ情報の更新間隔(0.25sで描画更新)
    static constexpr auto  DEBUG_REFRESH_INTERVAL = std::chrono::milliseconds{250};

    // main.cppで呼び出す
    int Run(int argc, char* argv[]);

private:
    // SDLサブシステム(最初に初期化・最後に破棄することで全SDLリソースより長生きする)
    SdlContext sdl_context_;
    // メインゲームループ制御
    bool running_ = true;
    // ゲームの実行状態の管理
    bool run_active_ = true;
    // ゲームの状態
    GameScreen game_screen_ = GameScreen::Title;
    // 入力
    InputSystem input_system_;
    // 入力記録
    RunRecorder run_recorder_;
    // ゲームプレイ統計情報
    RunStatisticsCollector run_statistics_;
    // デバッグ情報
    DebugStats debug_stats_;
    // デバッグ統計の累積(0.25s毎にflushして平均・最大値を計算)
    DebugAccumulator debug_acc_;

    // イベントの処理
    void ProcessEvents();
    // ゲームの開始処理
    void StartNewRun(UpdatePipeline& update_pipeline);
    void FinishRun(RunOutcome outcome);
    // ゲームの更新: GameScreenごとに分ける
    void Update(
        float dt, 
        const InputState& input, 
        UpdatePipeline& update_pipeline
    );
    void UpdateTitle(const InputState& input, UpdatePipeline& update_pipeline);
    void UpdatePlaying(float dt, const InputState& input, UpdatePipeline& update_pipeline);
    void UpdateResult(const InputState& input, UpdatePipeline& update_pipeline);
    void UpdateGameOver(const InputState& input, UpdatePipeline& update_pipeline);
    
    // 描画処理
    void Render(
        Renderer&           renderer,
        SpriteRenderer&     sprites,
        PrimitiveRenderer&  primitives,
        const TextureStore& textures, 
        UpdatePipeline&     update_pipeline, 
        RenderPipeline&     render_pipeline
    );
    void RenderTitle(RenderPipeline& render_pipeline);
    void RenderPlaying(
        Renderer&           renderer,
        SpriteRenderer&     sprites,
        PrimitiveRenderer&  primitives,
        const TextureStore& textures, 
        UpdatePipeline&     update_pipeline, 
        RenderPipeline&     render_pipeline
    );
    void RenderResult(RenderPipeline& render_pipeline);
    void RenderGameOver(RenderPipeline& render_pipeline);
    // fpsキャップ
    void CapFrameRate(std::chrono::steady_clock::time_point frame_start_ms);
    // デバッグ情報をdebug_acc_からdebug_stats_へ書き出す
    void FlushDebugStats(const UpdatePipeline& update_pipeline);

};

}   // namespace zimovka

#endif  // ZIMOVKA_APP_APPLICATION_HPP_
