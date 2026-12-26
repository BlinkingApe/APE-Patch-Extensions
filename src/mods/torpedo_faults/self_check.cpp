#include "mods/torpedo_faults/self_check.hpp"

#include <algorithm>
#include <cmath>

#include "mods/torpedo_faults/rules.hpp"

namespace ape {
namespace torpedo_faults {

namespace {

// How closely a torpedo keeps to what is expected, once it is there.
constexpr float kCourseTolerance = 2.0f;
constexpr float kRangeTolerance = 5.0f;
// With a new depth it can go on up or down this far before it turns round.
constexpr float kDepthOvershoot = 2.0f;
// A torpedo that explodes this close to the line along a hull has hit it, or passed
// under it: half a ship's beam and some room.
constexpr float kNearShip = 40.0f;

// How much nearer to its depth and course a torpedo must at least get in `run` metres,
// when it is `left` metres or degrees off. Real ones are faster.
float depth_change(float left, float run) {
  return 0.042f * std::min(1.0f, left / 10.0f) * run;
}
float course_change(float, float run) { return 0.15f * run; }

// Whether a value is further from its target than it can be on its way there. Starts
// afresh when the target has changed; then it can first go `overshoot` the wrong way.
bool strays(SelfCheck::Slack& slack, const std::optional<float>& target, float off, float run,
            float tolerance, float overshoot, float (*change)(float left, float run)) {
  if (slack.target != target) {
    slack.target = target;
    slack.left = off + overshoot;
    return false;
  }
  if (!target) return false;
  slack.left = std::max(0.0f, slack.left - change(slack.left, run));
  return off > slack.left + tolerance;
}

// How far a circling torpedo should have turned by now, in degrees.
float planned_turn(const Circle& c, const TorpedoState& now) {
  constexpr float kDegreesPerRadian = 57.2957795f;
  return (now.run_m - c.from_run_m) / c.radius_m * kDegreesPerRadian;
}
// How far it has turned, less that.
float off_circle(const Circle& c, const TorpedoState& now) {
  return c.side * (now.yaw_deg - c.from_yaw_deg) - planned_turn(c, now);
}
// It may come round a little faster or slower than planned.
bool leaves(const Circle& c, const TorpedoState& now) {
  return std::fabs(off_circle(c, now)) > 20 + 0.1f * planned_turn(c, now);
}

// Whether a torpedo that should keep swinging about its depth has stopped doing so. It
// counts from when it first gets near that depth.
bool stopped_hunting(SelfCheck& c, const TorpedoState& now) {
  const float swing = c.expected.depth_swing_m;
  if (!swing || !c.expected.depth_m) return false;
  constexpr float kLongestSwing = 400;  // metres of run; real ones take half that
  const float off = now.depth_m - *c.expected.depth_m;
  const int side = off > swing / 2 ? 1 : off < -swing / 2 ? -1 : c.swung_to;
  if (side != c.swung_to || !c.swung_at_m || std::fabs(off) > swing + kDepthTolerance) {
    c.swung_to = side;
    c.swung_at_m = now.run_m;
  }
  return now.run_m > c.swung_at_m + kLongestSwing;
}

// Whether it has strayed from its depth or course, `ran` metres after the last look:
// what is wrong, or empty.
std::string stray(SelfCheck& c, const TorpedoState& now, float ran) {
  const Expected& e = c.expected;
  const float deep = e.depth_m ? std::fabs(now.depth_m - *e.depth_m) : 0;
  const float turned = e.course_deg ? std::fabs(now.yaw_deg - *e.course_deg) : 0;
  const bool depth = strays(c.depth, e.depth_m, deep, ran, e.depth_tolerance_m + e.depth_swing_m,
                            kDepthOvershoot, depth_change);
  const bool course = strays(c.course, e.course_deg, turned, ran, kCourseTolerance, 0,
                             course_change);
  if (depth)
    return text("%.1f m deep after %.0f m, %.1f m was planned", now.depth_m, now.run_m,
                *e.depth_m);
  if (stopped_hunting(c, now))
    return text("still about %.1f m deep after %.0f m, but swings of %.1f m were planned",
                now.depth_m, now.run_m, e.depth_swing_m);
  if (course) return text("%.0f degrees off its planned course after %.0f m", turned, now.run_m);
  if (e.circle && leaves(*e.circle, now))
    return text("%.0f degrees off its planned circle after %.0f m", off_circle(*e.circle, now),
                now.run_m);
  return "";
}

}  // namespace

void start_check(const Plan& plan, const TorpedoState& now, SelfCheck& check) {
  check.expected.depth_m = now.set_depth_m;
  // The player can change the depth until the launch, but h.sie's fake failure is
  // this depth. Then what was ordered counts.
  constexpr float kHsieDepth = 25;
  if (std::fabs(now.set_depth_m - kHsieDepth) < 0.1f) check.expected.depth_m = plan.set_depth_m;
  check.expected.pattern = now.pattern;
  if (plan.runs_straight || now.pattern) check.expected.course_deg = now.course_deg;
  check.expected.range_m = now.range_m;
  stray(check, now, 0);
}

void check_step(RunState& run, const TorpedoState& now) {
  SelfCheck& c = run.check;
  if (run.stopped || run.touched || now.touched) return;
  if (now.speed_kn <= 0) {
    c.stopped_at_m = now.run_m;
    return;
  }
  std::string wrong = stray(c, now, now.run_m - run.last.run_m);
  if (wrong.empty() && now.run_m > c.expected.range_m + kRangeTolerance)
    wrong = text("still running after %.0f m, its planned range is %.0f m", now.run_m,
                 c.expected.range_m);
  if (wrong.empty() && c.expected.explodes_at_m &&
      now.run_m > *c.expected.explodes_at_m + kRangeTolerance)
    wrong = text("still running after %.0f m, but was to explode at %.0f m", now.run_m,
                 *c.expected.explodes_at_m);
  if (wrong.empty() && c.expected.impact_only && now.magnetic)
    wrong = text("its magnetic pistol is on after %.0f m, but was switched off", now.run_m);
  if (c.mismatch.empty()) c.mismatch = wrong;
}

void follow_pattern(SelfCheck& check, const TorpedoState& now) {
  using Phase = Pattern::Phase;
  constexpr float kOnCourseDeg = 0.05f;
  std::optional<float>& course = check.expected.course_deg;
  if (!check.expected.pattern || !course) return;
  Pattern& p = *check.expected.pattern;
  const auto turn = [&](Phase phase) {
    p.phase = phase;
    course = p.heading_deg - p.turn_deg;
    p.turn_deg = -p.turn_deg;
  };
  if (p.phase == Phase::FirstRun) {
    if (now.run_m > p.first_run_m) turn(Phase::FirstTurn);
  } else if (p.phase == Phase::Leg) {
    if (now.run_m >= check.leg_from_m + p.leg_m) turn(Phase::Turn);
  } else if (std::fabs(now.yaw_deg - *course) < kOnCourseDeg) {
    check.leg_from_m = p.phase == Phase::FirstTurn ? now.run_m - p.leg_m / 2 : now.run_m;
    p.phase = Phase::Leg;
  }
}

bool exploded(const RunState& run, const Ending& ending) {
  return ending.by_itself && run.launched && !run.stopped &&
         (run.last.armed || run.check.expected.explodes);
}

std::string mismatch_at_end(const Plan& plan, const RunState& run, const Ending& ending) {
  const SelfCheck& c = run.check;
  if (!run.launched || !c.mismatch.empty()) return c.mismatch;
  if (exploded(run, ending)) {
    if (c.expected.explodes) return "";
    if (run.dud) return "a dud exploded after all";
    if (plan.fails_below_deg >= kEveryAngle && !run.last.magnetic)
      return "exploded, but a dud at every angle was planned";
    if (ending.nearest_ship_m > kNearShip)
      return "exploded early with no ship near, which wasn't planned";
    return "";
  }
  if (!ending.by_itself) return "";
  if (c.expected.explodes) return "didn't explode as planned";
  if (run.touched)
    return run.dud || !run.hit_armed ? "" : "hit and didn't explode, but no dud was planned";
  if (run.stopped && std::fabs(c.stopped_at_m - c.expected.range_m) > kRangeTolerance)
    return text("stopped after %.0f m, its planned range is %.0f m", c.stopped_at_m,
                c.expected.range_m);
  if (run.stopped && c.expected.leaps_left > 0)
    return text("reached its range, but planned leaps still to come: %d", c.expected.leaps_left);
  return "";
}

}  // namespace torpedo_faults
}  // namespace ape
