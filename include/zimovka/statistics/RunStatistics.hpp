#ifndef ZIMOVKA_STATISTICS_RUNSTATISTICS_HPP_
#define ZIMOVKA_STATISTICS_RUNSTATISTICS_HPP_

#include <cstdint>

namespace zimovka{
/**
 * @brief プレイヤーの行動に関する統計情報を収集するためのデータ構造
 * 
 */
struct RunStatistics{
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
} // namespace zimovka

#endif  // ZIMOVKA_STATISTICS_RUNSTATISTICS_HPP_
