// Runs far too deep: 1 to 3 m deeper than it would, for the whole run.

#include "mods/torpedo_faults/launch_faults/launch_fault.hpp"

namespace ape {
namespace torpedo_faults {

namespace {

std::optional<Chance> chance(const ShotInputs& in, const Rates& rates) {
  return chance_by_column(
      in, 0.0, from(in.date, 1942, 2, 1) ? rates.too_deep_late_1942 : rates.too_deep_late, {}, {});
}

void step(Moment& m) {
  if (!m.first) return;
  const float by = m.go_deeper(rolled_between(m.plan, "too_deep by", 1, 3));
  m.did(kTooDeep.name, text("%.1f m deeper: steers to %.1f m", by, m.run.steers_to_m));
}

}  // namespace

const LaunchFaultRule kTooDeep = {
    LaunchFault::TooDeep, "too_deep", &Settings::depth, chance, step, {}};

}  // namespace torpedo_faults
}  // namespace ape
