#ifndef APE_MODS_TORPEDO_FAULTS_MAGNETIC_PISTOL_HPP
#define APE_MODS_TORPEDO_FAULTS_MAGNETIC_PISTOL_HPP

// What becomes of a torpedo's magnetic pistol: withdrawn on some dates, and at times
// deaf to a ship above it. Private to the rules. Exploding early is a Launch Fault, in launch_faults/premature.cpp.

#include "mods/torpedo_faults/launch_faults/launch_fault.hpp"

namespace ape {
namespace torpedo_faults {

// Whether the navy had forbidden the magnetic pistol of this type, at this speed, on
// this date.
bool withdrawn(const ShotInputs& in);

constexpr char kNoKeelName[] = "no_keel_explosion";

void order_magnetic_pistol(const Settings& settings, const ShotInputs& in, const Forced* forced,
                           const Rates& rates, Plan& plan);
// At the first step, before the Launch Fault's own: either way it is switched off, and
// the torpedo still explodes on contact.
void start_magnetic_pistol(Moment& m);

// Whether a running torpedo counts as magnetic: it was launched set to that, the pistol
// isn't withdrawn, and it isn't a T IV, which explodes only on contact. One without its
// keel explosion still counts.
bool counts_as_magnetic(const Plan& plan, const RunState& run);

}  // namespace torpedo_faults
}  // namespace ape

#endif  // APE_MODS_TORPEDO_FAULTS_MAGNETIC_PISTOL_HPP
