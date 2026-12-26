#include "mods/torpedo_faults/text_file.hpp"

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

void parse_force(const std::string& value, ParsedText& out) {
  out.options.force.clear();
  if (value.empty()) return;
  for (const std::string& entry : split(value, ',')) {
    Forced faults;
    for (const std::string& name : split(lower(entry), '+'))
      if (!add_fault_named(name, faults)) {
        out.notes.push_back("ForceFaults: '" + entry + "' can't be forced: '" + name +
                            "' is unknown or a second launch fault; that shot gets none");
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
    if (eq == std::string::npos || section != "trace" ||
        !parse_trace_key(lower(key), value, out))
      out.notes.push_back("'" + line + "' in section [" + section + "] is unknown; ignored");
  }
  if (!out.options.trace && !out.options.force.empty())
    out.notes.push_back("ForceFaults works only with FaultTrace=1; ignored");
  return out;
}

}  // namespace torpedo_faults
}  // namespace ape
