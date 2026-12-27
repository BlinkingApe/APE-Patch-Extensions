#include "mods/torpedo_faults/trace.hpp"

#include <cstdarg>
#include <cstdio>

namespace ape {
namespace torpedo_faults {

namespace {

// A tab or a line break inside a field would break the table.
std::string field(std::string s) {
  for (char& c : s)
    if (c == '\t' || c == '\r' || c == '\n') c = ' ';
  return s;
}

}  // namespace

std::string text(const char* fmt, ...) {
  char buf[512];
  va_list args;
  va_start(args, fmt);
  std::vsnprintf(buf, sizeof buf, fmt, args);
  va_end(args);
  return buf;
}

std::string table_header() {
  return "shot\tt_s\tkind\tname\tchance_pct\trolled\thappened\tdetail\n";
}

std::string table_line(const TraceRow& r) {
  return text("%d\t%.2f\t", r.shot, r.t_s) + r.kind + "\t" + field(r.name) + "\t" +
         field(r.chance_pct) + "\t" + field(r.rolled) + "\t" + field(r.happened) + "\t" +
         field(r.detail) + "\n";
}

}  // namespace torpedo_faults
}  // namespace ape
