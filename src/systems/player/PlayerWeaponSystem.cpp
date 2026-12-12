#include "zimovka/systems/player/PlayerWeaponSystem.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>

#include "zimovka/input/Action.hpp"
#include "zimovka/core/Vec2.hpp"

namespace zimovka{
/**
 * @brief Construct a new Player Weapon System:: Player Weapon System object
 * 
 * 引数としてPlayerWeaponConfigを受け取り内容をチェックする
 * 
 * @param config 
 */
PlayerWeaponSystem::PlayerWeaponSystem(
    PlayerWeaponConfig config
) : config_(config)
{
    // 引数のconfigを分解して内容をチェック
    if(config_.max_ammo == 0){
        throw std::invalid_argument(
            "PlayerWeaponConfig::max_ammo must be positive. "
        );
    }
    if(config_.reload_duration_ticks == 0){
        throw std::invalid_argument(
            "PlayerWeaponConfig::reload_duration_ticks must be positive. "
        );
    }
    // isfinite()を用いてNaNを排除する
    if(!std::isfinite(config_.bullet_speed) || config_.bullet_speed <= 0.0f){
        throw std::invalid_argument(
            "PlayerWeaponConfig::bullet_speed must be positive. "
        );
    }
    if(!std::isfinite(config_.bullet_radius) || config_.bullet_radius <= 0.0f){
        throw std::invalid_argument(
            "PlayerWeaponConfig::bullet_radius must be positive. "
        );
    }
    if(!std::isfinite(config_.bullet_cancel_radius)
    || config_.bullet_cancel_radius <= 0.0f
    || config_.bullet_cancel_radius <  config_.bullet_radius)
    {
        throw std::invalid_argument(
            "bullet_cancel_radius must be finite and greater than or equal to bullet_radius"
        );
    }
    if(!std::isfinite(config_.muzzle_offset.x)
    || !std::isfinite(config_.muzzle_offset.y)){
        throw std::invalid_argument(
            "PlayerWeaponConfig::muzzle_offset must be finite. "
        );
    }
    // 初期の予備弾薬が0は不正としていない
    if(config_.initial_reserve_ammo > config_.max_reserve_ammo){
        throw std::invalid_argument(
            "Initial reserve ammo exceeds maximum reserve ammo. "
        );
    }
    // 初期化
    ResetForNewRun();
}

/**
 * @brief ゲームリセット時のリセット処理
 * 
 * 弾薬等を初期化する
 */
void PlayerWeaponSystem::ResetForNewRun() noexcept{
    state_ = PlayerWeaponState{};
    state_.ammo = config_.max_ammo;
    state_.reserve_ammo = config_.initial_reserve_ammo;
}

/**
 * @brief プレイヤースポーン時のリセット処理
 * 
 * 弾薬はそのままで各種のタイマーを初期化するだけ
 */
void PlayerWeaponSystem::ResetForRespawn() noexcept{
    state_.cooldown_ticks_remaining = 0;
    state_.reload_ticks_remaining = 0;
}

/**
 * @brief 武器のリロードで呼ばれる
 * 
 * @param events 
 */
void PlayerWeaponSystem::StartReload(PlayerWeaponEvents& events) noexcept{
    // リロード時間設定
    state_.reload_ticks_remaining = config_.reload_duration_ticks;
    events.reload_started = true;   // 参照しているのでtrueが設定される
}

/**
 * @brief リロード処理
 * 完了はイベント経由で通知する
 * 
 * @param events 
 */
void PlayerWeaponSystem::CompleteReload(PlayerWeaponEvents& events) noexcept{
    // マガジン空き容量
    const auto missing_ammo = config_.max_ammo - state_.ammo;
    // 予備弾薬から移送する弾数(minなので空き容量>予備弾薬でもリロード可能)
    const auto transfer_ammo = std::min(missing_ammo, state_.reserve_ammo);
    // 弾薬を移送
    state_.ammo += transfer_ammo;
    state_.reserve_ammo -= transfer_ammo;
    // 完了を通知
    events.reload_completed = true;
}

/**
 * @brief 予備弾薬に弾を追加するAPI
 * ※state_.reserve_ammo <= config_.max_reserve_ammoが前提
 * 
 * @param amount 
 * @return std::uint32_t 追加できた弾数
 */
std::uint32_t PlayerWeaponSystem::AddReserveAmmo(std::uint32_t amount) noexcept{
    const auto available_capacity = config_.max_reserve_ammo - state_.reserve_ammo;
    const auto addable_ammo = std::min(amount, available_capacity);
    state_.reserve_ammo += addable_ammo;
    return addable_ammo;
}

/**
 * @brief PlayerWeaponSystemの状態を，Tick(ゲームループ単位)で更新する
 * 
 * Weaponの状況はWeaponTikcEventsで管理する
 * リロードはイベントを発行するだけ
 * 
 * @param input 
 * @param player 
 * @param player_bullets 
 * @return WeaponTickEvents 
 */
PlayerWeaponEvents PlayerWeaponSystem::UpdateTick(
    const InputState& input, 
    const Player& player, 
    BulletSystem& player_bullets
)
{
    // イベントの状態保持用変数
    PlayerWeaponEvents events{};
    // ────────────────────────────────
    // 最初に射撃クールダウン/リロードの状態のチェック    
    // ────────────────────────────────
    // クールダウン中でもリロードは進行する
    if(state_.cooldown_ticks_remaining > 0){
        --state_.cooldown_ticks_remaining;
    }
    // リロード中は射撃できない
    if(state_.IsReloading()){
        --state_.reload_ticks_remaining;
        // リロード時間が0になった
        if(!state_.IsReloading()){
            CompleteReload(events);
        }
        return events;
    }
    // 能動的なリロード(弾数が最大以下で実施可能)
    if(input.IsPressed(Action::Reload) && CanReload()){
        StartReload(events);
        return events;
    }
    // 外的要因で残弾ゼロになった場合もreload開始
    if(state_.ammo == 0){
        if(CanReload()){
            StartReload(events);
        }
        // 予備弾薬が0ならリロードしない
        return events;
    }
    // ────────────────────────────────
    // 射撃に関する確認や設定    
    // ────────────────────────────────
    // Z押した瞬間だけ発射(押しっぱなしでは撃たないしクールダウン中も不可)
    if(!input.IsPressed(Action::Shoot) || !state_.IsReadyToFire()){
        return events;
    }
    // 発射位置設定
    const Vec2 muzzle_position{
        player.position.x + config_.muzzle_offset.x, 
        player.position.y - player.height * 0.5f   // プレイヤー中央上くらいから発射
            + config_.muzzle_offset.y
    };
    // 弾の発生
    // NOTE: 敵弾と共通のシステムで，プールを別にして自機弾を管理している
    const bool fired = player_bullets.Spawn(
        muzzle_position, 
        Vec2{0.0f, -config_.bullet_speed}, 
        config_.bullet_radius, 
        config_.bullet_cancel_radius, 
        config_.bullet_color
    );
    // 発射できたか
    if(!fired){
        events.spawn_failed = true;
        return events;
    }
    // ────────────────────────────────
    // 発射処理    
    // ────────────────────────────────
    // 残弾-1
    --state_.ammo;
    // クールダウン設定
    state_.cooldown_ticks_remaining = config_.shot_cooldown_ticks;
    // 発射した
    events.shot_fired = true;
    // 残弾0なら自動リロード
    if(state_.ammo == 0 && CanReload()){
        StartReload(events);
    }

    return events;
}

}   // namespace zimovka
