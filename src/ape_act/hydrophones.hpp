#ifndef APE_APE_ACT_HYDROPHONES_HPP
#define APE_APE_ACT_HYDROPHONES_HPP

// Real hydrophones' start. The feature itself is in src/ape_act/hydrophones/ (the
// game side) and src/mods/hydrophones/ (the rules), in C files that the separate
// Real Hydrophones mod is built from as well.

#include "core/log.hpp"
#include "mods/hydrophones/settings.hpp"

namespace ape {
namespace hydrophones {

// Checks the game and turns one call, on APE's own thread. Every other hook goes
// in at the first mission, on the game's thread. Call it before torpedo faults
// starts, and only once. When it refuses, nothing in the game has changed, the log
// says why, and the other features aren't affected.
void start(Logger& log, const Settings& settings);

}  // namespace hydrophones
}  // namespace ape

#endif  // APE_APE_ACT_HYDROPHONES_HPP
