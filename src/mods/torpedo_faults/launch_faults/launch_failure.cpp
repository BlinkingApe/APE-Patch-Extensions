// Failure to launch: the order is refused without a word, and that torpedo can't be
// fired for a while. tube_blocks.hpp keeps count of the while.

#include "mods/torpedo_faults/launch_faults/launch_fault.hpp"

namespace ape {
namespace torpedo_faults {

namespace {

std::optional<Chance> chance(const ShotInputs& in, const Rates& rates) {
  switch (column_of(in)) {
    case Column::Early: return Chance{rates.launch_failure_early, ""};
    case Column::Late: return Chance{rates.launch_failure_late, ""};
    case Column::Homing: return Chance{rates.launch_failure_homing, ""};
    case Column::T4: return Chance{rates.launch_failure_t4, ""};
  }
  return std::nullopt;
}

void step(Moment&) {}  // it never runs

}  // namespace

const LaunchFaultRule kLaunchFailure = {
    LaunchFault::LaunchFailure, "launch_failure", &Settings::propulsion, chance, step, {}};

}  // namespace torpedo_faults
}  // namespace ape
