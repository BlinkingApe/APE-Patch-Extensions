// Program failure: when a FAT or LUT should begin its pattern, it circles, runs the
// pattern to the wrong side, or never begins it.

#include <cmath>

#include "mods/torpedo_faults/launch_faults/movements.hpp"

namespace ape {
namespace torpedo_faults {

namespace {

std::optional<Chance> chance(const ShotInputs& in, const Rates& rates) {
  if (!has_pattern(in.type)) return std::nullopt;
  return Chance{column_of(in) == Column::Late ? rates.program_failure_late : 0, ""};
}

enum { kCircle, kMirror, kStraight };
constexpr Forms kForms = {{{"circle", 1}, {"mirror", 1}, {"straight", 1}}};

// Both the heading and the turns, about the course it is on. The game goes on from there,
// and so does the self-check.
std::string mirror(Moment& m, const Pattern& right) {
  Pattern p = right;
  p.heading_deg = 2 * m.now.course_deg - right.heading_deg;
  p.turn_deg = -right.turn_deg;
  m.write(Field::PatternHeadingDeg, p.heading_deg);
  m.write(Field::PatternTurnDeg, p.turn_deg);
  m.run.check.expected.pattern = p;
  // Where the first turn should have gone. A FAT's first leg goes straight on, and then it
  // is the turn after that.
  constexpr float kStraightOnDeg = 1;
  float turn = right.heading_deg - right.turn_deg - m.now.course_deg;
  if (std::fabs(turn) < kStraightOnDeg)
    turn = right.heading_deg + right.turn_deg - m.now.course_deg;
  const int side = turn > 0 ? 1 : -1;
  return text("pattern mirrored, first turn to %s instead of %s", side_name(-side),
              side_name(side));
}

void step(Moment& m) {
  const std::optional<Pattern>& pattern = m.now.pattern;
  if (m.run.fault_begun || !pattern) return;
  if (m.first && pattern->first_run_m >= m.now.range_m)
    m.did(kProgramFailure.name,
          text("no pattern to go wrong: it would begin after %.0f m, and the range is %.0f m",
               pattern->first_run_m, m.now.range_m));
  // The game begins it later in this very step.
  if (m.now.run_m < pattern->first_run_m) return;
  m.run.fault_begun = true;
  std::string how;
  if (m.plan.form == kCircle) {
    const int side = rolled_side(m.plan, "program_failure side");
    const float radius = rolled_between(m.plan, "program_failure radius", kCircleMinM, kCircleMaxM);
    circle(m, side, radius);
    how = text("circles to %s, radius %.0f m,", side_name(side), radius);
  } else if (m.plan.form == kMirror) {
    how = mirror(m, *pattern) + ",";
  } else {
    turn_by(m, 0);
    how = "never begins its pattern, runs straight on";
  }
  m.did(kProgramFailure.name, how + text(" from %.0f m of run", m.now.run_m));
}

}  // namespace

const LaunchFaultRule kProgramFailure = {
    LaunchFault::ProgramFailure, "program_failure", &Settings::pattern, chance, step, kForms, true};

}  // namespace torpedo_faults
}  // namespace ape
