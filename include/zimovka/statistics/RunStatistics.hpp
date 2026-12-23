#ifndef ZIMOVKA_STATISTICS_RUNSTATISTICS_HPP_
#define ZIMOVKA_STATISTICS_RUNSTATISTICS_HPP_

#include <cstddef>
#include <cstdint>
#include <ostream>

namespace zimovka{
/**
 * @brief プレイヤーの行動に関する統計情報を収集するためのデータ構造
 * 
 */
struct RunStatistics{
    // Runセッション
    std::uint64_t run_index_            = 0;
    // ランダムシード
    std::uint32_t seed                  = 0;
    // 終了理由 (RunOutcome: 0=Cleared, 1=Gameover, 2=Aborted)
    std::uint8_t  run_outcome           = 0;
    // プレイ時間
    std::uint64_t simulated_ticks       = 0;
    // 射撃
    std::uint64_t shoot_pressed         = 0;
    std::uint64_t shots_fired           = 0;
    std::uint64_t shot_spawn_failures   = 0;
    // リロード
    std::uint64_t reload_started        = 0;
    std::uint64_t reload_completed      = 0;
    // 生存
    std::uint64_t confirmed_hits        = 0;
    // 敵撃破関係
    std::size_t enemy_hits              = 0;
    std::size_t enemy_kills             = 0;
    std::size_t boss_hits               = 0;
    // Playerの弾薬の状態
    // 枯渇
    std::uint64_t ammo_exhaustion_count = 0;
    std::uint64_t ammo_exhausted_ticks  = 0;
    // 現在の弾薬
    std::uint64_t magazine_ammo         = 0;
    std::uint64_t reserve_ammo          = 0;
    // ボス戦突入時の弾薬数
    std::uint32_t boss_entry_total_ammo = 0;
    // 敵の弾薬の相殺
    std::size_t enemy_bullets_canceled  = 0;
    // ボム発動回数
    std::size_t bomb_used               = 0;
};

/**
 * @brief 左辺がostreamなのでメンバとして定義できない
 * 同ファイル上に定義してADLに発見させる
 * 
 * @param os 
 * @param stats 
 * @return std::ostream& 
 */
inline std::ostream& operator<<(std::ostream& os, const RunStatistics& stats){
    return os << stats.run_index_ << ","
              << stats.seed << ","
              << static_cast<unsigned>(stats.run_outcome) << ","
              << stats.simulated_ticks << ","
              << stats.shoot_pressed << ","
              << stats.shots_fired << ","
              << stats.shot_spawn_failures << ","
              << stats.reload_started << ","
              << stats.reload_completed << ","
              << stats.confirmed_hits << ","
              << stats.enemy_hits << ","
              << stats.enemy_kills << ","
              << stats.boss_hits  << ","
              << stats.ammo_exhaustion_count << ","
              << stats.ammo_exhausted_ticks << ","
              << stats.magazine_ammo << ","
              << stats.reserve_ammo << ","
              << stats.boss_entry_total_ammo << ","
              << stats.enemy_bullets_canceled << ","
              << stats.bomb_used;              
}
} // namespace zimovka

#endif  // ZIMOVKA_STATISTICS_RUNSTATISTICS_HPP_
