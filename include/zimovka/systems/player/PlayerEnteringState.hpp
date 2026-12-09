#ifndef ZIMOVKA_SYSTEMS_PLAYER_PLAYERENTERINGSTATE_HPP_
#define ZIMOVKA_SYSTEMS_PLAYER_PLAYERENTERINGSTATE_HPP_

#include <cstdint>

#include "zimovka/core/Vec2.hpp"

namespace zimovka{
/**
 * @brief プレイヤーの登場関連の演出用構造体
 * 
 */
struct PlayerEnteringState{
    bool entering = false;
    std::uint32_t enter_elapsed_ticks  = 0;
    std::uint32_t enter_duration_ticks = 0; // 初期化時に設定
    Vec2 enter_start{};     // プレイヤー登場位置(画面外)
    Vec2 enter_target{};    // スポーン位置(ここへ移動する)
};
} // namespace zimovka

#endif  // ZIMOVKA_SYSTEMS_PLAYER_PLAYERENTERINGSTATE_HPP_
