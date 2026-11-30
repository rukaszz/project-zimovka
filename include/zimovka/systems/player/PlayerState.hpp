#ifndef ZIMOVKA_SYSTEMS_PLAYER_PLAYERSTATE_HPP_
#define ZIMOVKA_SYSTEMS_PLAYER_PLAYERSTATE_HPP_

#include <cstdint>

namespace zimovka{
/**
 * @brief プレイヤーの状態管理
 * 
 */
struct PlayerState{
    // 残機: デフォルト3機
    std::uint32_t remaining_lives = 3;
};
} // namespace zimovka

#endif  // ZIMOVKA_SYSTEMS_PLAYER_PLAYERSTATE_HPP_
