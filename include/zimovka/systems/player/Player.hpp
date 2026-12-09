#ifndef ZIMOVKA_SYSTEMS_PLAYER_PLAYER_HPP_
#define ZIMOVKA_SYSTEMS_PLAYER_PLAYER_HPP_

#include <cstdint>

#include "zimovka/core/Circle.hpp"
#include "zimovka/core/Vec2.hpp"
#include "zimovka/systems/player/PlayerEnteringState.hpp"

namespace zimovka{
/**
 * @brief プレイヤーの情報を管理する構造体
 * 
 */
struct Player{
    // 座標
    Vec2 position{480.0f, 600.0f};
    // 通常移動速度
    float normal_speed = 320.0f;
    // 低速移動速度
    float slow_speed   = 140.0f;
    // プレイヤーの幅/高さ
    float width        = 24.0f;
    float height       = 24.0f;
    // 当たり判定半径(当たり判定は円)
    float hit_radius   = 4.0f;
    // 無敵時間(0: 通常状態，>0: 無敵状態)
    std::uint32_t invincibility_tick_remaining = 0;
    // 低速移動管理用
    bool is_focused = false;
    // スポーン時の演出関係
    PlayerEnteringState entering_state{};

    // 当たり判定getter
    Circle GetHurtboxCircle() const noexcept {
        return {position, hit_radius};
    }
};

}   // namespace zimovka

#endif  // ZIMOVKA_SYSTEMS_PLAYER_PLAYER_HPP_
