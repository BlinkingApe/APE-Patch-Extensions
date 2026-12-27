// Stops early: a T VII whose motor gives out before its range is up. It sinks, and
// nothing explodes.

#include "mods/torpedo_faults/launch_faults/launch_fault.hpp"

namespace ape {
namespace torpedo_faults {

namespace {

std::optional<Chance> chance(const ShotInputs& in, const Rates& rates) {
  if (in.type != TorpedoType::T7) return std::nullopt;
  return Chance{rates.stops_early_t7, ""};
}

void step(Moment& m) {
  if (!m.first) {
    // Until these last metres it is a sound torpedo, and can still hit something.
    constexpr float kLastMetres = 5;
    if (m.now.run_m + kLastMetres >= m.run.check.expected.range_m) m.run.fault_begun = true;
    return;
  }
  const float range_m = m.now.range_m * rolled_between(m.plan, "stops_early part", 0.2f, 0.9f);
  // The game stops the motor there.
  m.write(Field::RangeM, range_m);
  m.run.check.expected.range_m = range_m;
  m.did(kStopsEarly.name, text("range cut from %.0f to %.0f m", m.now.range_m, range_m));
}

}  // namespace

const LaunchFaultRule kStopsEarly = {
    LaunchFault::StopsEarly, "stops_early", &Settings::propulsion, chance, step, {},
    true};

}  // namespace torpedo_faults
}  // namespace ape
