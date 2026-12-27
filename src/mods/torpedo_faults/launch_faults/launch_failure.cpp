// Failure to launch: the order is refused without a word, and that torpedo can't be
// fired for a while. tube_blocks.hpp keeps count of the while.

#include "mods/torpedo_faults/launch_faults/launch_fault.hpp"

namespace ape {
namespace torpedo_faults {

namespace {

std::optional<Chance> chance(const ShotInputs& in, const Rates& rates) {
  return chance_by_column(in, rates.launch_failure_early, rates.launch_failure_middle,
                          rates.launch_failure_late, rates.launch_failure_homing,
                          rates.launch_failure_t4);
}

void step(Moment&) {}  // it never runs

}  // namespace

const LaunchFaultRule kLaunchFailure = {
    LaunchFault::LaunchFailure, "launch_failure", &Settings::propulsion, chance, step, {}};

}  // namespace torpedo_faults
}  // namespace ape
