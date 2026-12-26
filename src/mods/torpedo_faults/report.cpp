#include "mods/torpedo_faults/report.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace ape {
namespace torpedo_faults {

namespace {

constexpr char kIndent[] = "            ";  // under the text after a label

bool is(const TraceRow& r, const char* kind) { return std::strcmp(r.kind, kind) == 0; }

std::string spaced(std::string name) {
  std::replace(name.begin(), name.end(), '_', ' ');
  return name;
}

// "dead_torpedo+dud" reads "dead torpedo, then dud".
std::string story(const std::string& faults) {
  if (faults == "none") return "no fault";
  std::string out;
  for (const char c : faults)
    if (c == '+')
      out += ", then ";
    else
      out += c;
  return spaced(out);
}

// The first line of a part gets its label, the others are indented as far.
class Part {
 public:
  Part(std::string& out, const char* label) : out_(out), label_(label) {}
  void line(const std::string& s) {
    out_ += (first_ ? text("  %-9s ", label_) : std::string(kIndent)) + s + "\n";
    first_ = false;
  }

 private:
  std::string& out_;
  const char* label_;
  bool first_ = true;
};

std::string event(const TraceRow& r) {
  std::string s = text("%8.1f s  ", r.t_s) + r.name + ": ";
  if (!is(r, "roll")) return s + r.detail;
  s += "chance " + r.chance_pct + "%, rolled " + r.rolled + " -> " +
       (r.happened == "yes" ? "YES" : r.happened);
  return r.detail.empty() ? s : s + "   (" + r.detail + ")";
}

std::string launch_summary(const Plan& plan) {
  if (plan.forced) return std::string("forced -> ") + name_of(plan.launch);
  double all = 0;
  for (const LaunchChance& c : plan.chances) all += c.pct;
  return text("rolled %.2f, faults cover 0 to %.2f -> %s", plan.rolled, all, name_of(plan.launch));
}

}  // namespace

std::string settings_text(const Settings& s) {
  return text("multiplier=%.2f course=%u depth=%u pistol=%u pattern=%u propulsion=%u",
              s.multiplier, s.course, s.depth, s.pistol, s.pattern, s.propulsion);
}

std::vector<TraceRow> session_rows(const Session& session) {
  std::vector<TraceRow> rows;
  const auto note = [&](const char* name, const std::string& detail) {
    TraceRow r;
    r.kind = "note";
    r.name = name;
    r.detail = detail;
    rows.push_back(r);
  };
  const std::string rates = changed_rates(session.options.rates);
  note("version", "APE " + session.version);
  note("settings", settings_text(session.settings));
  note("rates", rates.empty() ? "built in" : rates);
  note("force_faults", session.options.force_text.empty() ? "no" : session.options.force_text);
  note("seed", text("%u", session.seed));
  return rows;
}

std::string report_header(const Session& session) {
  std::string out = "Fault Trace, " + session.started + "\n";
  for (const TraceRow& r : session_rows(session))
    out += text("  %-13s ", r.name.c_str()) + r.detail + "\n";
  return out + "\n";
}

std::string report_block(const Shot& shot, const Settings& settings) {
  const ShotInputs& in = shot.in;
  const Plan& plan = shot.plan;
  std::string out = text("=== SHOT %d  %s, tube %d, salvo %d, %04d-%02d-%02d ", shot.number,
                         type_name(in.type), in.tube, shot.salvo, in.date.year, in.date.month,
                         in.date.day);
  out += std::string(out.size() < 65 ? 65 - out.size() : 3, '=') + "\n";

  Part inputs(out, "Inputs");
  inputs.line(text("%s pistol, set %.1f m, %.0f kn, wind %.1f m/s, %.1f %c, multiplier %.1f",
                   in.magnetic ? "magnetic" : "impact", in.set_depth_m, in.speed_kn, in.wind_ms,
                   std::fabs(in.latitude_deg), in.latitude_deg < 0 ? 'S' : 'N',
                   settings.multiplier));
  for (const TraceRow& r : shot.ordered)
    if (is(r, "note")) inputs.line(r.name + ": " + r.detail);

  Part standing(out, "Standing");
  for (const TraceRow& r : shot.ordered)
    if (is(r, "standing"))
      standing.line(r.name + " " + (r.chance_pct == "off" ? r.chance_pct : r.detail));

  if (!plan.chances.empty()) {
    Part launch(out, "Launch");
    launch.line(launch_summary(plan));
    double upto = 0;
    for (const LaunchChance& c : plan.chances) {
      const double from = upto;
      upto += c.pct;
      launch.line(text("%-16s ", name_of(c.fault)) +
                  (c.off ? "    off" : text("%6.2f%%  %6.2f - %5.2f", c.pct, from, upto)) +
                  (c.fault == plan.launch ? "   <<<" : ""));
    }
  }

  // Rolled in advance; they show only if the case arises.
  Part rolls(out, "Rolls");
  for (const TraceRow& r : shot.ordered)
    if (is(r, "roll"))
      rolls.line(r.name + ": " +
                 (r.chance_pct == "off" ? "off, " : (r.rolled == "forced" ? "" : "rolled ") +
                                                        r.rolled + " -> ") +
                 r.detail +
                 (r.chance_pct.empty() || r.chance_pct == "off" ? "" : " (" + r.chance_pct + "%)"));

  for (const TraceRow& r : shot.events)
    if (is(r, "result"))
      out += text("  %-9s ", "RESULT") + story(r.name) + ": " + r.detail + "\n";
    else
      out += event(r) + "\n";
  return out + "\n";
}

std::string report_note(const TraceRow& row) {
  return "--- " + row.name + ": " + row.detail + "\n\n";
}

}  // namespace torpedo_faults
}  // namespace ape
