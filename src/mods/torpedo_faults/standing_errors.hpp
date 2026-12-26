#ifndef APE_MODS_TORPEDO_FAULTS_STANDING_ERRORS_HPP
#define APE_MODS_TORPEDO_FAULTS_STANDING_ERRORS_HPP

// Standing Errors: every torpedo they apply to has them, in some measure. Private to
// the rules.
//
// Each has two parts: at the order it rolls its size into the plan and adds its line
// to plan.standing, and in the steps it changes the torpedo.

#include "mods/torpedo_faults/launch_faults/launch_fault.hpp"

namespace ape {
namespace torpedo_faults {

// How far off its set depth a torpedo runs. Comes after the Launch Fault: a surface
// runner has no use for it.
void order_depth_error(const Settings& settings, const ShotInputs& in, Plan& plan);
// At the first step, before the Launch Fault's own.
void start_depth_error(Moment& m);

}  // namespace torpedo_faults
}  // namespace ape

#endif  // APE_MODS_TORPEDO_FAULTS_STANDING_ERRORS_HPP
