#include "mods/torpedo_faults/wake.hpp"

#include <algorithm>
#include <cmath>

namespace ape {
namespace torpedo_faults {

namespace {

constexpr float kWakeLength = 150, kWakeWidth = 30;
constexpr float kSlowestWithWake = 4;  // knots

// Under time compression the game moves ships in long steps, and torpedoes in many short
// ones in between. So a speed is measured only from one move of the ship to another.
void look_at(ShipTrack& t, double x, double z, double now_s) {
  constexpr double kStandsStill = 30;  // seconds
  // The ship's long steps last up to 1 s, but not all the same, and it isn't known whether a
  // move belongs to the time before it or after it. Over this many seconds that is at most a
  // tenth.
  constexpr double kMeasureFor = 10;
  const bool moved = x != t.x || z != t.z;
  t.x = x;
  t.z = z;
  const double took = now_s - t.from_s;
  if (!moved) {
    if (took > kStandsStill) t.speed_ms = 0;
    return;
  }
  if (t.measuring && took < kMeasureFor) return;
  if (t.measuring) t.speed_ms = std::hypot(x - t.from_x, z - t.from_z) / took;
  t.measuring = true;
  t.from_x = x;
  t.from_z = z;
  t.from_s = now_s;
}

void look_at_ships(Moment& m) {
  std::vector<ShipTrack> seen;  // a ship that is gone isn't kept: its id can come back
  for (const Ship& ship : m.now.ships) {
    const double x = m.now.origin_x_m + ship.centre.x, z = m.now.origin_z_m + ship.centre.z;
    const auto known = std::find_if(m.run.tracks.begin(), m.run.tracks.end(),
                                    [&](const ShipTrack& t) { return t.id == ship.id; });
    ShipTrack t;
    if (known != m.run.tracks.end()) {
      t = *known;
      look_at(t, x, z, m.run.t_s);
    } else {
      t.id = ship.id;
      t.x = x;
      t.z = z;
    }
    seen.push_back(t);
  }
  m.run.tracks.swap(seen);
}

// How far behind the stern a point is, if it is in the strip.
std::optional<float> behind_in_wake(Point p, const Ship& ship) {
  const float x = p.x - ship.centre.x, z = p.z - ship.centre.z;
  const float behind = -(x * ship.ahead.x + z * ship.ahead.z) - ship.length_m / 2;
  const float aside = std::fabs(x * ship.ahead.z - z * ship.ahead.x);
  if (behind < 0 || behind > kWakeLength || aside > kWakeWidth / 2) return std::nullopt;
  return behind;
}

}  // namespace

void order_wake(const Settings& settings, const ShotInputs& in, const Forced* forced,
                const Rates& rates, Plan& plan) {
  const bool wanted = forced && forced->wake_explosion;
  if (column_of(in) != Column::Homing) {
    if (wanted) plan.not_possible.push_back(kWakeName);
    return;
  }
  if (!settings.pistol && !forced) return;
  plan.wake = {with_settings(rates.wake_explosion, settings, &Settings::pistol), wanted};
}

bool needs_ships(const Plan& plan, const RunState& run) {
  return plan.wake && !run.wake_entered && !run.stopped;
}

void step_wake(Moment& m) {
  if (!needs_ships(m.plan, m.run)) return;
  look_at_ships(m);
  if (!m.now.armed) return;
  for (std::size_t i = 0; i < m.now.ships.size(); ++i) {
    const Ship& ship = m.now.ships[i];
    const double speed_kn = m.run.tracks[i].speed_ms / kMetresPerSecondPerKnot;
    if (ship.own_boat || speed_kn < kSlowestWithWake) continue;
    const std::optional<float> behind = behind_in_wake(m.now.at, ship);
    if (!behind) continue;
    m.run.wake_entered = true;
    if (!m.roll(kWakeName, m.plan.wake->pct, m.plan.wake->forced,
                text("%.0f m behind a ship making %.1f kn, at %.0f m of run", *behind, speed_kn,
                     m.now.run_m)))
      return;
    m.run.set_off_by = kWakeName;
    m.explode();
    return;
  }
}

}  // namespace torpedo_faults
}  // namespace ape
