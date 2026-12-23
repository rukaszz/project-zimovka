#ifndef ZIMOVKA_APP_RUNOUTCOME_HPP_
#define ZIMOVKA_APP_RUNOUTCOME_HPP_

#include <cstdint>

namespace zimovka{
/**
 * @brief Application::Run()の終了理由を区別するためのenum
 * 
 */
enum class RunOutcome : std::uint8_t{
    Cleared, 
    Gameover, 
    Aborted, 
};
}   // namespace zimovka

#endif  // ZIMOVKA_APP_RUNOUTCOME_HPP_
