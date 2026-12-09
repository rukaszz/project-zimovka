#ifndef ZIMOVKA_RENDERING_OVERLAY_GAMETEXTOVERLAYVIEWMODEL_HPP_
#define ZIMOVKA_RENDERING_OVERLAY_GAMETEXTOVERLAYVIEWMODEL_HPP_

#include <cstdint>

namespace zimovka{
/**
 * @brief 描画用にデータを構成するView
 * 
 * RenderPipeline→UpdatePipelineを参照しViewへデータを渡す
 */
struct GameTextOverlayViewModel{
    bool show_stage_clear = false;
    std::uint64_t stage_clear_duration_ticks  = 0; // クリア演出時間
    std::uint64_t stage_clear_ticks_remaining = 0; // クリア演出のカウントダウン

    bool show_warning     = false;
    std::uint64_t warning_duration_ticks  = 0;     // Warning演出時間
    std::uint64_t warning_ticks_remaining = 0;     // Warning演出のカウントダウン

    bool show_press_start = false;                 // タイトル「Press Z to Start」
    bool show_result      = false;                 // ゲーム終了時に「Press Esc to End」       
    bool show_game_over   = false;                 // ゲームオーバー時に「Press Z to Restart」  
};
} // namespace zimovka

#endif  // ZIMOVKA_RENDERING_OVERLAY_GAMETEXTOVERLAYVIEWMODEL_HPP_
