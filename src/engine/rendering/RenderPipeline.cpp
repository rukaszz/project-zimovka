#include "zimovka/engine/rendering/RenderPipeline.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>

#include "zimovka/config/ScreenLayout.hpp"
#include "zimovka/rendering/Renderer.hpp"
#include "zimovka/rendering/hud/BossHudRenderer.hpp"
#include "zimovka/rendering/hud/BossHudViewModel.hpp"
#include "zimovka/rendering/hud/HudConfig.hpp"
#include "zimovka/rendering/hud/HudRenderer.hpp"
#include "zimovka/rendering/hud/HudViewModel.hpp"
#include "zimovka/rendering/texture/TextureId.hpp"
#include "zimovka/systems/boss/BossStatus.hpp"
#include "zimovka/systems/boss/BossAttackStep.hpp"

namespace zimovka{
// 仮定数
namespace{
    constexpr Vec2 PLAYER_BULLET_SIZE{
        8.0f, 16.0f
    };
    constexpr Vec2 ENEMY_BULLET_SIZE{
        14.0f, 14.0f
    };
    constexpr int FONT_SIZE = 48;
}   // anonymous namespace

/**
 * @brief 初期化関数
 * 
 * GameTextOverlayへのフォント読み込み
 * 
 * @param renderer 
 * @param font_path 
 */
void RenderPipeline::Initialize(
    SDL_Renderer* renderer,
    const std::string& font_path
)
{
    text_overlay_.Load(renderer, font_path, FONT_SIZE);
    hud_renderer_.Initialize(renderer, font_path, HudConfig::HUD_FONT_SIZE);
}

/**
 * @brief タイトルの描画処理
 * 
 * @return true 
 * @return false 
 */
bool RenderPipeline::RenderTitle(){
    // デフォルトがfalseなのでこの関数が呼ばれなくなる=show_press_startはfalseとなる
    GameTextOverlayViewModel model{};
    model.show_press_start = true;

    return text_overlay_.Render(model);
}

/**
 * @brief リザルトの描画処理
 * 
 * @return true 
 * @return false 
 */
bool RenderPipeline::RenderResult(){
    // デフォルトがfalseなのでこの関数が呼ばれなくなる=show_press_startはfalseとなる
    GameTextOverlayViewModel model{};
    model.show_result = true;

    return text_overlay_.Render(model);
}

/**
 * @brief ゲームオーバーの描画処理
 * 
 * @return true 
 * @return false 
 */
bool RenderPipeline::RenderGameOver(){
    // デフォルトがfalseなのでこの関数が呼ばれなくなる=show_press_startはfalseとなる
    GameTextOverlayViewModel model{};
    model.show_game_over = true;

    return text_overlay_.Render(model);
}

/**
 * @brief 規定の順序で各種の描画処理を行う
 *
 * 処理順序は
 * Background
 * Enemy
 * Player Bullet
 * Enemy Bullet
 * Player
 * Effects
 * Debug collision
 * HUD
 *
 * @param gameplay: const取得用
 * @param renderer
 * @param sprites
 * @param primitives
 * @param textures
 * @param draw_debug_collision
 */
void RenderPipeline::RenderFrame(
    const UpdatePipeline& gameplay,
    Renderer&             renderer,
    SpriteRenderer&       sprites,
    PrimitiveRenderer&    primitives,
    const TextureStore&   textures,
    bool draw_debug_collision
)
{
    using namespace ScreenLayout;

    // ── ゲームプレイ領域描画 ─────────────────────────────────
    // HUD領域へゲームオブジェクトがはみ出さないようにクリップする
    renderer.SetClipRect(
        static_cast<int>(PLAYFIELD_X),
        static_cast<int>(PLAYFIELD_Y),
        static_cast<int>(PLAYFIELD_WIDTH),
        static_cast<int>(PLAYFIELD_HEIGHT)
    );

    // Enemy描画
    DrawEnemies(gameplay, sprites, primitives, textures, draw_debug_collision);
    // Boss
    DrawBoss(gameplay, sprites, primitives, textures, draw_debug_collision);
    // Bullets(Player and Enemies)
    DrawBullets(gameplay, sprites, textures);
    // Player描画
    DrawPlayer(gameplay, sprites, primitives, textures);
    // Boss HPバー(プレイフィールド上部に重ねて描画)
    DrawBossInfo(gameplay, primitives);
    // GameTextOverlay(プレイフィールドへの文字描画)
    DrawTextOverlay(gameplay);

    // ── HUD描画 ──────────────────────────────────────────────
    // HUD領域にクリップを切り替え
    renderer.SetClipRect(
        static_cast<int>(HUD_X),
        static_cast<int>(HUD_Y),
        static_cast<int>(HUD_WIDTH),
        static_cast<int>(HUD_HEIGHT)
    );
    // HUD描画
    DrawHUD(gameplay, primitives);
    // すべての描画が終わったらクリップを解除する
    renderer.ClearClipRect();
}

// ── 描画処理分割用関数群 ──────────────────────────────────────────────
/**
 * @brief 敵描画処理
 * 
 * @param gameplay 
 * @param sprites 
 * @param primitives 
 * @param textures 
 * @param draw_debug_collision 
 */
void RenderPipeline::DrawEnemies(
    const UpdatePipeline& gameplay, 
    SpriteRenderer& sprites, 
    PrimitiveRenderer& primitives, 
    const TextureStore& textures, 
    bool draw_debug_collision
)
{
    for(const Enemy& enemy : gameplay.GetEnemySystem().GetEnemies()){
        if(!enemy.active){
            continue;
        }
        sprites.Draw(
            textures.GetTexture(TextureId::EnemyPrototype),
            {   // SpriteDrawParams
                .center = enemy.position,
                .size   = enemy.render_size,
            }
        );
        // デバッグ時は当たり判定円を描画
        if(draw_debug_collision){
            const Circle hurtbox = enemy.GetHurtboxCircle();
            primitives.DrawFilledCircle(
                hurtbox.center.x,
                hurtbox.center.y,
                hurtbox.radius,
                {128, 32, 32, 255}
            );
        }
    }
}
/**
 * @brief ボス描画処理
 * 
 * @param gameplay 
 * @param sprites 
 * @param primitives 
 * @param textures 
 * @param draw_debug_collision 
 */
void RenderPipeline::DrawBoss(
    const UpdatePipeline& gameplay, 
    SpriteRenderer& sprites, 
    PrimitiveRenderer& primitives, 
    const TextureStore& textures, 
    bool draw_debug_collision
)
{
    if(gameplay.GetBossSystem().IsNotInactive()){
        const auto&  boss = gameplay.GetBossSystem().GetBoss();
        Vec2         draw_size  = boss.render_size;
        std::uint8_t draw_alpha = 255;
        // 瞬間移動演出
        if(boss.move_type == BossMoveType::Teleportation
        && boss.move_duration_ticks > 0
        && boss.move_elapsed_ticks  < boss.move_duration_ticks
        )
        {
            const float t = static_cast<float>(boss.move_elapsed_ticks)
                            / static_cast<float>(boss.move_duration_ticks);
            // 255 → 50まで線形フェード(完全透明にはしない)
            draw_alpha = static_cast<std::uint8_t>(255.0f * (1.0f - t * 0.8f));
        }
        // 敗北時の演出
        if(boss.status == BossStatus::Defeating && boss.defeating_duration_ticks > 0){
            // 縮小率: 残tick割合でサイズを1.0→0.0に縮める
            // defeating_duration_ticks > 0はBossSystem::Start()で保証
            const float t = static_cast<float>(boss.defeating_ticks_remaining)
                            / static_cast<float>(boss.defeating_duration_ticks);
            draw_size = { 
                boss.render_size.x * t, 
                boss.render_size.y * t 
            };

            const std::uint64_t defeating_tick_elapsed 
                = boss.defeating_duration_ticks - boss.defeating_ticks_remaining;
            // アルファ点滅: cos波で0〜255を8tick周期で往復(2π/λでλは波長)
            const float phase = static_cast<float>(defeating_tick_elapsed)
                              * (2.0f * std::numbers::pi_v<float> / 8.0f);
            draw_alpha = static_cast<std::uint8_t>(
                255.0f * (0.5f + 0.5f * std::cos(phase))
            );
        }
        // 敗北演出でサイズ縮小処理が入るため0より大きい場合のみ描画
        if(draw_size.x > 0.0f && draw_size.y > 0.0f){
            sprites.Draw(
                textures.GetTexture(TextureId::BossPrototype),
                {
                    .center = boss.position,
                    .size   = draw_size,
                    .alpha  = draw_alpha,
                }
            );
        }
        // 当たり判定用の円の描画
        if(draw_debug_collision && boss.status == BossStatus::Fighting){
            const Circle hurtbox = boss.GetHurtboxCircle();
            primitives.DrawFilledCircle(
                hurtbox.center.x,
                hurtbox.center.y,
                hurtbox.radius,
                {128, 32, 32, 255}
            );
        }
    }
}
/**
 * @brief 弾描画処理
 * 
 * 現状は自機弾，敵弾共通
 * 
 * @param gameplay 
 * @param sprites 
 * @param textures 
 */
void RenderPipeline::DrawBullets(
    const UpdatePipeline& gameplay, 
    SpriteRenderer& sprites, 
    const TextureStore& textures
)
{
    // Player Bullets
    for(const Bullet& pb : gameplay.GetPlayerBullets().GetBullets()){
        if(!pb.active){
            continue;
        }
        sprites.Draw(
            textures.GetTexture(TextureId::PlayerBullet),
            {   // SpriteDrawParams
                .center = pb.position,
                .size   = PLAYER_BULLET_SIZE
            }
        );
    }
    // Enemy Bullets
    for(const Bullet& eb : gameplay.GetEnemyBullets().GetBullets()){
        if(!eb.active){
            continue;
        }
        sprites.Draw(
            textures.GetTexture(TextureId::EnemyBullet),
            {   // SpriteDrawParams
                .center = eb.position,
                .size   = ENEMY_BULLET_SIZE
            }
        );
    }
}
/**
 * @brief 自機描画処理
 * 
 * @param gameplay 
 * @param sprites 
 * @param textures 
 */
void RenderPipeline::DrawPlayer(
    const UpdatePipeline& gameplay, 
    SpriteRenderer& sprites, 
    PrimitiveRenderer& primitives, 
    const TextureStore& textures
)
{
    const auto& player = gameplay.GetPlayerSystem().GetPlayer();
    std::uint8_t draw_alpha = 255;
    if(player.invincibility_tick_remaining > 0){
        draw_alpha = ((player.invincibility_tick_remaining / 4) % 2 == 0) ? 255 : 64;
    }
    sprites.Draw(
        textures.GetTexture(TextureId::Player),
        {   // SpriteDrawParams
            .center = player.position,
            .size   = {48.0f, 48.0f},
            .alpha  = draw_alpha,
        }
    );
    if(player.is_focused){
        const Circle hurtbox = player.GetHurtboxCircle();
        primitives.DrawFilledCircle(
            hurtbox.center.x, hurtbox.center.y, 
            hurtbox.radius, 
            {255, 64, 64, 255}
        );
    }
}
/**
 * @brief ボスの情報描画処理
 * 
 * プレイフィールド上に描画する
 * ※現状はボスのHPバーのみ
 * 
 * @param gameplay 
 * @param primitives 
 */
void RenderPipeline::DrawBossInfo(const UpdatePipeline& gameplay, PrimitiveRenderer& primitives){
    const auto& boss_sys = gameplay.GetBossSystem();
    BossHudViewModel boss_hud;
    // HPバー表示判定
    const bool visible = boss_sys.IsFighting() || boss_sys.IsEntering();
    boss_hud.visible = visible;
    if(visible){
        boss_hud.hp          = boss_sys.GetBoss().hp;
        boss_hud.clear_at_hp = boss_sys.GetPhase().clear_at_hp;
        // GetPhase()はInactive時は呼ばない※phasesが空のときクラッシュするため
        boss_hud.max_hp      = boss_sys.IsNotInactive() ? boss_sys.GetPhase().max_hp : 0;
    }
    BossHudRenderer boss_hud_renderer;
    boss_hud_renderer.Render(boss_hud, primitives);
}
/**
 * @brief テキスト描画処理
 * 
 * プレイフィールド上に描画する文字列の処理
 * 
 * @param gameplay 
 */
void RenderPipeline::DrawTextOverlay(const UpdatePipeline& gameplay){
    const auto& boss_sys   = gameplay.GetBossSystem();
    const auto& phase      = gameplay.GetStagePhase();
    const bool  in_warning = boss_sys.IsFighting() &&
        (boss_sys.GetAttackStep() == BossAttackStep::SpecialWarning);
    const bool  in_clear   = (phase.stage_state == StageStatement::Cleared);
    // ViewへデータをセットしてRenderへ渡す
    GameTextOverlayViewModel overlay_view{};
    // 警告表示
    if(in_warning){
        const auto& boss = boss_sys.GetBoss();
        overlay_view.show_warning            = true;
        // Bossのwarningの定義から表示時間を取得
        overlay_view.warning_duration_ticks  =
            boss_sys.GetPhase().attack_sequence[boss.attack_step_index].duration_ticks;
        overlay_view.warning_ticks_remaining = boss.attack_step_ticks_remaining;
    }else if(in_clear){
        const auto duration = gameplay.GetStageClearDurationTicks();
        const bool within_duration = phase.stage_clear_ticks_elapsed < duration;
        overlay_view.show_stage_clear            = within_duration;
        overlay_view.stage_clear_duration_ticks  = duration;
        overlay_view.stage_clear_ticks_remaining =
            within_duration ? (duration - phase.stage_clear_ticks_elapsed) : 0;
    }

    (void)text_overlay_.Render(overlay_view);
}
/**
 * @brief プレイフィールド外の情報描画処理
 * 
 * @param gameplay 
 * @param primitives 
 */
void RenderPipeline::DrawHUD(const UpdatePipeline& gameplay, PrimitiveRenderer& primitives){
    // UpdatePipelineから表示用データのスナップショットを構築する
    const auto& weapon_state  = gameplay.GetPlayerWeaponSystem().GetState();
    const auto& weapon_config = gameplay.GetPlayerWeaponSystem().GetConfig();
    const auto& player_lives  = gameplay.GetPlayerLives();
    const auto& bomb_state    = gameplay.GetBombSystem().GetState();

    // リロード進捗: [0.0, 1.0]にclampしてViewModelに渡す
    // ※リロード中でない場合やduration=0の場合は0.0のまま
    float reload_progress = 0.0f;
    if(weapon_state.IsReloading() && weapon_config.reload_duration_ticks > 0){
        reload_progress = std::clamp(
            1.0f - static_cast<float>(weapon_state.reload_ticks_remaining)
                 / static_cast<float>(weapon_config.reload_duration_ticks),
            0.0f, 
            1.0f
        );
    }
    // HudRendererへ渡すviewを作成
    HudViewModel hud_model;
    hud_model.ammo             = weapon_state.ammo;
    hud_model.max_ammo         = weapon_config.max_ammo;
    hud_model.reserve_ammo     = weapon_state.reserve_ammo;
    hud_model.max_reserve_ammo = weapon_config.max_reserve_ammo;
    hud_model.reloading        = weapon_state.IsReloading();
    hud_model.reload_progress  = reload_progress;
    hud_model.player_lives     = player_lives;
    hud_model.bomb_stock       = bomb_state.stock;

    hud_renderer_.Render(hud_model, primitives);
}
} // namespace zimovka
