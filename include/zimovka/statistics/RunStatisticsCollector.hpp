#ifndef ZIMOVKA_STATISTICSCOLLECTOR_HPP_
#define ZIMOVKA_STATISTICSCOLLECTOR_HPP_

#include <cstdint>
#include <string>
#include <string_view>

#include "zimovka/app/RunOutcome.hpp"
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
    // CSV出力先を定数で持つ
    static constexpr std::string_view PARENT_CSV_PATH = "./docs/gameplay_stats/";
    static constexpr std::string_view BASE_CSV_NAME   = "session";
    // セッションCSVパス(Application::Run()開始時に1回生成し全Runで共有)
    std::string session_csv_path_ = "";
    // データ記録用構造体
    RunStatistics stats_{};
    // 弾薬が枯渇した状態を記録する
    bool was_ammo_exhausted_ = false;
    // セッション内のRun番号(Reset()でリセットされない)
    std::uint64_t run_index_ = 0;

public:
    // セッション開始時に1回呼ぶ(2回目以降は何もしない)
    // StartNewRun()から明示的に呼び，Reset()とは分離する
    void MakeCsvPath();
    // Run開始時に呼ぶ(run_index_カウンタは維持)
    void Reset() noexcept;
    // Run終了時に呼ぶ(run_index_を確定してインクリメント)
    // AppendRunToCsv()の前に必ず呼ぶこと
    void Finish(RunOutcome outcome) noexcept;
    // Tickごとの監視用関数
    void ObserveTick(
        const InputState& input,
        const GameplayTickEvents& events,
        const UpdatePipeline& gameplay
    ) noexcept;
    // Run終了後にセッションCSVへ1行追記する
    bool AppendRunToCsv();
    // getter
    [[nodiscard]]
    const RunStatistics& GetStatistics() const noexcept{
        return stats_;
    }
};
} // namespace zimovka

#endif  // ZIMOVKA_STATISTICSCOLLECTOR_HPP_
