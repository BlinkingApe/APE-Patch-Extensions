#ifndef APE_APE_ACT_TORPEDO_FAULTS_HPP
#define APE_APE_ACT_TORPEDO_FAULTS_HPP

// Torpedo faults' game side (.scratch/torpedo-faults/PRD.md): the byte checks, the
// hooks, and reading and writing the game's memory. It holds no rules; those are in
// src/mods/torpedo_faults/.

#include "core/log.hpp"

namespace ape {
namespace torpedo_faults {

// Checks the game and puts the hooks in, on a thread of its own, started only when
// the feature is on; it may wait and block. Returning early is how it refuses to
// start: then nothing in the game has changed, the log says why, and depth stress
// isn't affected.
void run(Logger& log);

}  // namespace torpedo_faults
}  // namespace ape

#endif  // APE_APE_ACT_TORPEDO_FAULTS_HPP
