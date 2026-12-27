#include "mods/torpedo_faults/end_of_run.hpp"

#include <algorithm>

#include "mods/torpedo_faults/magnetic_pistol.hpp"

namespace ape {
namespace torpedo_faults {

void order_end_of_run(const Settings& settings, const ShotInputs& in, const Forced* forced,
                      const Rates& rates, Plan& plan) {
  if (!settings.pistol && !forced) return;
  const bool homing = column_of(in) == Column::Homing;
  const auto pct = [&](double chance) { return with_settings(chance, settings, &Settings::pistol); };
  plan.end_of_run = {pct(homing ? rates.end_of_run_homing : rates.end_of_run_magnetic),
                     pct(homing ? rates.end_of_run_homing : rates.end_of_run_impact),
                     forced && forced->end_of_run};
}

void step_end_of_run(Moment& m, float dt_s) {
  if (m.first) m.run.full_range_m = m.now.range_m;
  if (!m.plan.end_of_run || m.run.end_of_run) return;
  // Once its range is up a torpedo has no pistol. So this has to come before that, and
  // the next step can be a longer one than this.
  constexpr float kLongestStep = 0.05f;
  const float step_m =
      m.now.speed_kn * kMetresPerSecondPerKnot * (std::max)(dt_s, kLongestStep);
  if (m.now.run_m + 2 * step_m < m.now.range_m) return;
  m.run.end_of_run = true;
  // One that stops early or never got going hasn't reached its range.
  const bool cut_short = m.now.range_m < m.run.full_range_m;
  if (cut_short || !m.now.armed || m.run.dud) return;
  const bool magnetic = counts_as_magnetic(m.plan, m.run);
  std::string where = text("at %.0f m of run", m.now.run_m);
  // A homing torpedo's chance doesn't depend on it.
  if (m.plan.type != TorpedoType::T5 && m.plan.type != TorpedoType::T11)
    where += magnetic ? ", counts as magnetic" : ", counts as impact";
  if (!m.roll(kEndOfRunName,
              magnetic ? m.plan.end_of_run->magnetic_pct : m.plan.end_of_run->impact_pct,
              m.plan.end_of_run->forced, where))
    return;
  m.run.set_off_by = kEndOfRunName;
  m.explode();
}

}  // namespace torpedo_faults
}  // namespace ape
