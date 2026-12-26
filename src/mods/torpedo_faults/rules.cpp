#include "mods/torpedo_faults/rules.hpp"

namespace ape {
namespace torpedo_faults {

namespace {

bool homing_or_contact_homing(TorpedoType t) {
  return t == TorpedoType::T4 || t == TorpedoType::T5 || t == TorpedoType::T11;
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

bool launch_fault_named(const std::string& name, LaunchFault& out) {
  if (name == "none") {
    out = LaunchFault::None;
    return true;
  }
  for (const LaunchFaultRule& r : kLaunchFaults)
    if (name == r.name) {
      out = r.fault;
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

Plan order_shot(const Settings& settings, std::uint32_t seed, int shot,
                const ShotInputs& in, const LaunchFault* forced) {
  Plan plan;
  if (!in.dud_torpedoes_on) return plan;
  for (const LaunchFaultRule& r : kLaunchFaults) {
    double pct = settings.*r.group ? r.pct(in) * settings.multiplier : 0;
    if (pct > 100) pct = 100;
    plan.chances.push_back({r.fault, pct});
  }
  if (forced) {
    plan.forced = true;
    plan.launch = *forced;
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
  r.detail = text("type=%s tube=%d salvo=%d set_m=%.1f dud_torpedoes=%s",
                  type_name(in.type), in.tube, salvo, in.set_depth_m,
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
  return rows;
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
    out.writes.push_back({Field::StockDudChances, 0});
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
  } else if (!run.stopped && now.speed_kn <= 0) {
    run.stopped = true;
    r.name = "stopped";
    r.detail = where(now);
    out.rows.push_back(r);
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
  r.detail = !run.launched ? "never launched"
             : (run.stopped ? "gone after stopping: " : "gone while running: ") + where(run.last);
  return r;
}

}  // namespace torpedo_faults
}  // namespace ape
