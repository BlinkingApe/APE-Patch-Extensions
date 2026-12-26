#ifndef APE_MODS_TORPEDO_FAULTS_SELF_CHECK_HPP
#define APE_MODS_TORPEDO_FAULTS_SELF_CHECK_HPP

// The Fault Trace's self-check: did the torpedo do what was planned, and nothing
// else? It compares where the torpedo really went and how it ended with what the
// rules expect. Whatever makes a torpedo behave differently also says so in
// Expected; anything it doesn't say is a MISMATCH in the trace.

#include <optional>
#include <string>

namespace ape {
namespace torpedo_faults {

struct Plan;
struct RunState;
struct TorpedoState;
struct Ending;

// How closely a torpedo keeps to its depth, once it is there.
constexpr float kDepthTolerance = 1.0f;

// What the torpedo should be doing now. The first step fills it in for a torpedo
// without a fault, and a fault changes it in the same step as it writes to the
// torpedo. A new depth or course may take the time the torpedo needs to get there.
struct Expected {
  std::optional<float> depth_m;     // empty = not checked
  float depth_tolerance_m = kDepthTolerance;
  std::optional<float> course_deg;  // the same
  float range_m = 0;                // it stops there
  bool explodes = false;            // by itself, with no ship near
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
  float stopped_at_m = 0;
};

// At the first step, before the faults get their say.
void start_check(const Plan& plan, const TorpedoState& now, SelfCheck& check);

// At every later step, before the faults get theirs. `run` still has the last step's
// state.
void check_step(RunState& run, const TorpedoState& now);

// When the torpedo is gone: what didn't go as planned, or empty.
std::string mismatch_at_end(const Plan& plan, const RunState& run, const Ending& ending);

// Whether its end was an explosion.
bool exploded(const RunState& run, const Ending& ending);

}  // namespace torpedo_faults
}  // namespace ape

#endif  // APE_MODS_TORPEDO_FAULTS_SELF_CHECK_HPP
