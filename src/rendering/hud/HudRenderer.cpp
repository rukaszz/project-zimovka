#include "zimovka/rendering/hud/HudRenderer.hpp"

#include <stdexcept>
#include <string>

#include "zimovka/config/ScreenLayout.hpp"
#include "zimovka/rendering/hud/HudConfig.hpp"

namespace zimovka{
/**
 * @brief Destroy the Hud Renderer:: Hud Renderer object
 * 所有しているTTF_Fontを解放する
 */
HudRenderer::~HudRenderer(){
    if(font_ != nullptr){
        TTF_CloseFont(font_);
        font_ = nullptr;
    }
}

/**
 * @brief フォントやレンダラなどのリソース解放
 * 
 */
void HudRenderer::Reset() noexcept{
    // テクスチャを先に解放
    reserve_ammo_text_.Reset();
    // フォントはリソースを解放
    if(font_ != nullptr){
        TTF_CloseFont(font_);
        font_ = nullptr;
    }
    // SDL_Rendrerは保有していないのでポインタ解放のみ
    renderer_ = nullptr;
}

/**
 * @brief フォントの読み込みと初期化
 *
 * RenderPipeline::Initialize()から呼ぶ
 * 再呼び出し時は既存フォントを解放してから再取得
 *
 * @param renderer  借用: SDL_Renderer(所有しない)
 * @param font_path TTFフォントファイルへのパス
 * @param font_size フォントサイズ(pt)
 */
void HudRenderer::Initialize(
    SDL_Renderer* renderer,
    const std::string& font_path,
    int font_size
)
{
    // 引数チェック
    if(!renderer){
        throw std::invalid_argument(
            "HudRenderer requires a valid SDL_Renderer. "
        );
    }
    if(font_size <= 0){
        throw std::invalid_argument(
            "HudRenderer font size requires no less than 1. "
        );
    }
    // フォント読み込み
    TTF_Font* new_font = TTF_OpenFont(font_path.c_str(), font_size);
    if(!new_font){
        throw std::runtime_error(
            std::string("TTF_OpenFont failed: ") + TTF_GetError()
        );
    }
    // 新しいフォントの取得成功後，既存リソースを初期化
    Reset();

    // リソースを受け取る
    renderer_ = renderer;
    font_     = new_font;
}

/**
 * @brief HUDの描画処理
 *
 * 描画順: 
 * 背景
 * 残弾アイコン
 * 予備弾薬テキスト
 * リロードバー(リロード中のみ)
 * 残機
 * ボムストック
 *
 * @param model      HUDに表示するデータのスナップショット
 * @param primitives 図形描画ラッパ
 */
void HudRenderer::Render(
    const HudViewModel& model,
    PrimitiveRenderer&  primitives
)
{
    // 定数群の呼び出し簡略化
    using namespace ScreenLayout;
    using namespace HudConfig;

    // HUD背景
    primitives.DrawFilledRect(HUD_X, HUD_Y, HUD_WIDTH, HUD_HEIGHT, HUD_BG_COLOR);

    // 描画起点(左上マージン適用済み)
    const float hx = HUD_X + HUD_MARGIN;
          float  y = HUD_Y + HUD_MARGIN;

    // 残弾アイコン
    // max_ammo個分の小矩形を横に並べ，ammo個分を明るい青で塗る
    for(std::uint32_t i = 0; i < model.max_ammo; ++i){
        // HUDの左端hxを起点として弾アイコンのx座標を設定
        const float x = hx + static_cast<float>(i) * (AMMO_ICON_W + AMMO_ICON_GAP);
        // 左少〜右多の並びで，残弾数に応じて色を分ける
        const Color c = (i < model.ammo) ? AMMO_FULL_COLOR : AMMO_EMPTY_COLOR;
        primitives.DrawFilledRect(x, y, AMMO_ICON_W, AMMO_ICON_H, c);
    }

    // HUDのアイコン描画領域のy座標をずらす
    y += AMMO_ICON_H + HUD_MARGIN;

    // 予備弾薬テキスト "RESERVE: 42/60"
    // フォントが初期化済みの場合のみ描画する
    if(IsFontLoaded()){
        // 文字列構成
        const std::string text =
            "RESERVE: "
            + std::to_string(model.reserve_ammo)
            + "/"
            + std::to_string(model.max_reserve_ammo);
        // TextTexture更新
        if(reserve_ammo_text_.Update(renderer_, font_, text, RESERVE_TEXT_COLOR)){
            reserve_ammo_text_.Render(static_cast<int>(hx), static_cast<int>(y));
        }
        y += static_cast<float>(reserve_ammo_text_.Height()) + HUD_MARGIN;
    }

    // リロードバー(リロード中のみ表示)
    // model.reload_progressはRenderPipeline側で[0.0, 1.0]にclampしている
    if(model.reloading){
        // HUD幅 - マージン2倍(左端もマージンを取っているので2倍して引かないと画面端にバーがついてしまう)
        const float bar_w = HUD_WIDTH - 2.0f * HUD_MARGIN;
        // 背景バー
        primitives.DrawFilledRect(hx, y, bar_w, RELOAD_BAR_H, RELOAD_BG_COLOR);
        // 進捗バー(1.0 = 装填完了，0.0 = 装填開始直後)
        primitives.DrawFilledRect(hx, y, bar_w * model.reload_progress, RELOAD_BAR_H, RELOAD_FILL_COLOR);
    }

    // 描画場所を下へ(リロードバー分を常に開けておく)
    y += RELOAD_BAR_H + HUD_MARGIN;

    // 残機
    // player_lives個のアイコンを横に並べる
    for(std::uint32_t i = 0; i < model.player_lives; ++i){
        // 残機は頻繁に増減しないので空であることを示すアイコンは描画しない
        const float x = hx + static_cast<float>(i) * (LIVES_ICON_W + LIVES_ICON_GAP);
        primitives.DrawFilledRect(x, y, LIVES_ICON_W, LIVES_ICON_H, LIVES_ICON_COLOR);
    }

    // 描画場所を下へ
    y += LIVES_ICON_H + HUD_MARGIN;

    // ボムストック
    // bomb_stock個のアイコンを横に並べる
    for(std::uint32_t i = 0; i < model.bomb_stock; ++i){
        // ボムは頻繁に増減しないので空であることを示すアイコンは描画しない
        const float x = hx + static_cast<float>(i) * (BOMB_ICON_W + BOMB_ICON_GAP);
        primitives.DrawFilledRect(x, y, BOMB_ICON_W, BOMB_ICON_H, BOMB_ICON_COLOR);
    }
}

}   // namespace zimovka
