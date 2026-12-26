#include "mods/torpedo_faults/rules.hpp"

#include <cmath>
#include <tuple>

namespace ape {
namespace torpedo_faults {

namespace {

bool homing_or_contact_homing(TorpedoType t) {
  return t == TorpedoType::T4 || t == TorpedoType::T5 || t == TorpedoType::T11;
}

// "Early" in the rate tables: up to 31 May 1940.
bool early(const Date& d) {
  return std::tie(d.year, d.month, d.day) < std::make_tuple(1940, 6, 1);
}

// Every chance goes through here with its fault's group, so the player's rate and
// groups hold for all of them.
double with_settings(double pct, const Settings& s, std::uint32_t Settings::*group) {
  pct = s.*group ? pct * s.multiplier : 0;
  return pct > 100 ? 100 : pct;
}

// -- The Launch Faults' chances, in percent before the multiplier ------------

double dead_torpedo_pct(const ShotInputs& in) {
  return homing_or_contact_homing(in.type) ? 0.9 : 3.0;
}

struct LaunchFaultRule {
  LaunchFault fault;
  const char* name;
  std::uint32_t Settings::*group;
  double (*pct)(const ShotInputs&);
};

// One line per Launch Fault, in the order their shares of the roll are laid out.
constexpr LaunchFaultRule kLaunchFaults[] = {
    {LaunchFault::DeadTorpedo, "dead_torpedo", &Settings::propulsion, dead_torpedo_pct},
};

constexpr bool every_launch_fault_has_a_group() {
  for (const LaunchFaultRule& r : kLaunchFaults)
    if (r.group == nullptr) return false;
  return true;
}
static_assert(every_launch_fault_has_a_group(), "a Launch Fault without a group");

// -- Duds --------------------------------------------------------------------

constexpr char kDudName[] = "dud";

// Before the multiplier. Empty for a type that has no duds.
std::vector<DudChance> dud_chances(const ShotInputs& in) {
  if (homing_or_contact_homing(in.type) || in.type == TorpedoType::T7) return {};
  if (early(in.date)) return {{10, 100}, {21, 75}, {50, 33}, {kEveryAngle, 5}};
  return {{6, 100}, {10, 50}, {kEveryAngle, 0.5}};
}

void order_dud(const Settings& settings, std::uint32_t seed, int shot, const ShotInputs& in,
               const Forced* forced, Plan& plan) {
  plan.dud_chances = dud_chances(in);
  if (plan.dud_chances.empty()) {
    plan.forced_dud_impossible = forced && forced->dud;
    return;
  }
  for (DudChance& c : plan.dud_chances) c.pct = with_settings(c.pct, settings, &Settings::pistol);
  if (forced) {
    plan.fails_below_deg = forced->dud ? kEveryAngle : 0;
    return;
  }
  plan.dud_rolled = roll_pct(seed, shot, kDudName);
  for (const DudChance& c : plan.dud_chances)
    if (plan.dud_rolled < c.pct) plan.fails_below_deg = c.below_deg;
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

// splitmix64's finaliser: every input bit reaches every output bit.
std::uint64_t mix(std::uint64_t x) {
  x = (x ^ (x >> 30)) * 0xBF58476D1CE4E5B9ull;
  x = (x ^ (x >> 27)) * 0x94D049BB133111EBull;
  return x ^ (x >> 31);
}

std::string where(const TorpedoState& s) {
  return text("run %.1f m, depth %.1f m, %.1f kn", s.run_m, s.depth_m, s.speed_kn);
}

}  // namespace

const char* name_of(LaunchFault fault) {
  for (const LaunchFaultRule& r : kLaunchFaults)
    if (r.fault == fault) return r.name;
  return "none";
}

bool add_fault_named(const std::string& name, Forced& to) {
  if (name == "none") return true;
  if (name == kDudName) {
    to.dud = true;
    return true;
  }
  if (to.launch != LaunchFault::None) return false;
  for (const LaunchFaultRule& r : kLaunchFaults)
    if (name == r.name) {
      to.launch = r.fault;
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
                const ShotInputs& in, const Forced* forced) {
  Plan plan;
  if (!in.dud_torpedoes_on) return plan;
  order_dud(settings, seed, shot, in, forced, plan);
  for (const LaunchFaultRule& r : kLaunchFaults)
    plan.chances.push_back({r.fault, with_settings(r.pct(in), settings, r.group)});
  shrink_to_100(plan.chances);
  if (forced) {
    plan.forced = true;
    plan.launch = forced->launch;
    return plan;
  }
  plan.rolled = roll_pct(seed, shot, "launch");
  double upto = 0;
  for (const LaunchChance& c : plan.chances) {
    upto += c.pct;
    if (plan.rolled < upto) {
      plan.launch = c.fault;
      break;
    }
  }
  return plan;
}

std::vector<TraceRow> order_rows(int shot, int salvo, const ShotInputs& in,
                                 const Plan& plan) {
  std::vector<TraceRow> rows;
  TraceRow r;
  r.shot = shot;
  r.kind = "input";
  r.name = "order";
  r.detail = text("type=%s tube=%d salvo=%d set_m=%.1f date=%04d-%02d-%02d dud_torpedoes=%s",
                  type_name(in.type), in.tube, salvo, in.set_depth_m, in.date.year,
                  in.date.month, in.date.day,
                  in.dud_torpedoes_on ? "on" : "off");
  rows.push_back(r);
  if (!in.dud_torpedoes_on) {
    r.kind = "note";
    r.name = "no_faults";
    r.detail = "the game's 'Dud torpedoes' option is off";
    rows.push_back(r);
    return rows;
  }
  for (const LaunchChance& c : plan.chances) {
    TraceRow l;
    l.shot = shot;
    l.kind = "launch";
    l.name = name_of(c.fault);
    l.chance_pct = text("%.2f", c.pct);
    l.rolled = plan.forced ? "forced" : text("%.2f", plan.rolled);
    l.happened = c.fault == plan.launch ? "yes" : "no";
    rows.push_back(l);
  }
  if (plan.forced_dud_impossible) {
    TraceRow n;
    n.shot = shot;
    n.kind = "note";
    n.name = "not_possible";
    n.detail = text("%s forced, but a %s has none", kDudName, type_name(in.type));
    rows.push_back(n);
  }
  if (!plan.dud_chances.empty()) {
    TraceRow d;
    d.shot = shot;
    d.kind = "roll";
    d.name = kDudName;
    d.rolled = plan.forced ? "forced" : text("%.2f", plan.dud_rolled);
    d.detail = plan.fails_below_deg >= kEveryAngle ? "fails at every angle"
               : plan.fails_below_deg > 0
                   ? text("fails if it hits below %.0f degrees", plan.fails_below_deg)
                   : "never fails";
    const char* before = " (below ";
    for (const DudChance& c : plan.dud_chances) {
      d.detail += text("%s%.0f: %.2f%%", before, c.below_deg, c.pct);
      before = ", ";
    }
    d.detail += ")";
    rows.push_back(d);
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
  if (!run.launched) {
    run.launched = true;
    out.writes.push_back({Field::FailsBelowDeg, plan.fails_below_deg});
    out.writes.push_back({Field::StockWaveSensitivity, 0});
    r.name = "launched";
    r.detail = where(now);
    out.rows.push_back(r);
    if (plan.launch == LaunchFault::DeadTorpedo) {
      // Out of range from the start: the game stops the motor, and the torpedo
      // coasts and sinks.
      out.writes.push_back({Field::RangeM, 0});
      r.name = name_of(plan.launch);
      r.detail = "range set to 0 m";
      out.rows.push_back(r);
    }
  } else {
    r.detail = where(now);
    if (now.touched) {
      // A hard hit takes the pistol away in the same step, so the step before
      // counts too. Not armed yet: the game's rule, and no dud.
      const bool dud = plan.fails_below_deg > 0 && (now.armed || run.last.armed);
      // After a soft one the pistol stays, and the torpedo can hit again.
      if (dud) out.writes.push_back({Field::FailsBelowDeg, kEveryAngle});
      r.name = dud && !run.dud ? kDudName : "contact";
      out.rows.push_back(r);
      run.dud = run.dud || dud;
    }
    if (!run.stopped && now.speed_kn <= 0) {
      run.stopped = true;
      r.name = "stopped";
      out.rows.push_back(r);
    }
  }
  run.last = now;
  run.t_s += dt_s;
  return out;
}

TraceRow result_row(int shot, const Plan& plan, const RunState& run) {
  TraceRow r;
  r.shot = shot;
  r.t_s = run.t_s;
  r.kind = "result";
  r.name = name_of(plan.launch);
  if (run.dud) r.name = plan.launch == LaunchFault::None ? kDudName : r.name + "+" + kDudName;
  r.detail = !run.launched ? "never launched"
             : (run.stopped ? "gone after stopping: " : "gone while running: ") + where(run.last);
  return r;
}

}  // namespace torpedo_faults
}  // namespace ape
