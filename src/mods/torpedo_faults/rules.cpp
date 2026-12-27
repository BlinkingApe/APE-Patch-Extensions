#include "mods/torpedo_faults/rules.hpp"

#include <algorithm>
#include <cmath>
#include <tuple>

#include "mods/torpedo_faults/chain_explosion.hpp"
#include "mods/torpedo_faults/end_of_run.hpp"
#include "mods/torpedo_faults/launch_faults/launch_fault.hpp"
#include "mods/torpedo_faults/magnetic_pistol.hpp"
#include "mods/torpedo_faults/standing_errors.hpp"
#include "mods/torpedo_faults/wake.hpp"

namespace ape {
namespace torpedo_faults {

namespace {

bool runs_straight(TorpedoType t) {
  return t == TorpedoType::T1 || t == TorpedoType::T2 || t == TorpedoType::T3 ||
         t == TorpedoType::T7;
}

// The periods of the rate tables.
Column period_of(const Date& d) {
  if (!from(d, 1940, 6, 1)) return Column::Early;
  return from(d, 1942, 2, 1) ? Column::Late : Column::Middle;
}

// The Launch Faults, in the order their shares of the roll are laid out.
constexpr const LaunchFaultRule* kLaunchFaults[] = {
    &kCircularRun, &kTurnsBack, &kVeersOff, &kHomingFailure, &kErraticRun, &kSurfaceRunner,
    &kTooDeep, &kPremature, &kProgramFailure, &kDeadTorpedo, &kLaunchFailure, &kStopsEarly,
};

const LaunchFaultRule* rule_of(LaunchFault fault) {
  for (const LaunchFaultRule* r : kLaunchFaults)
    if (r->fault == fault) return r;
  return nullptr;
}

// -- Duds --------------------------------------------------------------------

constexpr char kDudName[] = "dud";

// Before the multiplier. Empty for a type that has no duds.
std::vector<DudChance> dud_chances(const ShotInputs& in, const Rates& r) {
  if (!is_g7a(in.type) && !is_g7e(in.type)) return {};
  std::vector<DudChance> out;
  const Column period = period_of(in.date);
  if (period == Column::Early)
    out = {{10, r.dud_early_below_10},
           {21, r.dud_early_10_21},
           {50, r.dud_early_21_50},
           {kEveryAngle, r.dud_early_above_50}};
  else if (period == Column::Middle)
    out = {{6, r.dud_middle_below_6},
           {10, r.dud_middle_6_10},
           {kEveryAngle, r.dud_middle_above_10}};
  else
    out = {{6, r.dud_late_below_6}, {10, r.dud_late_6_10}, {kEveryAngle, r.dud_late_above_10}};
  // One roll decides for every angle, so a chance can't rise with it. The text file
  // could ask for that.
  for (std::size_t i = 1; i < out.size(); ++i) out[i].pct = std::min(out[i].pct, out[i - 1].pct);
  return out;
}

void order_dud(const Settings& settings, std::uint32_t seed, int shot, const ShotInputs& in,
               const Forced* forced, const Rates& rates, Plan& plan) {
  plan.dud_chances = dud_chances(in, rates);
  if (plan.dud_chances.empty()) {
    if (forced && forced->dud) plan.not_possible.push_back(kDudName);
    return;
  }
  for (DudChance& c : plan.dud_chances) {
    // At that angle the pistol can't work, so a lower rate doesn't help it.
    const bool certain = c.pct >= 100;
    c.pct = certain && settings.pistol ? 100 : with_settings(c.pct, settings, &Settings::pistol);
  }
  if (forced) {
    plan.fails_below_deg = forced->dud ? kEveryAngle : 0;
    return;
  }
  plan.dud_rolled = roll_pct(seed, shot, kDudName);
  for (const DudChance& c : plan.dud_chances)
    if (plan.dud_rolled < c.pct) plan.fails_below_deg = c.below_deg;
}

// Comes last: it needs the plan's rolls and its depth error.
void order_other_speed(const Settings& settings, const ShotInputs& in, Plan& plan) {
  if (!is_g7a(in.type)) return;
  OtherSpeed other;
  other.fast = !g7a_fast(in);
  ShotInputs then = in;
  then.speed_kn = other.fast ? 44.0f : 30.0f;
  other.magnetic_withdrawn = settings.pistol && withdrawn(then);
  const DepthError depth = depth_error(settings, then, plan);
  other.depth_error_m = depth.size_m;
  other.depth_detail = depth.detail;
  if (other.magnetic_withdrawn != plan.magnetic_withdrawn ||
      other.depth_error_m != plan.depth_error_m)
    plan.other_speed = other;
}

// At the first step, before anything that depends on the speed.
void settle_speed(Moment& m) {
  const Plan& plan = m.plan;
  m.run.magnetic_withdrawn = plan.magnetic_withdrawn;
  m.run.depth_error_m = plan.depth_error_m;
  const std::optional<OtherSpeed>& other = plan.other_speed;
  if (!other || g7a_fast(plan.type, m.now.speed_kn) != other->fast) return;
  m.run.magnetic_withdrawn = other->magnetic_withdrawn;
  m.run.depth_error_m = other->depth_error_m;
  std::string now;
  if (other->magnetic_withdrawn != plan.magnetic_withdrawn)
    now = other->magnetic_withdrawn ? "the magnetic pistol is withdrawn"
                                    : "the magnetic pistol isn't withdrawn";
  if (other->depth_error_m != plan.depth_error_m)
    now += (now.empty() ? "depth_error " : ", depth_error ") + other->depth_detail;
  m.did("speed", text("%.0f kn at the order, %.0f kn at the launch: ", plan.speed_kn,
                      m.now.speed_kn) + now);
}

// splitmix64's finaliser: every input bit reaches every output bit.
std::uint64_t mix(std::uint64_t x) {
  x = (x ^ (x >> 30)) * 0xBF58476D1CE4E5B9ull;
  x = (x ^ (x >> 27)) * 0x94D049BB133111EBull;
  return x ^ (x >> 31);
}

}  // namespace

std::string where(const TorpedoState& s) {
  return text("run %.1f m, depth %.1f m, %.1f kn", s.run_m, s.depth_m, s.speed_kn);
}

const char* type_name(TorpedoType t) {
  switch (t) {
    case TorpedoType::T1: return "T I";
    case TorpedoType::Fat1: return "FAT I";
    case TorpedoType::T2: return "T II";
    case TorpedoType::T3: return "T III";
    case TorpedoType::Fat2: return "FAT II";
    case TorpedoType::T4: return "T IV";
    case TorpedoType::T5: return "T V";
    case TorpedoType::Lut1: return "LUT I";
    case TorpedoType::Lut2: return "LUT II";
    case TorpedoType::T11: return "T XI";
    case TorpedoType::T7: return "T VII";
  }
  return "unknown";
}

const char* name_of(LaunchFault fault) {
  const LaunchFaultRule* const r = rule_of(fault);
  return r ? r->name : "none";
}

double with_settings(double pct, const Settings& s, std::uint32_t Settings::*group) {
  pct = s.*group ? pct * s.multiplier : 0;
  return pct > 100 ? 100 : pct;
}

bool is_g7a(TorpedoType t) {
  return t == TorpedoType::T1 || t == TorpedoType::Fat1 || t == TorpedoType::Lut1;
}

bool is_g7e(TorpedoType t) {
  return t == TorpedoType::T2 || t == TorpedoType::T3 || t == TorpedoType::Fat2 ||
         t == TorpedoType::Lut2;
}

bool is_lut(TorpedoType t) { return t == TorpedoType::Lut1 || t == TorpedoType::Lut2; }

bool has_pattern(TorpedoType t) {
  return is_lut(t) || t == TorpedoType::Fat1 || t == TorpedoType::Fat2;
}

bool g7a_fast(TorpedoType type, float speed_kn) {
  constexpr float kAboveMiddleSpeed = 42;  // which is 40 knots
  return is_g7a(type) && speed_kn > kAboveMiddleSpeed;
}
bool g7a_fast(const ShotInputs& in) { return g7a_fast(in.type, in.speed_kn); }

bool rough(const ShotInputs& in) { return in.wind_ms > 10; }

bool from(const Date& d, int year, int month, int day) {
  return std::tie(d.year, d.month, d.day) >= std::tie(year, month, day);
}

Column column_of(const ShotInputs& in) {
  switch (in.type) {
    case TorpedoType::T5:
    case TorpedoType::T11: return Column::Homing;
    case TorpedoType::T4: return Column::T4;
    case TorpedoType::T7: return Column::Late;
    default: return period_of(in.date);
  }
}

std::optional<Chance> chance_by_column(const ShotInputs& in, std::optional<double> early,
                                       std::optional<double> middle, std::optional<double> late,
                                       std::optional<double> homing, std::optional<double> t4) {
  const Column column = column_of(in);
  const std::optional<double> pct = column == Column::Early    ? early
                                    : column == Column::Middle ? middle
                                    : column == Column::Late   ? late
                                    : column == Column::Homing ? homing
                                                               : t4;
  if (!pct) return std::nullopt;
  return Chance{*pct, ""};
}

int form_at(const Forms& forms, double rolled_pct) {
  int all = 0;
  for (const Form& f : forms) all += f.parts;
  double upto = 0;
  for (int i = 0; i < kMaxForms; ++i) {
    upto += forms[i].parts;
    if (rolled_pct * all < upto * 100) return i;
  }
  return -1;
}

int form_named(const Forms& forms, const std::string& name) {
  for (int i = 0; i < kMaxForms; ++i)
    if (forms[i].parts && name == forms[i].name) return i;
  return -1;
}

float rolled_between(const Plan& plan, const char* purpose, float low, float high) {
  return low + (high - low) * static_cast<float>(roll_pct(plan.seed, plan.shot, purpose) / 100);
}

void Moment::go_to_depth(float depth_m, float tolerance_m) {
  run.steers_to_m = depth_m;
  run.check.expected.depth_m = depth_m;
  run.check.expected.depth_tolerance_m = tolerance_m;
  write(Field::SetDepthM, depth_m);
}

float Moment::go_deeper(float by_m) {
  constexpr float kShallowest = 1;
  // The self-check can expect another depth than the torpedo's own, when something
  // else has changed that. Then the difference has to stay.
  const std::optional<float> expected = run.check.expected.depth_m;
  const float before = run.steers_to_m;
  if (by_m < 0) by_m = std::min(0.0f, std::max(by_m, kShallowest - before));
  go_to_depth(before + by_m);
  if (expected) run.check.expected.depth_m = *expected + by_m;
  return by_m;
}

void Moment::explode() {
  run.check.expected.explodes = true;
  run.check.expected.explodes_at_m = now.run_m;
  write(Field::ExplodeNow, 1);
}

void Moment::did(const char* name, const std::string& detail) {
  TraceRow r;
  r.shot = plan.shot;
  r.t_s = run.t_s;
  r.kind = "did";
  r.name = name;
  r.detail = detail;
  out.rows.push_back(r);
}

bool Moment::roll(const char* name, double pct, bool forced, const std::string& detail) {
  const double rolled = roll_pct(plan.seed, plan.shot, name);
  const bool happens = plan.forced ? forced : rolled < pct;
  TraceRow r;
  r.shot = plan.shot;
  r.t_s = run.t_s;
  r.kind = "roll";
  r.name = name;
  r.chance_pct = text("%.2f", pct);
  r.rolled = plan.forced ? "forced" : text("%.2f", rolled);
  r.happened = happens ? "yes" : "no";
  r.detail = detail;
  out.rows.push_back(r);
  return happens;
}

bool add_fault_named(const std::string& name, Forced& to) {
  if (name == "none") return true;
  if (name == kDudName) {
    to.dud = true;
    return true;
  }
  if (name == kNoKeelName) {
    to.no_keel_explosion = true;
    return true;
  }
  if (name == kChainName) {
    to.chain_explosion = true;
    return true;
  }
  if (name == kEndOfRunName) {
    to.end_of_run = true;
    return true;
  }
  if (name == kWakeName) {
    to.wake_explosion = true;
    return true;
  }
  if (to.launch != LaunchFault::None) return false;
  const std::size_t colon = name.find(':');
  for (const LaunchFaultRule* r : kLaunchFaults) {
    if (name.substr(0, colon) != r->name) continue;
    const int form = colon == std::string::npos ? -1 : form_named(r->forms, name.substr(colon + 1));
    if (colon != std::string::npos && form < 0) return false;
    to.launch = r->fault;
    to.form = form;
    return true;
  }
  return false;
}

double roll_pct(std::uint32_t seed, int shot, const char* purpose) {
  std::uint64_t h = 0xCBF29CE484222325ull;  // FNV-1a over the purpose
  for (const char* p = purpose; *p; ++p)
    h = (h ^ static_cast<unsigned char>(*p)) * 0x100000001B3ull;
  h = mix(h ^ mix((static_cast<std::uint64_t>(seed) << 32) |
                  static_cast<std::uint32_t>(shot)));
  // 31 bits, so the conversion is exact whatever precision the game has set.
  return static_cast<std::int32_t>(h >> 33) * (100.0 / 2147483648.0);
}

void shrink_to_100(std::vector<LaunchChance>& chances) {
  double sum = 0;
  for (const LaunchChance& c : chances) sum += c.pct;
  if (sum <= 100) return;
  for (LaunchChance& c : chances) c.pct *= 100 / sum;
}

float standing_error(float size, const Settings& settings, std::uint32_t Settings::*group) {
  if (!(settings.*group)) return 0;
  return settings.multiplier < 1 ? size * settings.multiplier : size;
}

Plan order_shot(const Settings& settings, std::uint32_t seed, int shot,
                const ShotInputs& in, const Forced* forced, const Rates& rates) {
  Plan plan;
  plan.seed = seed;
  plan.shot = shot;
  plan.type = in.type;
  plan.set_depth_m = in.set_depth_m;
  plan.speed_kn = in.speed_kn;
  plan.runs_straight = runs_straight(in.type);
  plan.target_locked = in.target_locked;
  if (!in.dud_torpedoes_on) return plan;
  order_dud(settings, seed, shot, in, forced, rates, plan);
  plan.pistol_off = !settings.pistol;
  order_magnetic_pistol(settings, in, forced, rates, plan);
  order_chain(settings, forced, rates, plan);
  order_wake(settings, in, forced, rates, plan);
  order_end_of_run(settings, in, forced, rates, plan);
  plan.forced = forced != nullptr;
  for (const LaunchFaultRule* r : kLaunchFaults) {
    const std::optional<Chance> c = r->chance(in, rates);
    if (c)
      plan.chances.push_back(
          {r->fault, with_settings(c->pct, settings, r->group), !(settings.*r->group), c->why});
    if (!forced || forced->launch != r->fault) continue;
    if (c)
      plan.launch = r->fault;
    else
      plan.not_possible.push_back(r->name);
  }
  shrink_to_100(plan.chances);
  if (!forced) {
    plan.rolled = roll_pct(seed, shot, "launch");
    double upto = 0;
    for (const LaunchChance& c : plan.chances) {
      upto += c.pct;
      if (plan.rolled < upto) {
        plan.launch = c.fault;
        break;
      }
    }
  }
  if (const LaunchFaultRule* const r = rule_of(plan.launch)) {
    const std::string purpose = std::string(r->name) + " form";
    Forms possible = r->forms;
    for (int i = 0; i < kMaxForms; ++i)
      if (r->has_form && !r->has_form(in.type, i)) possible[i].parts = 0;
    const int wanted = forced ? forced->form : -1;
    const bool can = wanted >= 0 && possible[wanted].parts > 0;
    if (wanted >= 0 && !can)
      plan.not_possible.push_back(std::string(r->name) + ":" + r->forms[wanted].name);
    plan.form = can ? wanted : form_at(possible, roll_pct(seed, shot, purpose.c_str()));
  }
  if (plan.launch == LaunchFault::LaunchFailure)
    plan.blocked_s = rolled_between(plan, "launch_failure block", 120, 300);
  order_depth_error(settings, in, plan);
  order_pattern_drift(settings, in, plan);
  order_other_speed(settings, in, plan);
  return plan;
}

std::vector<TraceRow> order_rows(int shot, int salvo, const ShotInputs& in,
                                 const Plan& plan) {
  std::vector<TraceRow> rows;
  const auto row = [&](const char* kind, const std::string& name) -> TraceRow& {
    TraceRow r;
    r.shot = shot;
    r.kind = kind;
    r.name = name;
    rows.push_back(r);
    return rows.back();
  };
  row("input", "order").detail =
      text("type=%s tube=%d salvo=%d set_m=%.1f date=%04d-%02d-%02d dud_torpedoes=%s "
           "pistol=%s speed_kn=%.0f wind_ms=%.1f lat=%.1f",
           type_name(in.type), in.tube, salvo, in.set_depth_m, in.date.year, in.date.month,
           in.date.day, in.dud_torpedoes_on ? "on" : "off", in.magnetic ? "magnetic" : "impact",
           in.speed_kn, in.wind_ms, in.latitude_deg);
  if (!in.dud_torpedoes_on) {
    row("note", "no_faults").detail = "the game's 'Dud torpedoes' option is off";
    return rows;
  }
  if (in.magnetic && plan.magnetic_withdrawn)
    row("note", "magnetic_pistol").detail = "withdrawn on this date: works as impact";
  for (const LaunchChance& c : plan.chances)
    if (!c.why.empty()) row("note", name_of(c.fault)).detail = c.why;
  for (const std::string& name : plan.not_possible)
    row("note", "not_possible").detail =
        text("%s was forced, but can't happen to a %s", name.c_str(), type_name(in.type));
  for (const StandingError& e : plan.standing) {
    TraceRow& r = row("standing", e.name);
    r.chance_pct = e.off ? "off" : "";
    r.happened = e.off ? "no" : "yes";
    r.detail = e.detail;
  }
  for (const LaunchChance& c : plan.chances) {
    TraceRow& r = row("launch", name_of(c.fault));
    r.chance_pct = c.off ? "off" : text("%.2f", c.pct);
    r.rolled = plan.forced ? "forced" : text("%.2f", plan.rolled);
    r.happened = c.fault == plan.launch ? "yes" : "no";
    if (c.fault == plan.launch && plan.form >= 0)
      r.detail = text("form: %s", rule_of(c.fault)->forms[plan.form].name);
  }
  if (!plan.dud_chances.empty()) {
    TraceRow& r = row("roll", kDudName);
    r.chance_pct = plan.pistol_off ? "off" : "";
    r.rolled = plan.forced ? "forced" : text("%.2f", plan.dud_rolled);
    r.detail = plan.fails_below_deg >= kEveryAngle ? "fails at every angle"
               : plan.fails_below_deg > 0
                   ? text("fails if it hits below %.0f degrees", plan.fails_below_deg)
                   : "never fails";
    if (!plan.pistol_off) {
      const char* before = " (below ";
      for (const DudChance& c : plan.dud_chances) {
        r.detail += text("%s%.0f: %.2f%%", before, c.below_deg, c.pct);
        before = ", ";
      }
      r.detail += ")";
    }
  }
  if (plan.keel_pct) {
    TraceRow& r = row("roll", kNoKeelName);
    r.chance_pct = plan.pistol_off ? "off" : text("%.2f", *plan.keel_pct);
    r.rolled = plan.forced ? "forced" : text("%.2f", plan.keel_rolled);
    r.happened = plan.no_keel_explosion ? "yes" : "no";
    r.detail = plan.no_keel_explosion ? "won't explode under a ship" : "works";
  }
  return rows;
}

std::array<DudPair, 3> dud_pairs(float fails_below_deg) {
  constexpr float kRadiansPerDegree = 0.01745329252f;
  constexpr float kNever = 0;
  // Above 1, because the game's random number can round up to 1.
  constexpr float kAlways = 2;
  // The game's cosine from square-on is the sine of our angle.
  const float limit =
      fails_below_deg >= kEveryAngle ? 1 : std::sin(fails_below_deg * kRadiansPerDegree);
  return {{{limit, fails_below_deg > 0 ? kAlways : kNever}, {1, kNever}, {1, kNever}}};
}

StepResult step(int shot, const Plan& plan, RunState& run, const TorpedoState& now,
                float dt_s) {
  StepResult out;
  TraceRow r;
  r.shot = shot;
  r.t_s = run.t_s;
  r.kind = "did";
  const LaunchFaultRule* const fault = run.fault_dropped ? nullptr : rule_of(plan.launch);
  Moment moment = {plan, now, run, out, !run.launched};
  if (!run.launched) {
    run.launched = true;
    out.writes.push_back({Field::FailsBelowDeg, plan.fails_below_deg});
    out.writes.push_back({Field::StockWaveSensitivity, 0});
    start_check(plan, now, run.check);
    run.steers_to_m = now.set_depth_m;
    r.name = "launched";
    r.detail = where(now);
    out.rows.push_back(r);
    settle_speed(moment);
    start_magnetic_pistol(moment);
    start_depth_error(moment);
    start_pattern_drift(moment);
    if (fault) fault->step(moment);
  } else {
    check_step(run, now);
    r.detail = where(now);
    if (now.touched) {
      // A hard hit takes the pistol away in the same step, so the step before
      // counts too. Not armed yet: the game's rule, and no dud.
      const bool armed = now.armed || run.last.armed;
      const bool dud = plan.fails_below_deg > 0 && armed;
      // After a soft one the pistol stays, and the torpedo can hit again.
      if (dud) out.writes.push_back({Field::FailsBelowDeg, kEveryAngle});
      r.name = dud && !run.dud ? kDudName : "contact";
      out.rows.push_back(r);
      run.dud = run.dud || dud;
      run.touched = true;
      run.hit_armed = run.hit_armed || armed;
    }
    if (!run.stopped && now.speed_kn <= 0) {
      run.stopped = true;
      r.name = "stopped";
      out.rows.push_back(r);
    }
    step_chain(moment);
    if (!run.touched && !run.stopped && !run.check.expected.explodes) {
      if (fault) fault->step(moment);
      go_on_drifting(moment);
    }
  }
  follow_pattern(run.check, now);
  if (!run.check.expected.explodes) step_wake(moment);
  if (!run.check.expected.explodes) step_end_of_run(moment, dt_s);
  run.last = now;
  run.t_s += dt_s;
  return out;
}

namespace {

TraceRow result_row(int shot, double t_s) {
  TraceRow r;
  r.shot = shot;
  r.t_s = t_s;
  r.kind = "result";
  r.name = "none";
  return r;
}

std::string verdict(const std::string& mismatch) {
  return mismatch.empty() ? " [check: ok]" : " [check: MISMATCH: " + mismatch + "]";
}

}  // namespace

std::vector<TraceRow> end_rows(int shot, const Plan& plan, const RunState& run,
                               const Ending& ending) {
  std::vector<TraceRow> rows;
  TraceRow r = result_row(shot, run.t_s);
  const bool blast = exploded(run, ending);
  if (blast) {
    r.kind = "did";
    r.name = "exploded";
    r.detail = where(run.last) + (std::isinf(ending.nearest_ship_m)
                                      ? std::string(", no ship anywhere")
                                      : text(", %.0f m from a ship", ending.nearest_ship_m));
    rows.push_back(r);
    r.kind = "result";
  }
  // What came about, not what was planned.
  const LaunchFaultRule* const launch = rule_of(plan.launch);
  std::vector<std::string> faults;
  if (launch && !run.fault_dropped && (run.fault_begun || !launch->waits))
    faults.push_back(launch->name);
  if (run.dud) faults.push_back(kDudName);
  if (run.set_off_by) faults.push_back(run.set_off_by);
  r.name = faults.empty() ? "none" : faults.front();
  for (std::size_t i = 1; i < faults.size(); ++i) r.name += "+" + faults[i];
  r.detail = (!run.launched       ? "never launched"
              : blast             ? "exploded: " + where(run.last)
              : !ending.by_itself ? "removed by the game: " + where(run.last)
              : run.stopped       ? "sank: " + where(run.last)
                                  : "ran aground: " + where(run.last)) +
             verdict(mismatch_at_end(plan, run, ending));
  rows.push_back(r);
  return rows;
}

TraceRow refused_row(int shot, int answer) {
  TraceRow r = result_row(shot, 0);
  r.detail = text("refused by the game, answer %d", answer) + verdict("");
  return r;
}

TraceRow launch_failure_row(int shot, float blocked_s) {
  TraceRow r = result_row(shot, 0);
  r.name = kLaunchFailure.name;
  r.detail = text("refused, and this torpedo can't be fired for %.0f s of game time", blocked_s) +
             verdict("");
  return r;
}

TraceRow blocked_row(int tube, int left_s) {
  TraceRow r;
  r.kind = "note";
  r.name = "blocked";
  r.detail = text("tube %d: order refused, this torpedo can't be fired for another %d s of game "
                  "time", tube, left_s);
  return r;
}

TraceRow other_mode_row(std::int32_t game_mode) {
  const char* const why = game_mode == 1   ? "multiplayer"
                          : game_mode == 2 ? "replay"
                          : game_mode == 3 ? "loading a save"
                                           : nullptr;
  TraceRow r;
  r.kind = "note";
  r.name = "game_mode";
  r.detail = std::string("order left alone: ") +
             (why ? why : text("unknown game mode, %d", static_cast<int>(game_mode)));
  return r;
}

float distance_to_hull_m(Point from, const Ship& ship) {
  const float x = from.x - ship.centre.x, z = from.z - ship.centre.z;
  const float half = ship.length_m / 2;
  const float along = std::clamp(x * ship.ahead.x + z * ship.ahead.z, -half, half);
  return std::hypot(x - along * ship.ahead.x, z - along * ship.ahead.z);
}

}  // namespace torpedo_faults
}  // namespace ape
