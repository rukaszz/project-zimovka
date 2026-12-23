#include <gtest/gtest.h>

#include <stdexcept>

#include <SDL2/SDL.h>
#include <SDL2/SDL_ttf.h>

#include "zimovka/debug/DebugOverlay.hpp"
#include "zimovka/debug/DebugStats.hpp"
#include "zimovka/systems/boss/BossStatus.hpp"
#include "zimovka/stages/StagePhase.hpp"

using zimovka::DebugOverlay;
using zimovka::DebugStats;
using zimovka::BossStatus;
using zimovka::BossAttackStep;
using zimovka::StageStatement;


/**
 * @brief 各種のサブシステムで値が正しいかは検証するため，
 * このテストではDebugOverlayの挙動やほかシステムへの影響を見る
 * 
 */
// ──────────────────────────────────────────────────────
// SDLを用いないテスト
// ──────────────────────────────────────────────────────
/**
 * @brief renderer=nullptrでコンストラクタがstd::invalid_argumentをスローすること
 */
TEST(DebugOverlayBasicTest, NullRenderer_Throws){
    EXPECT_THROW(
        DebugOverlay(nullptr, "any_font.ttf"),
        std::invalid_argument
    );
}

// ──────────────────────────────────────────────────────
// SDL + SDL_ttfが必要なテスト
//
// SetUpTestSuiteでオフスクリーンでSDLを一度だけ初期化し，TearDownTestSuiteで破棄する
// フォントパスはCMakeのコンパイル定義ZIMOVKA_TEST_FONT_PATHで渡す
// ──────────────────────────────────────────────────────
namespace{
/**
 * @brief SDLを用いるテストの準備をまとめたテストフィクスチャ
 * 
 */
class DebugOverlayLoadTest : public ::testing::Test{
protected:
    static SDL_Window*   window_;
    static SDL_Renderer* renderer_;
    static bool          sdl_ready_;
    /**
     * @brief テスト時のwindow. renderer, TTFの初期化
     * 
     */
    static void SetUpTestSuite(){
        SDL_setenv("SDL_VIDEODRIVER", "offscreen", /*overwrite=*/1);
        if(SDL_Init(SDL_INIT_VIDEO) != 0){
            return;
        }
        if(TTF_Init() != 0){
            SDL_Quit();
            return;
        }
        window_ = SDL_CreateWindow("test", 0, 0, 1, 1, SDL_WINDOW_HIDDEN);
        if(!window_){
            TTF_Quit();
            SDL_Quit();
            return;
        }
        renderer_ = SDL_CreateRenderer(window_, -1, SDL_RENDERER_SOFTWARE);
        if(!renderer_){
            SDL_DestroyWindow(window_);
            window_ = nullptr;
            TTF_Quit();
            SDL_Quit();
            return;
        }
        sdl_ready_ = true;
    }
    /**
     * @brief テスト用の各種SDLの片付け
     * 
     */
    static void TearDownTestSuite(){
        if(renderer_){
            SDL_DestroyRenderer(renderer_);
            renderer_ = nullptr;
        }
        if(window_){
            SDL_DestroyWindow(window_);
            window_ = nullptr;
        }
        TTF_Quit();
        SDL_Quit();
        sdl_ready_ = false;
    }
    /**
     * @brief gtest固有のメソッドで，テスト前に自動で呼ばれる
     * SDLの初期化に失敗していたらテストをスキップする
     * 
     */
    void SetUp() override{
        if(!sdl_ready_){
            GTEST_SKIP() << "SDL+TTF renderer not available";
        }
    }
};

SDL_Window*   DebugOverlayLoadTest::window_    = nullptr;
SDL_Renderer* DebugOverlayLoadTest::renderer_  = nullptr;
bool          DebugOverlayLoadTest::sdl_ready_ = false;

} // anonymous namespace

/**
 * @brief 存在しないフォントパスで構築するとIsLoaded()がfalseになるか
 *
 * TTF_OpenFont失敗時はスローせずログを吐いて継続する
 */
TEST_F(DebugOverlayLoadTest, InvalidFont_IsNotLoaded){
    DebugOverlay overlay(renderer_, "/nonexistent/path/font.ttf");
    EXPECT_FALSE(overlay.IsLoaded());
}

/**
 * @brief フォントが未ロードのときUpdate()はfalseを返すか
 * 
 */
TEST_F(DebugOverlayLoadTest, Update_ReturnsFalse_WhenNotLoaded){
    DebugOverlay overlay(renderer_, "/nonexistent/path/font.ttf");
    EXPECT_FALSE(overlay.Update(DebugStats{}));
}

/**
 * @brief フォントが未ロードのときRender()には影響しない
 * 
 */
TEST_F(DebugOverlayLoadTest, Render_DoesNotCrash_WhenNotLoaded){
    DebugOverlay overlay(renderer_, "/nonexistent/path/font.ttf");
    EXPECT_NO_THROW(overlay.Render());
}

/**
 * @brief 有効なフォントで構築するとIsLoaded()がtrueになる
 * 
 */
TEST_F(DebugOverlayLoadTest, ValidFont_IsLoaded){
    DebugOverlay overlay(renderer_, ZIMOVKA_TEST_FONT_PATH);
    EXPECT_TRUE(overlay.IsLoaded());
}

/**
 * @brief ロード済みのときの初回Update()ではデフォルト値のDebugStatsでtrueを返す
 * 
 */
TEST_F(DebugOverlayLoadTest, Update_ReturnsTrue_WithDefaultStats){
    DebugOverlay overlay(renderer_, ZIMOVKA_TEST_FONT_PATH);
    ASSERT_TRUE(overlay.IsLoaded());
    EXPECT_TRUE(overlay.Update(DebugStats{}));
}

/**
 * @brief ロード済みのときRender()がクラッシュしないか
 * 
 */
TEST_F(DebugOverlayLoadTest, Render_DoesNotCrash_WhenLoaded){
    DebugOverlay overlay(renderer_, ZIMOVKA_TEST_FONT_PATH);
    ASSERT_TRUE(overlay.IsLoaded());

    // DebusStatusへ値をセット
    DebugStats stats{};
    stats.ammo = 3;
    stats.reserve_ammo = 42;
    ASSERT_TRUE(overlay.Update(stats));

    EXPECT_NO_THROW(overlay.Render());
}

/**
 * @brief boss_status=FightingのときUpdate()処理
 *
 * boss_line生成パス(Inactive以外)を通るリグレッションテスト
 */
TEST_F(DebugOverlayLoadTest, Update_BossFighting_DoesNotCrash){
    DebugOverlay overlay(renderer_, ZIMOVKA_TEST_FONT_PATH);
    ASSERT_TRUE(overlay.IsLoaded());
    // Inactiveではない状態に対して確認
    DebugStats stats;
    stats.boss_status      = BossStatus::Fighting;
    stats.boss_hp          = 300;
    stats.boss_index       = 1;
    stats.boss_attack_step = BossAttackStep::CircleBarrage;

    EXPECT_TRUE(overlay.Update(stats));
}

/**
 * @brief stage_state=ClearedのときUpdate()がクラッシュしない
 *
 * stage_line生成パス(Cleared分岐)を通るリグレッションテスト
 */
TEST_F(DebugOverlayLoadTest, Update_StageCleared_DoesNotCrash){
    DebugOverlay overlay(renderer_, ZIMOVKA_TEST_FONT_PATH);
    ASSERT_TRUE(overlay.IsLoaded());
    // Clearedにする
    DebugStats stats;
    stats.stage_state = StageStatement::Cleared;
    stats.stage_clear_ticks_elapsed = 42;

    EXPECT_TRUE(overlay.Update(stats));
}

/**
 * @brief 同じrendererでDebugOverlayを2回連続して生成・破棄して問題ないか確認
 *
 * TTF_Fontの2重解放やリソースのリークがないことを確認する
 */
TEST_F(DebugOverlayLoadTest, Reinitialize_DoesNotCrash){
    {
        DebugOverlay first(renderer_, ZIMOVKA_TEST_FONT_PATH);
        EXPECT_TRUE(first.IsLoaded());
    } // first が破棄される
    {
        DebugOverlay second(renderer_, ZIMOVKA_TEST_FONT_PATH);
        EXPECT_TRUE(second.IsLoaded());
        EXPECT_TRUE(second.Update(DebugStats{}));
    }
}
