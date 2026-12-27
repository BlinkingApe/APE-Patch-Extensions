#ifndef APE_MODS_TORPEDO_FAULTS_END_OF_RUN_HPP
#define APE_MODS_TORPEDO_FAULTS_END_OF_RUN_HPP

// Exploding at the end of the run: a torpedo that has missed goes off when its range is
// up. Private to the rules.

#include "mods/torpedo_faults/launch_faults/launch_fault.hpp"

namespace ape {
namespace torpedo_faults {

constexpr char kEndOfRunName[] = "end_of_run";

void order_end_of_run(const Settings& settings, const ShotInputs& in, const Forced* forced,
                      const Rates& rates, Plan& plan);
// Every step, the first included, unless the torpedo is exploding already.
void step_end_of_run(Moment& m, float dt_s);

}  // namespace torpedo_faults
}  // namespace ape

#endif  // APE_MODS_TORPEDO_FAULTS_END_OF_RUN_HPP
