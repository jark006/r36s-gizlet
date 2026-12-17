#include "gizlet/game_loop.hpp"

namespace gizlet {

GameLoop::GameLoop(const RunOptions &options, Display &display)
    : options_(options), display_(display)
{
}

} // namespace gizlet
