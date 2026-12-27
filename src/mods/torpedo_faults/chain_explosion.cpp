#include "mods/torpedo_faults/chain_explosion.hpp"

#include <cmath>

namespace ape {
namespace torpedo_faults {

void order_chain(const Settings& settings, const Forced* forced, const Rates& rates, Plan& plan) {
  if (!settings.pistol && !forced) return;
  plan.chain = {with_settings(rates.chain_explosion, settings, &Settings::pistol),
                forced && forced->chain_explosion};
}

std::vector<TraceRow> start_chain(Shot& shot, ShotTable& shots, const PositionOf& position_of) {
  constexpr float kReachM = 100;
  std::vector<TraceRow> rows;
  if (shot.plan.launch != LaunchFault::Premature || !shot.run.fault_begun || shot.run.chain_over)
    return rows;
  // A salvo has one chain at most, whatever explodes early in it later.
  for (Shot& other : shots.all())
    if (other.salvo == shot.salvo) other.run.chain_over = true;
  const std::optional<Point> from = position_of(shot.torpedo);
  if (!shot.plan.chain || !from) return rows;

  for (Shot& other : shots.all()) {
    if (other.salvo != shot.salvo || &other == &shot) continue;
    TraceRow r;
    r.shot = shot.number;
    r.t_s = shot.run.t_s;
    r.kind = "did";
    r.name = kChainName;
    r.detail = text("shot %d", other.number);
    const std::optional<Point> at = position_of(other.torpedo);
    if (!other.run.launched || !at) {
      r.detail += ": still in its tube";
    } else {
      const float away = std::hypot(at->x - from->x, at->z - from->z);
      r.detail += text(", %.0f m away: ", away);
      if (away > kReachM) {
        r.detail += "too far";
      } else if (other.run.stopped) {
        r.detail += "stopped";
      } else if (!other.run.last.armed) {
        r.detail += "not armed";
      } else {
        r.detail += "in reach";
        other.run.near_premature = {shot.number, away, shot.plan.chain->pct,
                                    shot.plan.chain->forced};
      }
    }
    rows.push_back(r);
  }
  return rows;
}

void step_chain(Moment& m) {
  if (!m.run.near_premature) return;
  const NearPremature near_one = *m.run.near_premature;
  m.run.near_premature.reset();
  // It can have hit something or stopped in the same step as it was marked.
  if (!m.now.armed || m.run.stopped) return;
  if (!m.roll(kChainName, near_one.pct, near_one.forced,
              text("shot %d exploded %.0f m away", near_one.shot, near_one.away_m)))
    return;
  m.run.set_off_by = kChainName;
  m.explode();
}

}  // namespace torpedo_faults
}  // namespace ape
