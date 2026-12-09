#ifndef ZIMOVKA_STAGES_STAGECONFIG_HPP_
#define ZIMOVKA_STAGES_STAGECONFIG_HPP_

#include <cstdint>
#include <span>

#include "zimovka/events/EnemySpawnEvent.hpp"

namespace zimovka{

/**
 * @brief ステージ動作のパラメータセット
 *
 * UpdatePipeline::StartRun()に渡す想定
 * ボス出現タイミング・クリア演出・敵スポーンイベント列をステージ毎に変えるために使用
 * spawn_eventsはStartRun()内でEnemySpawnerへディープコピーされるため,
 * 呼び出し後に元の配列が破棄されてもダングリングは発生しない
 */
struct StageConfig{
    std::uint64_t boss_spawn_tick = 0;              // 0は許容する(検証などで利用するため)
    std::uint64_t stage_clear_duration_ticks = 0;   // 0は例外で検出される
    std::span<const EnemySpawnEvent> spawn_events{};
};

}   // namespace zimovka

#endif  // ZIMOVKA_STAGES_STAGECONFIG_HPP_
