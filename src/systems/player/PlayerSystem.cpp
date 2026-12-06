#include "zimovka/systems/player/PlayerSystem.hpp"

#include <cmath>
#include <algorithm>
#include <stdexcept>

#include "zimovka/rendering/Color.hpp"
#include "zimovka/input/Action.hpp"
#include "zimovka/rendering/PrimitiveRenderer.hpp"
#include "zimovka/systems/player/PlayerEnteringState.hpp"

namespace zimovka{

/**
 * @brief Player, PlayerSystemの初期化
 * 
 * @param screen_width 
 * @param screen_height 
 */
void PlayerSystem::Initialize(float screen_width, float screen_height){
    // 引数チェック
    // WindowサイドはPlayerのサイズより大きくなければならない
    if(!(screen_width  > player_.width && screen_height > player_.height
       && std::isfinite(screen_width) && std::isfinite(screen_height)))
    {
        throw std::invalid_argument("Invalid screen size in Player initialization.");
    }
    // メンバ変数初期化
    screen_width_  = screen_width;
    screen_height_ = screen_height;
    // Playerの全状態を初期化
    player_ = Player{};
    // プレイヤーは画面下方へ出す
    player_.position = {
        screen_width_ * 0.5f, 
        screen_height_ * 0.8f
    };
}

/**
 * @brief プレイヤーの無敵時間減算処理
 * 
 * ※BombSystemが管理している無敵時間とは別
 */
void PlayerSystem::AdvanceInvincibilityTick() noexcept{
    if(IsInvincible()){
        --player_.invincibility_tick_remaining;
    }
}

/**
 * @brief プレイヤーに関する更新処理
 * 現状はキー入力に応じた移動処理のみ
 * 
 * @param dt 
 * @param input 
 */
void PlayerSystem::Update(float dt, const InputState& input){
    // 低速移動状態か確認
    player_.is_focused = input.IsHeld(zimovka::Action::Slow);
    // 被弾時などのスポーン処理
    if(IsSpawning()){
        UpdateSpawn();
        return;     // リスポーン中は演出でのみ座標を更新する
    }
    // 移動方向ベクトル
    Vec2 dir(0.0f, 0.0f);
    // 入力処理(移動)
    if(input.IsHeld(zimovka::Action::MoveLeft)){
        dir.x -= 1.0f;
    }
    if(input.IsHeld(zimovka::Action::MoveRight)){
        dir.x += 1.0f;
    }
    if(input.IsHeld(zimovka::Action::MoveUp)){
        dir.y -= 1.0f;
    }
    if(input.IsHeld(zimovka::Action::MoveDown)){
        dir.y += 1.0f;
    }
    // 斜め移動
    if(!dir.IsZero()){
        dir = dir.Normalized();
    }
    // 移動速度決定
    const float speed = player_.is_focused ? player_.slow_speed : player_.normal_speed;
    // 座標計算
    player_.position += dir * (speed * dt);
    // 画面外に出るなら補正
    ClampToScreen();
}

/**
 * @brief プレイヤーの再出現(復帰)を行う演出込みのスポーン設定用処理
 * 
 */
void PlayerSystem::StartSpawn(){
    const Vec2 target(screen_width_ * 0.5f, screen_height_ * 0.8f);
    const Vec2 start (screen_width_ * 0.5f, screen_height_ + player_.height);
    // プレイヤー設定
    player_.position = start;
    player_.entering_state = {
        .entering             = true, 
        .enter_elapsed_ticks  = 0, 
        .enter_duration_ticks = 60, // 60 ticks = 1秒 TODO: configなどで外出ししたい
        .enter_start          = start, 
        .enter_target         = target,
    };
    player_.invincibility_tick_remaining = 180;  // 3秒 TODO: configなどで外出ししたい
}

/**
 * @brief Updateで呼ばれるリスポーン処理
 * 
 * この処理が実行中かどうかはIsSpawning()で判定すること
 */
void PlayerSystem::UpdateSpawn(){
    // 最初に演出用時間を加算
    ++player_.entering_state.enter_elapsed_ticks;
    // 線形補間用時間t
    const float t = static_cast<float>(player_.entering_state.enter_elapsed_ticks)
                    / static_cast<float>(player_.entering_state.enter_duration_ticks);
    const Vec2 start  = player_.entering_state.enter_start;
    const Vec2 target = player_.entering_state.enter_target;
    // 演出完了
    if(t >= 1.0f){
        // 補完
        player_.position = target;
        player_.entering_state.entering = false;
    } else {
        // 線形補間(Vec2演算)で画面下〜スポーン位置へ移動する
        player_.position = start + (target - start) * t;
    }
    return;
}

/**
 * @brief プレイヤー座標が画面外に出ないように補正する
 * 
 */
void PlayerSystem::ClampToScreen(){
    // プレイヤーの幅/高さから中心座標を取得
    const float half_w = player_.width * 0.5f;
    const float half_h = player_.height * 0.5f;
    // プレイヤーの身体が画面左端からでるなら補正
    if(player_.position.x < half_w){
        player_.position.x = half_w;
    }
    // プレイヤーの身体が画面右端からでるなら補正
    if(player_.position.x > screen_width_ - half_w){
        player_.position.x = screen_width_ - half_w;
    }
    // プレイヤーの身体が画面上端からでるなら補正
    if(player_.position.y < half_h){
        player_.position.y = half_h;
    }
    // プレイヤーの身体が画面下端からでるなら補正
    if(player_.position.y > screen_height_ - half_h){
        player_.position.y = screen_height_ - half_h;
    }
}

}   // namespace zimovka
