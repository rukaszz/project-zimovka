#include "zimovka/statistics/RunStatisticsCollector.hpp"

#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <sstream>

#include "zimovka/input/Action.hpp"

namespace zimovka{
/**
 * @brief セッションCSVパスを生成する
 * 2回目以降の呼び出しは何もしない
 *
 */
void RunStatisticsCollector::MakeCsvPath(){
    // csvパスが設定されていたら何もしない
    if(!session_csv_path_.empty()){
        return;
    }
    // 環境チェック
    if(!std::filesystem::exists(PARENT_CSV_PATH)){
        std::cerr << "The CSV path for statistical output is invalid.\n";
        return;
    }
    // 現在時刻取得
    const auto t = std::chrono::system_clock::to_time_t(
        std::chrono::system_clock::now()
    );
    // csvファイル名構成
    std::ostringstream oss;
    oss << PARENT_CSV_PATH << BASE_CSV_NAME
        << std::put_time(std::localtime(&t), "_%F_%H-%M-%S")
        << ".csv";
    session_csv_path_ = oss.str();
    return;
}

/**
 * @brief Run開始時に呼ぶメンバ変数初期化
 * run_index_カウンタはセッション通算なのでリセットしない
 * ※セッションCSVパスの初期化はMakeCsvPath()を呼び出す
 *
 */
void RunStatisticsCollector::Reset() noexcept{
    stats_ = RunStatistics{};
    was_ammo_exhausted_ = false;
}

/**
 * @brief Run終了時に呼ぶ
 * run_index_を確定してインクリメントし，終了理由を記録する
 *
 * @param outcome
 */
void RunStatisticsCollector::Finish(RunOutcome outcome) noexcept{
    stats_.run_index_  = run_index_++;
    stats_.run_outcome = static_cast<std::uint8_t>(outcome);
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
    stats_.shoot_pressed         += input.IsPressed(Action::Shoot) ? 1u : 0u;
    stats_.shots_fired           += events.weapon.shot_fired ? 1u : 0u;
    stats_.shot_spawn_failures   += events.weapon.spawn_failed ? 1u : 0u;
    stats_.reload_started        += events.weapon.reload_started ? 1u : 0u;
    stats_.reload_completed      += events.weapon.reload_completed ? 1u : 0u;
    stats_.confirmed_hits        += events.player_hit ? 1u : 0u;
    stats_.bomb_used             += events.bomb.activated ? 1u : 0;

    stats_.enemy_hits             += events.enemy_hit.hit_count;
    stats_.enemy_kills            += events.enemy_hit.kill_count;
    stats_.boss_hits              += events.boss_hit.hit_count;
    stats_.enemy_bullets_canceled += events.bullet_cancel.cancel_count;

    // seedは1回だけ格納したい
    if(stats_.seed == 0){
        stats_.seed = gameplay.GetRngSeed();
    }

    const auto& weapon   = gameplay.GetPlayerWeaponSystem().GetState();
    stats_.magazine_ammo = weapon.ammo;
    stats_.reserve_ammo  = weapon.reserve_ammo;
    if(stats_.boss_entry_total_ammo == 0 && gameplay.GetBossSystem().IsEntering()){
        stats_.boss_entry_total_ammo = weapon.ammo + weapon.reserve_ammo;
    }   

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
 * @brief セッションCSVへ1行追記する
 * ファイルが存在しない場合はヘッダ行を先頭に生成する
 *
 * @return true 追記成功
 * @return false session_csv_path_が未設定またはファイルオープン失敗
 */
bool RunStatisticsCollector::AppendRunToCsv(){
    // ファイルが存在しない場合のみヘッダを書く
    const bool write_header = !std::filesystem::exists(session_csv_path_);
    // 追記モードでオープン
    std::ofstream ofs(session_csv_path_, std::ios::binary | std::ios::app);
    if(!ofs){
        std::cerr << "File stream is busy.\n";
        return false;
    }
    // ヘッダ構成
    if(write_header){
        ofs << "run_index,seed,run_outcome,simulated_ticks,shoot_pressed,shots_fired,shot_spawn_failures,";
        ofs << "reload_started,reload_completed,confirmed_hits,enemy_hits,enemy_kills,boss_hits,";
        ofs << "ammo_exhaustion_count,ammo_exhausted_ticks,magazine_ammo,reserve_ammo,";
        ofs << "boss_entry_total_ammo,enemy_bullets_canceled,bomb_used\n";
    }
    // stats_の中身を吐き出す
    ofs << stats_ << '\n';
    // バッファリングで書き込み失敗時を考慮する
    ofs.close();    // closeも失敗する可能性を考慮しておく
    return !ofs.fail();
}
} // namespace zimovka
