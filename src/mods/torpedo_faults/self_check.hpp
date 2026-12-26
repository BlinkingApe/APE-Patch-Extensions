#ifndef APE_MODS_TORPEDO_FAULTS_SELF_CHECK_HPP
#define APE_MODS_TORPEDO_FAULTS_SELF_CHECK_HPP

// The Fault Trace's self-check: did the torpedo do what was planned, and nothing
// else? It compares where the torpedo really went and how it ended with what the
// rules expect. Whatever makes a torpedo behave differently also says so in
// Expected; anything it doesn't say is a MISMATCH in the trace.

#include <optional>
#include <string>

#include "mods/torpedo_faults/pattern.hpp"

namespace ape {
namespace torpedo_faults {

struct Plan;
struct RunState;
struct TorpedoState;
struct Ending;

// Turning without end.
struct Circle {
  int side;  // 1 = port, -1 = starboard
  float radius_m;
  float from_run_m, from_yaw_deg;  // where it began
};

// How closely a torpedo keeps to its depth, once it is there.
constexpr float kDepthTolerance = 1.0f;

// What the torpedo should be doing now. The first step fills it in for a torpedo
// without a fault, and a fault changes it in the same step as it writes to the
// torpedo. A new depth or course may take the time the torpedo needs to get there.
struct Expected {
  std::optional<float> depth_m;     // empty = not checked
  float depth_tolerance_m = kDepthTolerance;
  float depth_swing_m = 0;          // it keeps swinging this far either side of that
  std::optional<float> course_deg;  // empty = not checked
  std::optional<Circle> circle;     // instead of a course
  std::optional<Pattern> pattern;   // it changes the course as it goes on
  float range_m = 0;                // it stops there
  std::optional<float> explodes_at_m;  // by itself, unless it hits something first
  bool explodes = false;            // the same, and it is there: this very step
  bool impact_only = false;         // its magnetic part was switched off
  int leaps_left = 0;               // out of the water, before its range ends
};

struct SelfCheck {
  Expected expected;
  // The first thing that went wrong, or empty.
  std::string mismatch;

  // How far it may still be off, because it is on its way.
  struct Slack {
    std::optional<float> target;
    float left = 0;
  };
  Slack depth, course;
  float leg_from_m = 0;  // where the present leg of its pattern began
  int swung_to = 0;  // the last side of its depth a hunting torpedo was on: 1 = deeper
  float swung_at_m = 0;
  float stopped_at_m = 0;
};

// At the first step, before the faults get their say.
void start_check(const Plan& plan, const TorpedoState& now, SelfCheck& check);

// At every later step, before the faults get theirs. `run` still has the last step's
// state.
void check_step(RunState& run, const TorpedoState& now);

// At the end of every step, after the faults have had theirs: takes the expected pattern
// on, from what the torpedo does and not from how far the game says its pattern is.
void follow_pattern(SelfCheck& check, const TorpedoState& now);

// When the torpedo is gone: what didn't go as planned, or empty.
std::string mismatch_at_end(const Plan& plan, const RunState& run, const Ending& ending);

// Whether its end was an explosion.
bool exploded(const RunState& run, const Ending& ending);

}  // namespace torpedo_faults
}  // namespace ape

#endif  // APE_MODS_TORPEDO_FAULTS_SELF_CHECK_HPP
