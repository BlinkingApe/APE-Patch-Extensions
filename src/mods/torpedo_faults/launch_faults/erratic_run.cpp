// Erratic run: the torpedo doesn't hold its depth, or its course, or either of them.

#include <cmath>

#include "mods/torpedo_faults/launch_faults/movements.hpp"

namespace ape {
namespace torpedo_faults {

namespace {

std::optional<Chance> chance(const ShotInputs& in, const Rates& rates) {
  switch (column_of(in)) {
    case Column::Early:
      return Chance{is_g7a(in.type) ? rates.erratic_run_early_g7a : rates.erratic_run_early_g7e,
                    ""};
    case Column::Late: return Chance{rates.erratic_run_late, ""};
    default: return std::nullopt;
  }
}

enum { kHunt, kSnake, kBoth };
constexpr Forms kForms = {{{"hunt", 1}, {"snake", 1}, {"both", 1}}};

// A pattern waits for the exact course before it goes on, and snaking would upset that.
bool has_form(TorpedoType type, int form) { return form == kHunt || !has_pattern(type); }

void begin(Moment& m) {
  std::string how;
  if (m.plan.form != kSnake) {
    begin_hunting(m, rolled_between(m.plan, "erratic_run depth", 1, 2.5f));
    how = text("%.1f m either side of %.1f m", m.run.hunt.swing_m, m.run.hunt.centre_m);
  }
  if (m.plan.form != kHunt) {
    begin_snaking(m, rolled_side(m.plan, "erratic_run side"),
                  rolled_between(m.plan, "erratic_run angle", 5, 15),
                  rolled_between(m.plan, "erratic_run leg", 8, 20));
    how += text("%s%.0f degrees either side, %.0f s a leg", how.empty() ? "" : ", and ",
                m.run.snake.swing_deg, m.run.snake.leg_s);
  }
  m.did(kErraticRun.name, how + text(", from %.0f m of run", m.now.run_m));
}

void step(Moment& m) {
  if (!m.run.fault_begun) {
    constexpr float kFromM = 50;
    // Its first turn, from the tube to its course, comes before that.
    constexpr float kOnCourseDeg = 1;
    if (m.now.run_m < kFromM || std::fabs(m.now.course_deg - m.now.yaw_deg) > kOnCourseDeg) return;
    m.run.fault_begun = true;
    begin(m);
    return;
  }
  go_on_hunting(m);
  go_on_snaking(m);
}

}  // namespace

const LaunchFaultRule kErraticRun = {
    LaunchFault::ErraticRun, "erratic_run", &Settings::depth, chance, step, kForms, true, has_form};

}  // namespace torpedo_faults
}  // namespace ape
