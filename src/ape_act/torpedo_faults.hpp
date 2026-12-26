#ifndef APE_APE_ACT_TORPEDO_FAULTS_HPP
#define APE_APE_ACT_TORPEDO_FAULTS_HPP

// Torpedo faults' start point in ape.act (.scratch/torpedo-faults/PRD.md).

#include "core/log.hpp"

namespace ape {
namespace torpedo_faults {

// Runs torpedo faults on a thread of its own, started only when the feature is
// on, so it may wait and block. Returning early is how it refuses to start; it
// logs why, and depth stress isn't affected.
void run(Logger& log);

}  // namespace torpedo_faults
}  // namespace ape

#endif  // APE_APE_ACT_TORPEDO_FAULTS_HPP
