#ifndef ZIMOVKA_STATISTICSCOLLECTOR_HPP_
#define ZIMOVKA_STATISTICSCOLLECTOR_HPP_

#include <string>

#include "zimovka/engine/update/UpdatePipeline.hpp"
#include "zimovka/events/GameplayTickEvents.hpp"
#include "zimovka/input/InputState.hpp"
#include "zimovka/statistics/RunStatistics.hpp"

namespace zimovka{
/**
 * @brief プレイヤーの行動に関する統計情報を収集するクラス
 * 
 * 観測のみでありゲームの状態は変化しない
 */
class RunStatisticsCollector{
private:
    RunStatistics stats_{};
    // 弾薬が枯渇した状態を記録する
    bool was_ammo_exhausted_ = false;

public:
    // リセット処理
    void Reset() noexcept;
    // Tickごとの監視用関数
    void ObserveTick(
        const InputState& input, 
        const GameplayTickEvents& events, 
        const UpdatePipeline& gameplay
    ) noexcept;
    // Run終了時にcsvで出力する
    bool OutputStatsCsv(const std::string& csv_path_str);
    // getter
    [[nodiscard]]
    const RunStatistics& GetStatistics() const noexcept{
        return stats_;
    }
};
} // namespace zimovka

#endif  // ZIMOVKA_STATISTICSCOLLECTOR_HPP_
