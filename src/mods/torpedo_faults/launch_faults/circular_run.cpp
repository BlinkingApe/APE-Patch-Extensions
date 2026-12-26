// Circular run: the rudder jams, and the torpedo circles until its range is out. One
// that starts at once comes back to the boat that fired it.

#include "mods/torpedo_faults/launch_faults/movements.hpp"

namespace ape {
namespace torpedo_faults {

namespace {

std::optional<Chance> chance(const ShotInputs& in, const Rates& rates) {
  switch (column_of(in)) {
    case Column::Early: return Chance{rates.circular_run_early, ""};
    case Column::Late: return Chance{rates.circular_run_late, ""};
    default: return std::nullopt;
  }
}

enum { kAtOnce, kLater };
constexpr Forms kForms = {{{"at_once", 1}, {"later", 1}}};

void step(Moment& m) {
  if (m.run.fault_begun) return;
  const float from =
      m.plan.form == kAtOnce ? 10 : rolled_between(m.plan, "circular_run start", 50, 500);
  if (m.now.run_m < from) return;
  m.run.fault_begun = true;
  const int side = rolled_side(m.plan, "circular_run side");
  const float radius = rolled_between(m.plan, "circular_run radius", kCircleMinM, kCircleMaxM);
  circle(m, side, radius);
  m.did(kCircularRun.name,
        text("to %s, radius %.0f m, from %.0f m of run", side_name(side), radius, m.now.run_m));
}

}  // namespace

const LaunchFaultRule kCircularRun = {
    LaunchFault::CircularRun, "circular_run", &Settings::course, chance, step, kForms, true};

}  // namespace torpedo_faults
}  // namespace ape
