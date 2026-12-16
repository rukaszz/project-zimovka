#include "zimovka/statistics/RunStatisticsCollector.hpp"

#include <filesystem>
#include <fstream>
#include <iostream>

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

/**
 * @brief Application::Run()終了時に呼び出して統計情報を吐き出す
 * 
 */
bool RunStatisticsCollector::OutputStatsCsv(const std::string& csv_path_str){
    // 引数チェック
    const std::filesystem::path csv_path = csv_path_str;
    const std::filesystem::path parent = csv_path.parent_path();
    if(!std::filesystem::exists(parent)){
        std::cerr << "The CSV path for statistical output is invalid. \n";
        return false;
    }
    // ファイル出力ストリーム宣言
    std::ofstream ofs(csv_path, std::ios::binary);
    if(!ofs){
        std::cerr << "File streams is busy. \n";
        return false;
    }
    // ヘッダ構成
    ofs << "simulated_ticks,shoot_pressed,shots_fired,shot_spawn_failures,";
    ofs << "reloadstarted,reload_completed,confirmed_hits,ammo_exhaustion_count,";
    ofs << "ammo_exhausted_ticks,magazine_ammo,reserve_ammo\n";
    // stats_の中身を吐き出す
    ofs << stats_ << '\n';
    
    return ofs.good();
}
} // namespace zimovka
