#include "mods/torpedo_faults/standing_errors.hpp"

#include <cmath>

namespace ape {
namespace torpedo_faults {

namespace {

constexpr char kDepthError[] = "depth_error";

// From a roll of 0 to 1: -1 to 1, evenly spread over a triangle with its peak at 0.
float triangular(float rolled) {
  return rolled < 0.5f ? std::sqrt(2 * rolled) - 1 : 1 - std::sqrt(2 * (1 - rolled));
}

}  // namespace

void order_depth_error(const Settings& settings, const ShotInputs& in, Plan& plan) {
  const auto sized = [&](float m) { return standing_error(m, settings, &Settings::depth); };
  if (!settings.depth) {
    plan.standing.push_back({kDepthError, true, ""});
    return;
  }
  const bool surface_runner = plan.launch == LaunchFault::SurfaceRunner;
  const char* const ignored = surface_runner ? ", ignored by a surface runner" : "";
  const float rolled = static_cast<float>(roll_pct(plan.seed, plan.shot, kDepthError) / 100);
  if (column_of(in) == Column::Early) {
    const float most = sized(g7a_fast(in) ? 1.9f : 2.7f);
    plan.depth_error_m = rolled * most;
    plan.standing.push_back(
        {kDepthError, false,
         text("%+.1f m (range 0 to +%.2g)%s", plan.depth_error_m, most, ignored)});
  } else {
    const float most = sized(1.5f);
    plan.depth_error_m = triangular(rolled) * most;
    plan.standing.push_back({kDepthError, false,
                             text("%+.1f m (range -%.2g to +%.2g)%s", plan.depth_error_m, most,
                                  most, ignored)});
  }
  if (surface_runner) plan.depth_error_m = 0;
}

void start_depth_error(Moment& m) {
  if (m.plan.depth_error_m == 0) return;
  const float by = m.go_deeper(m.plan.depth_error_m);
  m.did(kDepthError, text("%+.1f m: steers to %.1f m", by, m.run.steers_to_m));
}

}  // namespace torpedo_faults
}  // namespace ape
