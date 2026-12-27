#include "mods/torpedo_faults/standing_errors.hpp"

#include <cmath>

namespace ape {
namespace torpedo_faults {

namespace {

constexpr char kDepthError[] = "depth_error";
constexpr char kPatternDrift[] = "pattern_drift";

// From a roll of 0 to 1: -1 to 1, evenly spread over a triangle with its peak at 0.
float triangular(float rolled) {
  return rolled < 0.5f ? std::sqrt(2 * rolled) - 1 : 1 - std::sqrt(2 * (1 - rolled));
}

}  // namespace

DepthError depth_error(const Settings& settings, const ShotInputs& in, const Plan& plan) {
  if (!settings.depth) return {};
  const auto sized = [&](float m) { return standing_error(m, settings, &Settings::depth); };
  const bool surface_runner = plan.launch == LaunchFault::SurfaceRunner;
  const char* const ignored = surface_runner ? ", ignored by a surface runner" : "";
  const float rolled = static_cast<float>(roll_pct(plan.seed, plan.shot, kDepthError) / 100);
  DepthError e;
  if (column_of(in) == Column::Early) {
    const float most = sized(g7a_fast(in) ? 1.9f : 2.7f);
    e.size_m = rolled * most;
    e.detail = text("%+.1f m (range 0 to +%.2g)%s", e.size_m, most, ignored);
  } else {
    const float most = sized(1.5f);
    e.size_m = triangular(rolled) * most;
    e.detail = text("%+.1f m (range -%.2g to +%.2g)%s", e.size_m, most, most, ignored);
  }
  if (surface_runner) e.size_m = 0;
  return e;
}

void order_depth_error(const Settings& settings, const ShotInputs& in, Plan& plan) {
  const DepthError e = depth_error(settings, in, plan);
  plan.depth_error_m = e.size_m;
  plan.standing.push_back({kDepthError, !settings.depth, e.detail});
}

void start_depth_error(Moment& m) {
  if (m.run.depth_error_m == 0) return;
  const float by = m.go_deeper(m.run.depth_error_m);
  m.did(kDepthError, text("%+.1f m: steers to %.1f m", by, m.run.steers_to_m));
}

void order_pattern_drift(const Settings& settings, const ShotInputs& in, Plan& plan) {
  if (!has_pattern(in.type)) return;
  if (!settings.pattern) {
    plan.standing.push_back({kPatternDrift, true, ""});
    return;
  }
  const auto sized = [&](float size) {
    return standing_error(size, settings, &Settings::pattern);
  };
  PatternDrift& d = plan.drift;
  const float least_m = sized(0.3f), most_m = sized(1.5f);
  d.deeper_m = rolled_between(plan, "pattern_drift depth", least_m, most_m);
  std::string size = text("%.1f m deeper in turns (range %.2g to %.2g)", d.deeper_m, least_m,
                          most_m);
  const char* const ignored_by = plan.launch == LaunchFault::SurfaceRunner ? "a surface runner"
                                 : plan.launch == LaunchFault::ErraticRun  ? "a hunting torpedo"
                                                                           : nullptr;
  if (ignored_by) {
    size += text(", ignored by %s", ignored_by);
    d.deeper_m = 0;
  }
  if (is_lut(in.type)) {
    const float most_deg = sized(2.75f), widest = sized(0.15f);
    d.heading_deg = rolled_between(plan, "pattern_drift heading", -most_deg, most_deg);
    d.port_wider = rolled_between(plan, "pattern_drift port", 0, widest);
    size += text(", pattern off by %+.1f degrees (range -%.3g to +%.3g), port loops %.0f%% wider "
                 "(range 0 to %.3g)",
                 d.heading_deg, most_deg, most_deg, d.port_wider * 100, widest * 100);
  }
  plan.standing.push_back({kPatternDrift, false, size});
}

void start_pattern_drift(Moment& m) {
  if (!m.now.pattern || m.plan.drift.heading_deg == 0) return;
  const float heading_deg = m.now.pattern->heading_deg + m.plan.drift.heading_deg;
  m.write(Field::PatternHeadingDeg, heading_deg);
  m.run.check.expected.pattern->heading_deg = heading_deg;
}

void go_on_drifting(Moment& m) {
  const PatternDrift& d = m.plan.drift;
  const std::optional<Pattern>& p = m.now.pattern;
  // A FAT's first turn is none: its first leg goes straight on.
  const bool turning = p && m.run.game_steers && p->in_turn() && m.now.yaw_deg != m.now.course_deg;
  if (turning == m.run.drifting) return;
  m.run.drifting = turning;
  if (!turning) {
    if (m.run.drifted_m) m.go_deeper(-m.run.drifted_m);
    return;
  }
  if (d.deeper_m) m.run.drifted_m = m.go_deeper(d.deeper_m);
  // For a turn to starboard, too: the last one's radius is still set.
  const bool to_port = m.now.course_deg > m.now.yaw_deg;
  if (d.port_wider) m.write(Field::TurnRadiusM, p->radius_m * (to_port ? 1 + d.port_wider : 1));
  if (m.run.has_drifted) return;
  m.run.has_drifted = true;
  if (d.deeper_m || d.port_wider)
    m.did(kPatternDrift, text("first turn, from %.0f m of run: steers to %.1f m until it is round",
                              m.now.run_m, m.run.steers_to_m));
}

}  // namespace torpedo_faults
}  // namespace ape
