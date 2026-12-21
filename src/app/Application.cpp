#include "zimovka/app/Application.hpp"

#include <algorithm>
#include <chrono>
#include <stdexcept>

#include <SDL2/SDL.h>
#include <SDL2/SDL_ttf.h>

#include "zimovka/config/SimulationConfig.hpp"
#include "zimovka/events/GameplayTickEvents.hpp"
#include "zimovka/input/Action.hpp"
#include "zimovka/platform/SdlContext.hpp"
#include "zimovka/platform/Window.hpp"
#include "zimovka/rendering/Renderer.hpp"
#include "zimovka/rendering/PrimitiveRenderer.hpp"
#include "zimovka/rendering/sprite/SpriteRenderer.hpp"
#include "zimovka/rendering/texture/TextureStore.hpp"
#include "zimovka/stages/Stage1Data.hpp"
#include "zimovka/stages/StagePhase.hpp"

#include "zimovka/debug/DebugOverlay.hpp"

namespace zimovka{
/**
 * @brief ゲーム実行関数
 * ループは固定デルタタイムで実現し，chronoを用いてナノ秒精度で回す
 *
 * @param argc
 * @param argv
 * @return int
 */
int Application::Run(int argc, char* argv[]){
    (void)argc;
    (void)argv;

    // ウィンドウ・レンダラー生成(SDL初期化はsdl_context_メンバで済み)
    Window window(
        "Zimovka", 
        ScreenLayout::LOGICAL_WIDTH, 
        ScreenLayout::LOGICAL_HEIGHT
    );
    Renderer renderer(window.Get());
    
    // 描画処理関係
    PrimitiveRenderer prim(renderer.Get());
    SpriteRenderer sprite_renderer(renderer.Get());
    TextureStore texture_store;
    texture_store.LoadAll(renderer.Get(), "./assets_stub/");

    // エンジン関係
    // 更新順序管理(サブシステムを所有する)
    UpdatePipeline update_pipeline;
    // 描画順序管理
    RenderPipeline render_pipeline;

    // デバッグ情報
    // フォントのパスはとりあえずシステムフォントを使う(※環境依存なので最終的には修正する)
    DebugOverlay debug_overlay(
        renderer.Get(),
        "/usr/share/fonts/truetype/liberation/LiberationMono-Regular.ttf",
        14
    );
    // 描画管理システム初期化
    render_pipeline.Initialize(
        renderer.Get(),
        "/usr/share/fonts/truetype/liberation/LiberationMono-Regular.ttf"
    );

    // デバッグ用にナノ秒をミリ秒へ変換するラムダ式to_msの定義
    auto to_ms = [](std::chrono::nanoseconds d) -> float {
        return static_cast<float>(d.count()) / 1'000'000.0f;
    };

    // 固定タイムステップ用クロック(steady_clockはis_steadyが保証される)
    using Clock = std::chrono::steady_clock;

    // float精度の1/60
    const float fixed_delta = SimulationConfig::FIXED_DELTA_SECONDS;
    // 精度を保証しつつナノ秒単位の1/60を取得
    const auto fixed_ns = SimulationConfig::FIXED_STEP;
    // 1/60 * 5を更新遅延時の最大更新数とする
    const auto max_acc = fixed_ns * MAX_UPDATE_PER_FRAME;

    // ループ処理開始前の時刻取得
    // 1フレーム前のフレーム開始時刻
    auto previous_frame_start  = Clock::now();
    // 1ループ中の更新を保証する累積値
    std::chrono::nanoseconds update_time_acc{0};

    // デバッグ文字列更新用カウンタ
    auto debug_refresh_acc = Clock::duration::zero();

    

    running_ = true;

    while(running_){
        // ────────────────────────────────
        // フレーム時間計測(前フレームのstart → 今フレームのstart)
        // ────────────────────────────────
        // 現フレーム開始時刻
        auto frame_start = Clock::now();
        // 前フレーム開始時刻との差
        auto frame_elapsed = frame_start - previous_frame_start;
        previous_frame_start = frame_start;

        // 厳格にフレーム経過時刻を取得
        const float raw_frame_ms = to_ms(
            std::chrono::duration_cast<std::chrono::nanoseconds>(
                frame_elapsed
            )
        );

        // ────────────────────────────────
        // 入力受付
        // ────────────────────────────────
        ProcessEvents();
        // 余計な入力が1tick分記録されないように終了判定をチェック
        if(!running_){
            break;
        }

        // ────────────────────────────────
        // 更新(固定タイムステップ)
        // ────────────────────────────────
        // update処理の開始時刻
        auto update_start = Clock::now();
        // update_startと前フレームとの差
        auto simulation_elapsed = 
            std::chrono::duration_cast<std::chrono::nanoseconds>(
                frame_elapsed
            );
        // 1/60 * 5以上の更新遅延が生じたらclamp
        if(simulation_elapsed > max_acc){
            simulation_elapsed = max_acc;
        }
        update_time_acc += simulation_elapsed;
        
        // 更新回数計測用変数
        std::size_t update_steps = 0;
        
        // 0.016s単位で更新
        while(update_time_acc >= fixed_ns){
            // 入力状態のスナップショットを取得して渡す
            const InputState tick_input = input_system_.ConsumeStateForTick();
            Update(fixed_delta, tick_input, update_pipeline);
            update_time_acc -= fixed_ns;
            ++update_steps;
        }
        // 更新処理後に時刻計測
        const float raw_update_ms = to_ms(Clock::now() - update_start);

        // ────────────────────────────────
        // ゲーム描画(デバッグOverlayは含めないことでrender_msへの影響を防ぐ)
        // ────────────────────────────────
        auto render_start = Clock::now();
        renderer.Clear();
        Render(renderer, sprite_renderer, prim, texture_store, update_pipeline, render_pipeline);
        const float raw_render_ms = to_ms(Clock::now() - render_start);

        // ────────────────────────────────
        // デバッグOverlay(0.25s毎にflush + 描画)
        // ────────────────────────────────
        debug_refresh_acc += frame_elapsed;
        if(debug_refresh_acc > DEBUG_REFRESH_INTERVAL){
            FlushDebugStats(update_pipeline);
            (void)debug_overlay.Update(debug_stats_);
            debug_refresh_acc -= DEBUG_REFRESH_INTERVAL;
        }
        debug_overlay.Render();
        // windowへ描画
        renderer.Present();

        // ────────────────────────────────
        // present後の実処理時間(CapFrameRate待機を除く)
        // ────────────────────────────────
        const float raw_processing_ms = to_ms(Clock::now() - frame_start);

        // ────────────────────────────────
        // 累積(毎フレーム) ─ update_steps統計も含めてAccumulateに委譲
        // ────────────────────────────────
        debug_acc_.Accumulate(raw_frame_ms, raw_update_ms, raw_render_ms, raw_processing_ms, update_steps);

        // fpsキャップ
        CapFrameRate(frame_start);
    }
    // 終了処理
    if(run_active_){
        FinishRun(RunOutcome::Aborted);
    }
    return 0;
}

/**
 * @brief イベント処理用関数
 *
 */
void Application::ProcessEvents(){
    // SDL_Event取得
    SDL_Event event;
    while(SDL_PollEvent(&event)){
        if(event.type == SDL_QUIT){
            running_ = false;
            continue;
        }
        // キー入力取得
        input_system_.HandleEvent(event);
    }
    // ESCキー入力で終了(イベント処理後に入力状態を確認し終了する)
    if(input_system_.IsPressed(zimovka::Action::Quit)){
        running_ = false;
    }
}

/**
 * @brief ゲームの開始処理をまとめた関数
 * 
 * @param update_pipeline 
 */
void Application::StartNewRun(UpdatePipeline& update_pipeline){
    constexpr auto seed = INITIAL_SEED;
    update_pipeline.StartRun(
        ScreenLayout::PLAYFIELD_WIDTH,
        ScreenLayout::PLAYFIELD_HEIGHT,
        seed,
        Stage1::MakeConfig()
    );
    run_active_ = true;
    run_recorder_.Start(seed);
    run_statistics_.MakeCsvPath();  // セッション最初のRunでのみパスを確定する
    run_statistics_.Reset();
    game_screen_ = GameScreen::Playing;
}

/**
 * @brief ゲーム終了処理
 * 
 * @param outcome 
 */
void Application::FinishRun(RunOutcome outcome){
    if(!run_active_){
        return;
    }
    run_recorder_.Stop();
    run_active_ = false;
    // 終了理由の反映とrun_index_の確定
    run_statistics_.Finish(outcome);
    // セッションCSVへ1行追記
    if(!run_statistics_.AppendRunToCsv()){
        SDL_Log("Failed to save run statistics.");
    }
}

/**
 * @brief ゲーム更新処理
 *
 * @param dt 固定タイムステップ(秒)
 */
void Application::Update(
    float dt, 
    const InputState& input,
    UpdatePipeline& update_pipeline 
)
{
    switch(game_screen_){
    case GameScreen::Title:
        UpdateTitle(input, update_pipeline);
        break;
    case GameScreen::Playing:
        UpdatePlaying(dt, input, update_pipeline);
        break;
    case GameScreen::Result:
        UpdateResult(input, update_pipeline);
        break;
    case GameScreen::GameOver:
        UpdateGameOver(input, update_pipeline);
        break;
    default:
        throw std::runtime_error(
            "Unexpected Game Statement. "
        );
    }
}

/**
 * @brief GameScreen::TitleのときのUpdate処理
 * 
 * @param input 
 * @param update_pipeline 
 */
void Application::UpdateTitle(const InputState& input, UpdatePipeline& update_pipeline){
    // ショットキーでゲームスタート
    if(input.IsPressed(Action::Shoot)){
        StartNewRun(update_pipeline);
    }
}

/**
 * @brief GameScreen::PlayingのときのUpdate処理
 * 
 * ゲームプレイの更新をする主要な処理でここでのみdtを用い，リプレイを記録する
 * 
 * @param dt 
 * @param input 
 * @param update_pipeline 
 */
void Application::UpdatePlaying(
    float dt, 
    const InputState& input, 
    UpdatePipeline& update_pipeline
)
{
    // ゲーム部分(simulation)へ渡す入力だけ記録する
    (void)run_recorder_.Record(input);  // Update前に記録
    // 統計情報記録
    const auto tick_before = update_pipeline.GetTickIndex();
    const GameplayTickEvents events = update_pipeline.UpdateTick(dt, input);
    // Tick単位で記録
    if(update_pipeline.GetTickIndex() != tick_before){
        run_statistics_.ObserveTick(input, events, update_pipeline);
    }
    if(events.game_over_started){
        run_recorder_.Stop();
        game_screen_ = GameScreen::GameOver;
    } else if(events.stage_clear_finished){
        FinishRun(RunOutcome::Cleared);
        game_screen_ = GameScreen::Result;
    }
    // 最終的な記録状態を反映する
    debug_stats_.recording = run_recorder_.IsRecording();
    debug_stats_.recorded_frames = run_recorder_.GetRecord().frames.size();
}

/**
 * @brief GameScreen::ResultのときのUpdate処理
 * 
 * @param input 
 * @param update_pipeline 
 */
void Application::UpdateResult(const InputState& input, UpdatePipeline& update_pipeline){
    // ショットキーでリスタート
    if(input.IsPressed(Action::Shoot)){
        StartNewRun(update_pipeline);
    }
}

/**
 * @brief GameScreen::GameOverのときのUpdate処理
 * 
 * @param input 
 * @param update_pipeline 
 */
void Application::UpdateGameOver(const InputState& input, UpdatePipeline& update_pipeline){
    // ショットキーでゲームスタート
    if(input.IsPressed(Action::Shoot)){
        StartNewRun(update_pipeline);
    }
}

/**
 * @brief 描画処理
 * RenderPipelineへ渡す
 * 
 * @param renderer 
 * @param sprites 
 * @param primitives 
 * @param textures 
 * @param update_pipeline 
 * @param render_pipeline 
 * @return * void 
 */
void Application::Render(
    Renderer&           renderer,
    SpriteRenderer&     sprites,
    PrimitiveRenderer&  primitives,
    const TextureStore& textures, 
    UpdatePipeline&     update_pipeline, 
    RenderPipeline&     render_pipeline
)
{
    switch(game_screen_){
    case GameScreen::Title:
        RenderTitle(render_pipeline);
        break;
    case GameScreen::Playing:
        RenderPlaying(renderer, sprites, primitives, textures, update_pipeline, render_pipeline);
        break;
    case GameScreen::Result:
        RenderResult(render_pipeline);
        break;
    case GameScreen::GameOver:
        RenderGameOver(render_pipeline);
        break;
    default:
        throw std::runtime_error(
            "Unexpected Game Statement. "
        );
    }
}

/**
 * @brief GameScreen::Titleのときの描画処理
 * 
 * @param render_pipeline 
 */
void Application::RenderTitle(RenderPipeline& render_pipeline){
    (void)render_pipeline.RenderTitle();
}

/**
 * @brief GameScreen::Playingのときの描画処理
 * 
 * @param renderer 
 * @param sprites 
 * @param primitives 
 * @param textures 
 * @param update_pipeline 
 * @param render_pipeline 
 */
void Application::RenderPlaying(
    Renderer&           renderer,
    SpriteRenderer&     sprites,
    PrimitiveRenderer&  primitives,
    const TextureStore& textures, 
    UpdatePipeline&     update_pipeline, 
    RenderPipeline&     render_pipeline
)
{
    render_pipeline.RenderFrame(
        update_pipeline,
        renderer,
        sprites,
        primitives,
        textures,
        true
    );
}

/**
 * @brief GameScreen::Resultのときの描画処理
 * 
 * @param render_pipeline 
 */
void Application::RenderResult(RenderPipeline& render_pipeline){
    (void)render_pipeline.RenderResult();
}

/**
 * @brief GameScreen::GameOverのときの描画処理
 * 
 * @param renderer 
 * @param primitives 
 */
void Application::RenderGameOver(RenderPipeline& render_pipeline){
    (void)render_pipeline.RenderGameOver();
}

/**
 * @brief fpsキャップ
 *
 * SDL_Delayで粗く待機した後，busy waitで残りを精密に合わせる
 * → SDL_Delay単体より精度が高く，busy wait単体よりCPU負荷が低い
 *
 * @param frame_start フレーム開始時刻(steady_clock::time_point)
 */
void Application::CapFrameRate(std::chrono::steady_clock::time_point frame_start){
    // chrono 系の変数準備
    using Clock = std::chrono::steady_clock;
    using ns    = std::chrono::nanoseconds;
    using ms    = std::chrono::milliseconds;

    // 1フレームの目標時間をナノ秒で表現(整数演算なので精度劣化がない)
    constexpr ns TARGET_NS{1'000'000'000LL / TARGET_RENDER_FPS};   // 16,666,666 ns

    // ナノ秒単位の経過時間(現在時刻 - ループ開始時刻)
    const ns elapsed = Clock::now() - frame_start;
    
    // ループが0.016sより早く終了することを防止するので，経過時間 < 0.016sの条件である
    if(elapsed < TARGET_NS){
        // 待機時間 = 0.016s - 経過時間
        const ns sleep_ns = TARGET_NS - elapsed;
        // SDL_Delayはミリ秒単位 → 1ms手前で止めてbusy waitへ移行
        const auto sleep_ms = std::chrono::duration_cast<ms>(sleep_ns).count();
        if(sleep_ms > 1){
            SDL_Delay(static_cast<Uint32>(sleep_ms - 1));
        }
        // 残り<1msをbusy waitで精密調整(高負荷なので1ms未満の調整のみで使う)
        while(Clock::now() - frame_start < TARGET_NS){ /* spin */ }
    }
}

/**
 * @brief デバッグ情報をdebug_acc_からdebug_stats_へ書き出す
 *
 * タイミング情報(avg/max)はDebugAccumulator::FlushTo()に委譲する
 * ゲーム固有の値(bullets, collision)はApplicationが設定する
 * 
 * @param update_pipeline 
 */
void Application::FlushDebugStats(const UpdatePipeline& update_pipeline){
    // タイミング情報のavg/max計算 + debug_acc_のリセットをFlushToに委譲
    debug_acc_.FlushTo(debug_stats_);
    // 参照するシステムの取得
    const auto& enemy_bullet = update_pipeline.GetEnemyBullets();
    const auto& player_bullet = update_pipeline.GetPlayerBullets();
    const auto& player_weapon_state = update_pipeline.GetPlayerWeaponSystem().GetState();
    const auto& player_weapon_config = update_pipeline.GetPlayerWeaponSystem().GetConfig();
    const auto& boss = update_pipeline.GetBossSystem().GetBoss();
    // ゲーム固有の値はpipelineから取得して設定する
    debug_stats_.active_enemy_bullets = enemy_bullet.CountActive();
    debug_stats_.enemy_bullet_capacity = enemy_bullet.GetCapacity();
    {
        const auto& cs = update_pipeline.GetCollisionSystem().GetStats();
        debug_stats_.player_vs_enemy_bullet_checks = cs.player_vs_enemy_bullet_checks;
        debug_stats_.player_bullet_vs_enemy_checks = cs.player_bullet_vs_enemy_checks;
    }
    // PlayerWeapon関係
    debug_stats_.active_player_bullets    = player_bullet.CountActive();
    debug_stats_.player_bullet_capacity   = player_bullet.GetCapacity();
    debug_stats_.ammo                     = player_weapon_state.ammo;
    debug_stats_.max_ammo                 = player_weapon_config.max_ammo;
    debug_stats_.reserve_ammo             = player_weapon_state.reserve_ammo;
    debug_stats_.max_reserve_ammo         = player_weapon_config.max_reserve_ammo;
    debug_stats_.cooldown_ticks_remaining = player_weapon_state.cooldown_ticks_remaining;
    debug_stats_.reload_ticks_remaining   = player_weapon_state.reload_ticks_remaining;
    // player
    debug_stats_.player_lives            = update_pipeline.GetPlayerLives();
    debug_stats_.player_invincible_ticks = update_pipeline.GetPlayerSystem().GetPlayer().invincibility_tick_remaining;
    // boss関係
    debug_stats_.boss_status      = boss.status;
    debug_stats_.boss_hp          = boss.hp;
    debug_stats_.boss_index       = boss.phase_index;
    debug_stats_.boss_attack_step = update_pipeline.GetBossSystem().GetAttackStep();
    // stage
    debug_stats_.stage_state               = update_pipeline.GetStagePhase().stage_state;
    debug_stats_.tick_index                = update_pipeline.GetTickIndex();
    debug_stats_.stage_clear_ticks_elapsed = update_pipeline.GetStagePhase().stage_clear_ticks_elapsed;
}

}   // namespace zimovka
