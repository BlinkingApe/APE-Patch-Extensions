// Surface runner: it doesn't hold its depth and comes up. Half run on along the
// surface; the others leap out of the water a few times and then dive away.

#include "mods/torpedo_faults/launch_faults/launch_fault.hpp"

#include <algorithm>

namespace ape {
namespace torpedo_faults {

namespace {

constexpr Forms kForms = {{{"flat", 1}, {"leap", 1}}};
constexpr int kLeap = 1;  // the second of them

// G7a and G7e: more in a northern winter, when set shallow, and in rough weather.
Chance in_weather(const ShotInputs& in, const Rates& rates) {
  constexpr float kRoughWind = 10, kWinterNorthOf = 55;
  constexpr double kMostPct = 12;
  // The game's sums can leave a depth set to 3 m a hair below that.
  constexpr float kHair = 0.001f;
  Chance c = {column_of(in) == Column::Early ? rates.surface_runner_early
                                             : rates.surface_runner_late,
              ""};
  if ((in.date.month == 12 || in.date.month <= 3) && in.latitude_deg > kWinterNorthOf) {
    c.pct = rates.surface_runner_winter;
    c.why = text("winter north of 55 N %g%%", c.pct);
  }
  const bool rough = in.wind_ms > kRoughWind;
  const bool shallow = in.set_depth_m < 3 - kHair;
  if (shallow || (rough && in.set_depth_m < 4 - kHair)) {
    c.pct *= 2;
    if (!c.why.empty()) c.why += ", ";
    c.why += text("doubled (set %.1f m%s) = %g%%", in.set_depth_m, shallow ? "" : ", rough", c.pct);
  }
  if (c.pct > kMostPct) {
    c.pct = kMostPct;
    if (!c.why.empty()) c.why += ", ";
    c.why += text("held to %g%%", kMostPct);
  }
  return c;
}

std::optional<Chance> chance(const ShotInputs& in, const Rates& rates) {
  switch (column_of(in)) {
    case Column::Homing: return Chance{rates.surface_runner_homing, ""};
    case Column::T4: return Chance{rates.surface_runner_t4, ""};
    case Column::Early:
    case Column::Late: break;
  }
  if (in.type == TorpedoType::T7) return Chance{rates.surface_runner_late, ""};
  return in_weather(in, rates);
}

void step_flat(Moment& m) {
  if (!m.first) return;
  constexpr float kInWaves = 5;  // they can press it 3.5 m down
  m.go_to_depth(0, kInWaves);
  m.did(kSurfaceRunner.name, "runs on the surface");
}

void step_leap(Moment& m) {
  // The game's own limit is too gentle to get it out of the water.
  constexpr float kDiveLimitDeg = 12;
  // Aiming well past where it turns round, it still climbs or dives fast there.
  constexpr float kAimAbove = -8, kAimBelow = 12;
  constexpr float kOut = -0.2f, kDownAgain = 5;
  constexpr float kWhileLeaping = 12;  // how deep it goes before it is up again

  int& left = m.run.check.expected.leaps_left;
  const auto aim = [&](float depth_m) {
    m.run.steers_to_m = depth_m;
    m.write(Field::SetDepthM, depth_m);
  };
  if (m.first) {
    left = std::min(3, static_cast<int>(rolled_between(m.plan, "surface_runner leaps", 1, 4)));
    m.write(Field::DiveLimitDeg, kDiveLimitDeg);
    m.go_to_depth(0, kWhileLeaping);
    // Down first: in rough sea the tube itself can be out of the water.
    aim(kAimBelow);
    m.did(kSurfaceRunner.name, text("will leave the water, planned leaps: %d", left));
    return;
  }
  if (left == 0) return;  // it has dived for good
  const bool climbing = m.run.steers_to_m < 0;
  if (climbing && m.now.depth_m < kOut) {
    --left;
    m.did(kSurfaceRunner.name, text("leaves the water after %.0f m, %d to go", m.now.run_m, left));
    if (left > 0) {
      aim(kAimBelow);
    } else {
      m.go_to_depth(rolled_between(m.plan, "surface_runner dive", 10, 15));
      m.did(kSurfaceRunner.name, text("dives to %.1f m for good", m.run.steers_to_m));
    }
  } else if (!climbing && m.now.depth_m > kDownAgain) {
    aim(kAimAbove);
  }
}

void step(Moment& m) {
  if (m.plan.form == kLeap)
    step_leap(m);
  else
    step_flat(m);
}

}  // namespace

const LaunchFaultRule kSurfaceRunner = {
    LaunchFault::SurfaceRunner, "surface_runner", &Settings::depth, chance, step, kForms};

}  // namespace torpedo_faults
}  // namespace ape
