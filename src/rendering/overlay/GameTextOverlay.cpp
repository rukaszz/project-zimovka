#include "zimovka/rendering/overlay/GameTextOverlay.hpp"

#include <stdexcept>

#include "zimovka/config/ScreenLayout.hpp"
#include "zimovka/rendering/Color.hpp"
#include "zimovka/rendering/texture/TextTexture.hpp"

namespace zimovka{
/**
 * @brief Destroy the Game Text Overlay:: Game Text Overlay object
 * 
 * フォントはこのクラスで所有するので開放する
 */
GameTextOverlay::~GameTextOverlay(){
    Reset();
}

/**
 * @brief リセット関数
 * 
 * GameTextOverlayが生きている際に再読み込み等を実装する際にメンバを初期化する
 */
void GameTextOverlay::Reset() noexcept{
    // TextTextureメンバ変数をリセット※Rendererが生存していないといけない
    stage_clear_text_.Reset();
    warning_text_.Reset();
    press_start_text_.Reset();
    press_end_text_.Reset();
    result_title_text_.Reset();
    instruction_text_.Reset();
    game_over_text_.Reset();

    // SDL関係のリソース解放
    if(font_){
        TTF_CloseFont(font_);
        font_ = nullptr;
    }
    if(renderer_){
        renderer_ = nullptr;
    }
}

/**
 * @brief フォント読み込みなどの初期化
 * 
 * @param renderer  : ポインタで参照し所有しない
 * @param font_path : フォントのパス
 * @param font_size : フォントサイズ
 */
void GameTextOverlay::Load(
    SDL_Renderer* renderer,
    const std::string& font_path,
    int font_size
)
{
    // 引数チェック
    if(!renderer){
        throw std::invalid_argument(
            "GameTextOverlay requires a valid SDL_Renderer. "
        );
    }
    if(font_size <= 0){
        throw std::invalid_argument(
            "GameTextOverlay requires no less than 1. "
        );
    }

    // フォントの入れ替えを考慮してfont_を設定
    // フォント読み込み
    TTF_Font* new_font = TTF_OpenFont(font_path.c_str(), font_size);
    if(!new_font){
        throw std::runtime_error(
            std::string("TTF_OpenFont failed: ") + TTF_GetError()
        );
    }

    // 既存リソースを破棄して更新
    Reset();
    
    renderer_ = renderer;
    font_     = new_font;
}

/**
 * @brief 描画関数
 * 
 * この関数内で表示判定やTextTexture.Update()を行う
 */
bool GameTextOverlay::Render(const GameTextOverlayViewModel& model){
    // 表示対象がなければSDLリソースを使わずに正常return
    if(!model.show_warning 
    && !model.show_stage_clear 
    && !model.show_press_start
    && !model.show_result
    && !model.show_game_over
    )
    {
        return true;
    }
    if(!renderer_ || !font_){
        return false;
    }
    constexpr zimovka::Color WHITE{255, 255, 255, 255};

    if(model.show_press_start){
        if(!press_start_text_.Update(renderer_, font_, "Press Z to Start", WHITE)){
            return false;
        }
        // 画面全体に対して中央揃え(プレイフィールドではなくウィンドウ全体)
        const int x = static_cast<int>(
            (ScreenLayout::LOGICAL_WIDTH  - press_start_text_.Width())  / 2.0f
        );
        const int y = static_cast<int>(
            (ScreenLayout::LOGICAL_HEIGHT - press_start_text_.Height()) / 2.0f
        );
        return press_start_text_.Render(x, y);

    } else if(model.show_warning){
        // TextTexture::Update()の実施：テクスチャ生成などが失敗したらfalseを伝搬
        if(!warning_text_.Update(renderer_, font_, "WARNING", WHITE)){
            return false;
        }
        // 描画位置(中心)
        const int x = static_cast<int>(
            ScreenLayout::PLAYFIELD_X + (ScreenLayout::PLAYFIELD_WIDTH - warning_text_.Width()) / 2.0f
        );
        const int y = static_cast<int>(
            ScreenLayout::PLAYFIELD_Y + (ScreenLayout::PLAYFIELD_HEIGHT - warning_text_.Height()) / 2.0f
        );
        return warning_text_.Render(x, y);

    } else if(model.show_stage_clear){
        // TextTexture::Update()の実施：テクスチャ生成などが失敗したらfalseを伝搬
        if(!stage_clear_text_.Update(renderer_, font_, "STAGE CLEAR", WHITE)){
            return false;
        }
        // 描画位置(中心)
        const int x = static_cast<int>(
            ScreenLayout::PLAYFIELD_X + (ScreenLayout::PLAYFIELD_WIDTH - stage_clear_text_.Width()) / 2.0f
        );
        const int y = static_cast<int>(
            ScreenLayout::PLAYFIELD_Y + (ScreenLayout::PLAYFIELD_HEIGHT - stage_clear_text_.Height()) / 2.0f
        );
        return stage_clear_text_.Render(x, y);
    } else if(model.show_result){
        // text update
        if(!result_title_text_.Update(renderer_, font_, "Stage Clear!", WHITE)){
            return false;
        }
        if(!instruction_text_.Update(renderer_, font_, "Press Z to Retry", WHITE)){
            return false;
        }
        if(!press_end_text_.Update(renderer_, font_, "Press Esc to End", WHITE)){
            return false;
        }
        // result_title_text_: 画面上部
        const int result_x1 = static_cast<int>((ScreenLayout::LOGICAL_WIDTH  - result_title_text_.Width())  / 2.0f);
        const int result_y1 = static_cast<int>((ScreenLayout::LOGICAL_HEIGHT - result_title_text_.Height()) / 2.5f);
        if(!result_title_text_.Render(result_x1, result_y1)){
            return false;
        }
        // instruction_text_: 画面中央少し上
        const int result_x2 = static_cast<int>((ScreenLayout::LOGICAL_WIDTH  - instruction_text_.Width())  / 2.0f);
        const int result_y2 = static_cast<int>((ScreenLayout::LOGICAL_HEIGHT - instruction_text_.Height()) / 1.5f);
        if(!instruction_text_.Render(result_x2, result_y2)){
            return false;
        }
        // press_end_text: 画面全体に対して中央揃え(プレイフィールドではなくウィンドウ全体)
        const int result_x3 = static_cast<int>((ScreenLayout::LOGICAL_WIDTH  - press_end_text_.Width())  / 2.0f);
        const int result_y3 = static_cast<int>((ScreenLayout::LOGICAL_HEIGHT - press_end_text_.Height()) / 2.0f);
        if(!press_end_text_.Render(result_x3, result_y3)){
            return false;
        }
        return true;
    
    } else if(model.show_game_over){
        // text update
        if(!game_over_text_.Update(renderer_, font_, "Game Over!", WHITE)){
            return false;
        }
        if(!instruction_text_.Update(renderer_, font_, "Press Z to Retry", WHITE)){
            return false;
        }
        if(!press_end_text_.Update(renderer_, font_, "Press Esc to End", WHITE)){
            return false;
        }
        // result_title_text_: 画面上部
        const int gameover_x1 = static_cast<int>((ScreenLayout::LOGICAL_WIDTH  - game_over_text_.Width())  / 2.0f);
        const int gameover_y1 = static_cast<int>((ScreenLayout::LOGICAL_HEIGHT - game_over_text_.Height()) / 2.5f);
        if(!game_over_text_.Render(gameover_x1, gameover_y1)){
            return false;
        }
        // instruction_text_: 画面中央少し上
        const int gameover_x2 = static_cast<int>((ScreenLayout::LOGICAL_WIDTH  - instruction_text_.Width())  / 2.0f);
        const int gameover_y2 = static_cast<int>((ScreenLayout::LOGICAL_HEIGHT - instruction_text_.Height()) / 1.5f);
        if(!instruction_text_.Render(gameover_x2, gameover_y2)){
            return false;
        }
        // press_end_text: 画面全体に対して中央揃え(プレイフィールドではなくウィンドウ全体)
        const int gameover_x3 = static_cast<int>((ScreenLayout::LOGICAL_WIDTH  - press_end_text_.Width())  / 2.0f);
        const int gameover_y3 = static_cast<int>((ScreenLayout::LOGICAL_HEIGHT - press_end_text_.Height()) / 2.0f);
        if(!press_end_text_.Render(gameover_x3, gameover_y3)){
            return false;
        }
        return true;
    } else {
        return false;
    }
}
    
} // namespace zimovka
