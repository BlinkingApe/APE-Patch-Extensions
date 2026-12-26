#include "mods/torpedo_faults/launch_faults/movements.hpp"

#include <algorithm>

namespace ape {
namespace torpedo_faults {

namespace {

void steer_to(Moment& m, float course_deg) {
  m.write(Field::CourseDeg, course_deg);
  if (m.plan.runs_straight) m.run.check.expected.course_deg = course_deg;
}

// Aims well past the end of the swing: a torpedo levels off as it nears its depth.
void hunt_towards(Moment& m, int to) {
  constexpr float kPastM = 10;
  m.run.hunt.to = to;
  m.write(Field::SetDepthM, m.run.hunt.centre_m + to * kPastM);
}

void snake_towards(Moment& m, int to, double for_s) {
  Snake& s = m.run.snake;
  s.to = to;
  s.until_s = m.run.t_s + for_s;
  steer_to(m, s.course_deg + to * s.swing_deg);
}

}  // namespace

int rolled_side(const Plan& plan, const char* purpose) {
  return roll_pct(plan.seed, plan.shot, purpose) < 50 ? 1 : -1;
}

const char* side_name(int side) { return side > 0 ? "port" : "starboard"; }

void circle(Moment& m, int side, float radius_m) {
  // A course so far round that its range is out before it gets there.
  constexpr float kNeverReachedDeg = 57296;
  m.write(Field::CourseDeg, m.now.yaw_deg + side * kNeverReachedDeg);
  m.write(Field::TurnRadiusM, radius_m);
  if (!m.plan.runs_straight) return;
  m.run.check.expected.course_deg.reset();
  m.run.check.expected.circle = Circle{side, radius_m, m.now.run_m, m.now.yaw_deg};
}

void turn_by(Moment& m, float degrees) { steer_to(m, m.now.course_deg + degrees); }

void begin_hunting(Moment& m, float swing_m) {
  constexpr float kUnderSurfaceM = 0.5f;
  Hunt& h = m.run.hunt;
  h.swing_m = swing_m;
  h.centre_m = std::max(m.now.set_depth_m, swing_m + kUnderSurfaceM);
  m.run.steers_to_m = h.centre_m;
  // Not always the torpedo's own depth: something else can have changed that.
  std::optional<float>& expected = m.run.check.expected.depth_m;
  expected = std::max(expected.value_or(h.centre_m), swing_m + kUnderSurfaceM);
  m.run.check.expected.depth_swing_m = swing_m;
  hunt_towards(m, 1);
}

void go_on_hunting(Moment& m) {
  const Hunt& h = m.run.hunt;
  if (h.to && h.to * (m.now.depth_m - h.centre_m) > h.swing_m) hunt_towards(m, -h.to);
}

void begin_snaking(Moment& m, int side, float swing_deg, float leg_s) {
  m.run.snake.course_deg = m.now.course_deg;
  m.run.snake.swing_deg = swing_deg;
  m.run.snake.leg_s = leg_s;
  // Half a leg first, or the whole snake would lie to one side of the course.
  snake_towards(m, side, leg_s / 2);
}

void go_on_snaking(Moment& m) {
  const Snake& s = m.run.snake;
  if (s.to && m.run.t_s >= s.until_s) snake_towards(m, -s.to, s.leg_s);
}

}  // namespace torpedo_faults
}  // namespace ape
