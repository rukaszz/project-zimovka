#include "zimovka/statistics/RunStatisticsCollector.hpp"

#include "zimovka/input/Action.hpp"

namespace zimovka{
/**
 * @brief メンバ変数初期化
 * 
 */
void RunStatisticsCollector::Reset() noexcept{
    // RunStatisticsを空に
    stats_ = RunStatistics{};
    was_ammo_exhausted_ = false;
}

/**
 * @brief Tick単位での統計情報収集関数
 * 
 * @param input 
 * @param events 
 * @param gameplay 
 */
void RunStatisticsCollector::ObserveTick(
    const InputState& input, 
    const GameplayTickEvents& events, 
    const UpdatePipeline& gameplay
) noexcept {
    // Tick計測
    ++stats_.simulated_ticks;
    // 各種のデータを収集
    stats_.shoot_pressed += input.IsPressed(Action::Shoot) ? 1u : 0u;
    stats_.shots_fired += events.weapon.shot_fired ? 1u : 0u;
    stats_.shot_spawn_failures += events.weapon.reload_started ? 1u : 0u;
    stats_.reload_started += events.weapon.reload_started ? 1u : 0u;
    stats_.reload_completed += events.weapon.reload_completed ? 1u : 0u;
    stats_.confirmed_hits += events.player_hit ? 1u : 0u;

    const auto& weapon = gameplay.GetPlayerWeaponSystem().GetState();
    stats_.magazine_ammo = weapon.ammo;
    stats_.reserve_ammo = weapon.reserve_ammo;

    const bool exhausted = weapon.ammo == 0 && weapon.reserve_ammo == 0;
    // 弾薬が尽きたら+1
    if(exhausted && !was_ammo_exhausted_){
        ++stats_.ammo_exhaustion_count;
    }
    if(exhausted){
        ++stats_.ammo_exhausted_ticks;
    }
    was_ammo_exhausted_ = exhausted;
}
} // namespace zimovka
