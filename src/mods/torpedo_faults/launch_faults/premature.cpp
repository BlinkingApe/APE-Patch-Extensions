// Premature: the pistol goes off before the torpedo has reached anything.

#include "mods/torpedo_faults/launch_faults/launch_fault.hpp"
#include "mods/torpedo_faults/magnetic_pistol.hpp"

namespace ape {
namespace torpedo_faults {

namespace {

std::optional<Chance> chance(const ShotInputs& in, const Rates& rates) {
  const Column column = column_of(in);
  if (column == Column::Homing) return Chance{rates.premature_homing, ""};
  if (!is_g7a(in.type) && !is_g7e(in.type)) return std::nullopt;
  if (!in.magnetic || withdrawn(in)) return Chance{0, ""};
  if (column == Column::Early) return Chance{rates.premature_early, ""};
  if (is_g7a(in.type)) return Chance{rates.premature_late_g7a, ""};
  if (rough(in) && !from(in.date, 1943, 8, 1))
    return Chance{rates.premature_late_g7e_rough,
                  text("rough weather %g%%", rates.premature_late_g7e_rough)};
  return Chance{rates.premature_late_g7e, ""};
}

// Where it explodes: somewhere between arming and shortly before the target.
void settle_where(Moment& m) {
  const float arming = m.now.arming_m, range = m.now.range_m;
  const float target = m.now.to_target_s * m.now.speed_kn * kMetresPerSecondPerKnot;
  const char* const unusable = !m.plan.target_locked ? "no target locked"
                               : target <= 0         ? "time to target unknown"
                               : target > range      ? "target out of range"
                                                     : nullptr;
  const float last = unusable ? 0.6f * range : 0.9f * target;
  const float at = last > arming ? rolled_between(m.plan, "premature run", arming, last) : arming;
  m.run.check.expected.explodes_at_m = at;
  m.did(kPremature.name,
        text("will explode at %.0f m of run (arms after %.0f m, ", at, arming) +
            (unusable ? std::string(unusable) : text("target at %.0f m", target)) + ")");
}

void step(Moment& m) {
  if (m.first) {
    // An impact pistol can't do it, and the player can switch until the launch. A homing
    // torpedo's pistol has no such setting.
    const bool has_setting = is_g7a(m.plan.type) || is_g7e(m.plan.type);
    if (has_setting && !m.now.magnetic) {
      m.run.fault_dropped = true;
      m.did(kPremature.name, "dropped: the pistol is set to impact");
      return;
    }
    // Chosen at a slower speed. A tester's own premature explodes on any date.
    if (has_setting && m.run.magnetic_withdrawn && !m.plan.forced) {
      m.run.fault_dropped = true;
      m.did(kPremature.name, "dropped: the magnetic pistol is withdrawn at this speed");
      return;
    }
    settle_where(m);
    return;
  }
  if (m.run.fault_begun || !m.now.armed || m.now.run_m < *m.run.check.expected.explodes_at_m)
    return;
  m.run.fault_begun = true;
  m.did(kPremature.name, text("explodes at %.0f m of run", m.now.run_m));
  m.explode();
}

}  // namespace

const LaunchFaultRule kPremature = {
    LaunchFault::Premature, "premature", &Settings::pistol, chance, step, {}, true};

}  // namespace torpedo_faults
}  // namespace ape
