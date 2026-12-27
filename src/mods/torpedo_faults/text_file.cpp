#include "mods/torpedo_faults/text_file.hpp"

#include <algorithm>
#include <charconv>
#include <cstddef>

namespace ape {
namespace torpedo_faults {

namespace {

std::string trimmed(const std::string& s) {
  const char* const blank = " \t\r";
  const std::size_t from = s.find_first_not_of(blank);
  if (from == std::string::npos) return "";
  return s.substr(from, s.find_last_not_of(blank) - from + 1);
}

std::string lower(std::string s) {
  for (char& c : s)
    if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
  return s;
}

// The pieces between separators, trimmed; always at least one.
std::vector<std::string> split(const std::string& s, char separator) {
  std::vector<std::string> out;
  std::size_t at = 0;
  for (;;) {
    const std::size_t next = s.find(separator, at);
    if (next == std::string::npos) break;
    out.push_back(trimmed(s.substr(at, next - at)));
    at = next + 1;
  }
  out.push_back(trimmed(s.substr(at)));
  return out;
}

bool whole_number(const std::string& s, std::uint32_t& out) {
  std::uint32_t v = 0;
  const char* const end = s.data() + s.size();
  const std::from_chars_result r = std::from_chars(s.data(), end, v);
  if (r.ec != std::errc() || r.ptr != end) return false;
  out = v;
  return true;
}

// From 0 to 100. The decimal sign is a point whatever Windows is set to.
bool percentage(const std::string& s, double& out) {
  double v = 0;
  const char* const end = s.data() + s.size();
  const std::from_chars_result r = std::from_chars(s.data(), end, v);
  if (r.ec != std::errc() || r.ptr != end || !(v >= 0 && v <= 100)) return false;
  out = v;
  return true;
}

void parse_force(const std::string& value, ParsedText& out) {
  out.options.force.clear();
  out.options.force_text = value;
  if (value.empty()) return;
  for (const std::string& entry : split(value, ',')) {
    Forced faults;
    for (const std::string& name : split(lower(entry), '+'))
      if (!add_fault_named(name, faults)) {
        out.notes.push_back("ForceFaults: '" + entry + "' can't be forced: '" + name +
                            "' is an unknown fault or form, or a second launch fault; that shot "
                            "gets none");
        faults = Forced();
        break;
      }
    out.options.force.push_back(faults);
  }
}

// False when the key isn't one of the trace section's.
bool parse_trace_key(const std::string& key, const std::string& value, ParsedText& out) {
  std::uint32_t n = 0;
  if (key == "faulttrace") {
    if (whole_number(value, n) && n <= 1)
      out.options.trace = n == 1;
    else
      out.notes.push_back("FaultTrace: '" + value + "' is not 0 or 1; ignored");
    return true;
  }
  if (key == "seed") {
    if (whole_number(value, n))
      out.options.seed = n;
    else
      out.notes.push_back("Seed: '" + value + "' is not a whole number from 0 to "
                          "4294967295; ignored");
    return true;
  }
  if (key == "forcefaults") {
    parse_force(value, out);
    return true;
  }
  return false;
}

// False when no chance has that key.
bool parse_rate(const std::string& key, const std::string& value, ParsedText& out) {
  for (const RateKey& k : kRateKeys) {
    if (key != k.key) continue;
    if (!percentage(value, out.options.rates.*k.pct))
      out.notes.push_back(std::string(k.key) + ": '" + value +
                          "' is not a number from 0 to 100, with a point; ignored");
    return true;
  }
  return false;
}

// One roll decides at every angle, so the rules hold a chance to the one before it.
void note_rising_duds(ParsedText& out) {
  constexpr const char* kBands[][4] = {
      {"dud_early_below_10", "dud_early_10_21", "dud_early_21_50", "dud_early_above_50"},
      {"dud_middle_below_6", "dud_middle_6_10", "dud_middle_above_10", nullptr},
      {"dud_late_below_6", "dud_late_6_10", "dud_late_above_10", nullptr}};
  const auto pct = [&](const char* key) {
    for (const RateKey& k : kRateKeys)
      if (std::string(key) == k.key) return out.options.rates.*k.pct;
    return 0.0;
  };
  for (const auto& bands : kBands) {
    double least = 100;
    for (const char* key : bands) {
      if (!key) break;
      if (pct(key) > least)
        out.notes.push_back(std::string(key) + ": higher than at a smaller angle; held to " +
                            text("%g", least));
      least = std::min(least, pct(key));
    }
  }
}

}  // namespace

const Forced* TextOptions::forced(int number) const {
  if (!trace || force.empty() || number < 1) return nullptr;
  const std::size_t i = static_cast<std::size_t>(number) - 1;
  return i < force.size() ? &force[i] : &force.back();
}

ParsedText parse_text_file(const std::string& content) {
  ParsedText out;
  std::string body = content;
  if (body.compare(0, 3, "\xEF\xBB\xBF") == 0) body.erase(0, 3);  // Notepad's UTF-8 mark
  std::string section;
  for (const std::string& raw : split(body, '\n')) {
    const std::string line = trimmed(raw.substr(0, raw.find(';')));  // ';' starts a comment
    if (line.empty()) continue;
    if (line.front() == '[' && line.back() == ']') {
      section = lower(trimmed(line.substr(1, line.size() - 2)));
      continue;
    }
    const std::size_t eq = line.find('=');
    const std::string key = trimmed(line.substr(0, eq));
    const std::string value = eq == std::string::npos ? "" : trimmed(line.substr(eq + 1));
    const bool known = eq != std::string::npos &&
                       (section == "trace"   ? parse_trace_key(lower(key), value, out)
                        : section == "rates" ? parse_rate(lower(key), value, out)
                                             : false);
    if (!known)
      out.notes.push_back("'" + line + "' in section [" + section + "] is unknown; ignored");
  }
  note_rising_duds(out);
  if (!out.options.trace && !out.options.force.empty())
    out.notes.push_back("ForceFaults works only with FaultTrace=1; ignored");
  return out;
}

}  // namespace torpedo_faults
}  // namespace ape
