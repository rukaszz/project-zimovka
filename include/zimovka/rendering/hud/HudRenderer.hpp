#ifndef ZIMOVKA_RENDERING_HUD_HUDRENDERER_HPP_
#define ZIMOVKA_RENDERING_HUD_HUDRENDERER_HPP_

#include <string>

#include <SDL2/SDL_ttf.h>

#include "zimovka/rendering/PrimitiveRenderer.hpp"
#include "zimovka/rendering/hud/HudViewModel.hpp"
#include "zimovka/rendering/texture/TextTexture.hpp"

namespace zimovka{
/**
 * @brief HUD描画関係の処理を管理するクラス
 *
 * GameTextOverlayと同じ形式でTTF_Fontを所有し，TextTextureを持つ
 * HUD領域のテキスト描画・プリミティブ(矩形)と文字列の両方をここで管理する
 */
class HudRenderer{
private:
    SDL_Renderer* renderer_ = nullptr;  // 所有しない
    TTF_Font*     font_     = nullptr;  // 所有する
    TextTexture   reserve_ammo_text_;
    // リソース解放用
    void Reset() noexcept;

public:
    HudRenderer() = default;
    ~HudRenderer();

    // TTF_Font・TextTexture所有のためコピー禁止
    HudRenderer(const HudRenderer&)            = delete;
    HudRenderer& operator=(const HudRenderer&) = delete;

    // 初期化処理
    void Initialize(
        SDL_Renderer*      renderer,
        const std::string& font_path,
        int                font_size
    );

    // HUD領域の描画処理
    void Render(
        const HudViewModel& model,
        PrimitiveRenderer&  primitives
    );
    // getter
    bool IsFontLoaded() const noexcept{
        return font_ != nullptr;
    }
};

} // namespace zimovka

#endif  // ZIMOVKA_RENDERING_HUD_HUDRENDERER_HPP_
