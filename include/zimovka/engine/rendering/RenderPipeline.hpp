#ifndef ZIMOVKA_ENGINE_RENDERING_RENDERPIPELINE_HPP_
#define ZIMOVKA_ENGINE_RENDERING_RENDERPIPELINE_HPP_

#include <SDL2/SDL.h>
#include <concepts>

#include "zimovka/engine/update/UpdatePipeline.hpp"
#include "zimovka/rendering/Renderer.hpp"
#include "zimovka/rendering/PrimitiveRenderer.hpp"
#include "zimovka/rendering/hud/HudRenderer.hpp"
#include "zimovka/rendering/overlay/GameTextOverlay.hpp"
#include "zimovka/rendering/sprite/SpriteRenderer.hpp"
#include "zimovka/rendering/texture/TextureStore.hpp"

namespace zimovka{
/**
 * @brief 1描画フレームの描画順序を管理する
 *
 */
class RenderPipeline{
private:
    GameTextOverlay text_overlay_;   // TTF_Fontを所有する(プレイフィールド用)
    HudRenderer     hud_renderer_;   // TTF_Fontを所有する(HUD用)

    // RenderFrameの処理分割
    void DrawEnemies(
        const UpdatePipeline& gameplay,
        SpriteRenderer&       sprites,
        PrimitiveRenderer&    primitives,
        const TextureStore&   textures,
        bool draw_debug_collision
    );
    void DrawBoss(
        const UpdatePipeline& gameplay,
        SpriteRenderer&       sprites,
        PrimitiveRenderer&    primitives,
        const TextureStore&   textures,
        bool draw_debug_collision    
    );
    void DrawBullets(
        const UpdatePipeline& gameplay,
        SpriteRenderer&       sprites,
        const TextureStore&   textures
    );
    void DrawPlayer(
        const UpdatePipeline& gameplay,
        SpriteRenderer&       sprites,
        PrimitiveRenderer&    primitives,
        const TextureStore&   textures
    );
    void DrawBossInfo(const UpdatePipeline& gameplay, PrimitiveRenderer& primitives);
    void DrawTextOverlay(const UpdatePipeline& gameplay);
    void DrawHUD(const UpdatePipeline& gameplay, PrimitiveRenderer& primitives);

public:
    // フォントの読み込み等を含めた初期化
    void Initialize(SDL_Renderer* renderer, const std::string& font_path);
    // タイトルの描画
    bool RenderTitle();
    // リザルトの描画
    bool RenderResult();
    // タイトルの描画
    bool RenderGameOver();
    // ゲーム全体の描画処理
    void RenderFrame(
        const UpdatePipeline& gameplay,
        Renderer&             renderer,
        SpriteRenderer&       sprites,
        PrimitiveRenderer&    primitives,
        const TextureStore&   textures,
        bool draw_debug_collision
    );
};
} // namespace zimovka

#endif  // ZIMOVKA_ENGINE_RENDERING_RENDERPIPELINE_HPP_
