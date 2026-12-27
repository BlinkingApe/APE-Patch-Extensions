#include "mods/torpedo_faults/magnetic_pistol.hpp"

namespace ape {
namespace torpedo_faults {

bool withdrawn(const ShotInputs& in) {
  const Date& d = in.date;
  const bool until_november = !from(d, 1939, 11, 8);
  const bool since_june = from(d, 1940, 6, 1);
  if (is_g7a(in.type)) {
    const bool between = !until_november && !since_june;
    return (from(d, 1939, 10, 2) && until_november) || (between && g7a_fast(in)) ||
           (since_june && !from(d, 1943, 8, 1));
  }
  if (is_g7e(in.type))
    return (from(d, 1939, 10, 18) && until_november) || (since_june && !from(d, 1942, 12, 1));
  return false;
}

void order_magnetic_pistol(const Settings& settings, const ShotInputs& in, const Forced* forced,
                           const Rates& rates, Plan& plan) {
  // A date, not a chance: the player's rate has no say in it.
  plan.magnetic_withdrawn = settings.pistol && withdrawn(in);

  if (!is_g7a(in.type) && !is_g7e(in.type)) {
    if (forced && forced->no_keel_explosion) plan.not_possible.push_back(kNoKeelName);
    return;
  }
  // The middle period needs no rate of its own: the pistol is withdrawn all through it.
  plan.keel_pct = with_settings(column_of(in) == Column::Early ? rates.no_keel_explosion_early
                                                               : rates.no_keel_explosion_late,
                                settings, &Settings::pistol);
  plan.keel_rolled = roll_pct(plan.seed, plan.shot, kNoKeelName);
  plan.no_keel_explosion =
      forced ? forced->no_keel_explosion : plan.keel_rolled < *plan.keel_pct;
}

void start_magnetic_pistol(Moment& m) {
  m.run.set_to_magnetic = m.now.magnetic;
  if (!m.now.magnetic || !(m.run.magnetic_withdrawn || m.plan.no_keel_explosion)) return;
  m.write(Field::Magnetic, 0);
  m.run.check.expected.impact_only = true;
  if (m.run.magnetic_withdrawn)
    m.did("magnetic_pistol", "withdrawn: explodes only on contact");
  else
    m.did(kNoKeelName, "magnetic part off: explodes only on contact");
}

bool counts_as_magnetic(const Plan& plan, const RunState& run) {
  return run.set_to_magnetic && !run.magnetic_withdrawn && plan.type != TorpedoType::T4;
}

}  // namespace torpedo_faults
}  // namespace ape
