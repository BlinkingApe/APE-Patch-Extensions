#ifndef APE_MODS_TORPEDO_FAULTS_TRACE_HPP
#define APE_MODS_TORPEDO_FAULTS_TRACE_HPP

// The Fault Trace's table: tab-separated, one row per check or event, for
// scripts. Pure: rows in, text out.

#include <string>

namespace ape {
namespace torpedo_faults {

struct TraceRow {
  int shot = 0;            // 0 = about the whole session
  double t_s = 0;          // since the torpedo was launched
  const char* kind = "";   // input, note, standing, launch, roll, did or result
  std::string name;
  std::string chance_pct;  // empty where it doesn't apply, like the next two
  std::string rolled;
  std::string happened;
  std::string detail;
};

// The table's first line, and one row of it, each with its newline.
std::string table_header();
std::string table_line(const TraceRow& row);

// printf into a string. Numbers always use a point: nothing here sets a locale.
std::string text(const char* fmt, ...);

}  // namespace torpedo_faults
}  // namespace ape

#endif  // APE_MODS_TORPEDO_FAULTS_TRACE_HPP
