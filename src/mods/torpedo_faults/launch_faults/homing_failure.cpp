// Homing failure, for the T IV, T V and T XI: the wrong depth from the start, or the wrong
// course from where homing begins. One that homes on the boat that fired it keeps its
// depth, so diving deep escapes it.

#include "mods/torpedo_faults/launch_faults/movements.hpp"

namespace ape {
namespace torpedo_faults {

namespace {

std::optional<Chance> chance(const ShotInputs& in, const Rates& rates) {
  switch (column_of(in)) {
    case Column::Homing: return Chance{rates.homing_failure_homing, ""};
    case Column::T4: return Chance{rates.homing_failure_t4, ""};
    default: return std::nullopt;
  }
}

enum { kDepth, kCircle, kVeer, kOwnBoat };
constexpr Forms kForms = {{{"depth", 3}, {"circle", 1}, {"veer", 1}, {"own_boat", 1}}};

void go_wrong_depth(Moment& m) {
  constexpr float kShallowest = 1;
  float by = rolled_between(m.plan, "homing_failure depth", 2, 4);
  const bool up = roll_pct(m.plan.seed, m.plan.shot, "homing_failure up") < 50;
  if (up && m.run.steers_to_m - by >= kShallowest) by = -by;
  m.go_deeper(by);
  m.did(kHomingFailure.name, text("%.1f m %s: steers to %.1f m", by < 0 ? -by : by,
                                  by < 0 ? "shallower" : "deeper", m.run.steers_to_m));
}

void aim_at_own_boat(Moment& m) {
  constexpr double kEveryS = 2;  // as often as the game's homing
  if (!m.now.own_boat || m.run.t_s < m.run.aims_again_s) return;
  m.run.aims_again_s = m.run.t_s + kEveryS;
  aim_at(m, *m.now.own_boat);
}

// Every form here has to set a course at once, which stops the game's homing.
void begin_wrong_course(Moment& m) {
  const int side = rolled_side(m.plan, "homing_failure side");
  if (m.plan.form == kCircle) {
    const float radius =
        rolled_between(m.plan, "homing_failure radius", kCircleMinM, kCircleMaxM);
    circle(m, side, radius);
    m.did(kHomingFailure.name, text("to %s, radius %.0f m, from %.0f m of run", side_name(side),
                                    radius, m.now.run_m));
  } else if (m.plan.form == kVeer) {
    const float angle = rolled_between(m.plan, "homing_failure angle", 10, 60);
    turn_by(m, side * angle);
    m.did(kHomingFailure.name,
          text("%.0f degrees to %s, at %.0f m of run", angle, side_name(side), m.now.run_m));
  } else {
    if (m.now.own_boat)
      aim_at_own_boat(m);
    else
      turn_by(m, 0);
    m.did(kHomingFailure.name, text("homes on the own boat, from %.0f m of run", m.now.run_m));
  }
}

void step(Moment& m) {
  constexpr float kHomingFromM = 400;  // where the game's homing begins
  if (m.plan.form == kDepth) {
    if (!m.first) return;
    m.run.fault_begun = true;
    go_wrong_depth(m);
  } else if (!m.run.fault_begun) {
    if (m.now.run_m < kHomingFromM) return;
    m.run.fault_begun = true;
    begin_wrong_course(m);
  } else if (m.plan.form == kOwnBoat) {
    aim_at_own_boat(m);
  }
}

}  // namespace

const LaunchFaultRule kHomingFailure = {
    LaunchFault::HomingFailure, "homing_failure", &Settings::course, chance, step, kForms,
    true};

}  // namespace torpedo_faults
}  // namespace ape
