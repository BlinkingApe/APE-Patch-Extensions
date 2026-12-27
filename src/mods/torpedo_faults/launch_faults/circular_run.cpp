// Circular run: the rudder jams, and the torpedo circles until its range is out. One
// that starts at once comes back to the boat that fired it.

#include "mods/torpedo_faults/launch_faults/movements.hpp"

namespace ape {
namespace torpedo_faults {

namespace {

std::optional<Chance> chance(const ShotInputs& in, const Rates& rates) {
  return chance_by_column(in, rates.circular_run_early, rates.circular_run_middle,
                          rates.circular_run_late, {}, {});
}

enum { kAtOnce, kLater };
constexpr Forms kForms = {{{"at_once", 1}, {"later", 1}}};

void step(Moment& m) {
  if (m.run.fault_begun) return;
  const float from =
      m.plan.form == kAtOnce ? 10 : rolled_between(m.plan, "circular_run start", 50, 500);
  if (m.now.run_m < from) return;
  m.run.fault_begun = true;
  const std::string how = rolled_circle(m, kCircularRun.name);
  m.did(kCircularRun.name, how + text(", from %.0f m of run", m.now.run_m));
}

}  // namespace

const LaunchFaultRule kCircularRun = {
    LaunchFault::CircularRun, "circular_run", &Settings::course, chance, step, kForms, true};

}  // namespace torpedo_faults
}  // namespace ape
