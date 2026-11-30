#ifndef ZIMOVKA_SYSTEMS_PLAYER_PLAYERSYSTEM_HPP_
#define ZIMOVKA_SYSTEMS_PLAYER_PLAYERSYSTEM_HPP_

#include "zimovka/input/InputState.hpp"
#include "zimovka/systems/player/Player.hpp"
#include "zimovka/rendering/PrimitiveRenderer.hpp"

namespace zimovka{
/**
 * @brief プレイヤーを管理するシステム
 * 
 * 画面上のプレイヤー関係の処理を行い，ショットなどは他システムで管理する
 */
class PlayerSystem{
private:
    // プレイヤー構造体
    Player player_;
    // 画面の大きさ
    float screen_width_ = 960.0f;
    float screen_height_ = 720.0f;

    // 画面外に出ないようにclampする関数
    void ClampToScreen();

public:
    // 初期化
    void Initialize(float screen_width, float screen_height);
    // 更新
    void Update(float dt, const InputState& input);
    // (リ)スポーン設定
    void StartSpawn(float screen_width, float screen_height);
    // リスポーン処理
    void Spawn();
    // getter
    const Player& GetPlayer() const noexcept{
        return player_;
    }
    const Vec2& GetPlayerPosition() const noexcept{
        return player_.position;
    }
    [[nodiscard]]
    const bool IsSpawning() const noexcept{
        return player_.entering_state.entering;
    }
};

}   // namespace zimovka

#endif  // ZIMOVKA_SYSTEMS_PLAYER_PLAYERSYSTEM_HPP_
