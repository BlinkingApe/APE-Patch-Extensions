// Turns back and veers off course: one wrong turn on the way, then straight on.

#include "mods/torpedo_faults/launch_faults/movements.hpp"

namespace ape {
namespace torpedo_faults {

namespace {

std::optional<Chance> turns_back_chance(const ShotInputs& in, const Rates& rates) {
  switch (column_of(in)) {
    case Column::Early: return Chance{rates.turns_back_early, ""};
    case Column::Late: return Chance{rates.turns_back_late, ""};
    default: return std::nullopt;
  }
}

std::optional<Chance> veers_off_chance(const ShotInputs& in, const Rates& rates) {
  switch (column_of(in)) {
    case Column::Early: return Chance{rates.veers_off_early, ""};
    case Column::Late: return Chance{rates.veers_off_late, ""};
    default: return std::nullopt;
  }
}

void turn_once(Moment& m, const char* name, float least_deg, float most_deg) {
  if (m.run.fault_begun) return;
  const std::string of = name;
  if (m.now.run_m < rolled_between(m.plan, (of + " start").c_str(), 100, 1500)) return;
  m.run.fault_begun = true;
  const int side = rolled_side(m.plan, (of + " side").c_str());
  const float angle = rolled_between(m.plan, (of + " angle").c_str(), least_deg, most_deg);
  turn_by(m, side * angle);
  m.did(name, text("%.0f degrees to %s, at %.0f m of run", angle, side_name(side), m.now.run_m));
}

void turns_back(Moment& m) { turn_once(m, kTurnsBack.name, 120, 200); }
void veers_off(Moment& m) { turn_once(m, kVeersOff.name, 10, 60); }

}  // namespace

const LaunchFaultRule kTurnsBack = {
    LaunchFault::TurnsBack, "turns_back", &Settings::course, turns_back_chance, turns_back, {},
    true};
const LaunchFaultRule kVeersOff = {
    LaunchFault::VeersOff, "veers_off", &Settings::course, veers_off_chance, veers_off, {},
    true};

}  // namespace torpedo_faults
}  // namespace ape
