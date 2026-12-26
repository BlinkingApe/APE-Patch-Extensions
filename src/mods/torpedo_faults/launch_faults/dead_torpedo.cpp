// Dead torpedo: it leaves the tube without its motor running, coasts and sinks.

#include "mods/torpedo_faults/launch_faults/launch_fault.hpp"

namespace ape {
namespace torpedo_faults {

namespace {

std::optional<Chance> chance(const ShotInputs& in, const Rates& rates) {
  switch (column_of(in)) {
    case Column::Early: return Chance{rates.dead_torpedo_early, ""};
    case Column::Late: return Chance{rates.dead_torpedo_late, ""};
    case Column::Homing: return Chance{rates.dead_torpedo_homing, ""};
    case Column::T4: return Chance{rates.dead_torpedo_t4, ""};
  }
  return std::nullopt;
}

void step(Moment& m) {
  if (!m.first) return;
  // Out of range from the start: the game stops the motor.
  m.write(Field::RangeM, 0);
  m.run.check.expected.range_m = 0;
  m.did(kDeadTorpedo.name, "range set to 0 m");
}

}  // namespace

const LaunchFaultRule kDeadTorpedo = {
    LaunchFault::DeadTorpedo, "dead_torpedo", &Settings::propulsion, chance, step, {}};

}  // namespace torpedo_faults
}  // namespace ape
