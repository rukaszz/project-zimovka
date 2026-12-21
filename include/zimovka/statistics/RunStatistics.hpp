#ifndef ZIMOVKA_STATISTICS_RUNSTATISTICS_HPP_
#define ZIMOVKA_STATISTICS_RUNSTATISTICS_HPP_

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
    // 弾薬の状態
    // 枯渇
    std::uint64_t ammo_exhaustion_count = 0;
    std::uint64_t ammo_exhausted_ticks  = 0;
    // 現在の弾薬
    std::uint64_t magazine_ammo         = 0;
    std::uint64_t reserve_ammo          = 0;
};
// csv出力用<<演算子オーバーロード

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
              << static_cast<unsigned>(stats.run_outcome) << ","
              << stats.simulated_ticks << ","
              << stats.shoot_pressed << ","
              << stats.shots_fired << ","
              << stats.shot_spawn_failures << ","
              << stats.reload_started << ","
              << stats.reload_completed << ","
              << stats.confirmed_hits << ","
              << stats.ammo_exhaustion_count << ","
              << stats.ammo_exhausted_ticks << ","
              << stats.magazine_ammo << ","
              << stats.reserve_ammo;
}
} // namespace zimovka

#endif  // ZIMOVKA_STATISTICS_RUNSTATISTICS_HPP_
