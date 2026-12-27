#ifndef APE_MODS_TORPEDO_FAULTS_WAKE_HPP
#define APE_MODS_TORPEDO_FAULTS_WAKE_HPP

// A homing torpedo's pistol can go off in the wake of a ship. The wake is taken to be a
// straight strip behind the stern. Private to the rules, but for needs_ships().

#include "mods/torpedo_faults/launch_faults/launch_fault.hpp"

namespace ape {
namespace torpedo_faults {

constexpr char kWakeName[] = "wake_explosion";

void order_wake(const Settings& settings, const ShotInputs& in, const Forced* forced,
                const Rates& rates, Plan& plan);
// Whether the next step() needs the ships near the torpedo: finding them takes the game's
// side some work.
bool needs_ships(const Plan& plan, const RunState& run);
// Every step, unless the torpedo is exploding already.
void step_wake(Moment& m);

}  // namespace torpedo_faults
}  // namespace ape

#endif  // APE_MODS_TORPEDO_FAULTS_WAKE_HPP
