#ifndef APE_MODS_TORPEDO_FAULTS_REPORT_HPP
#define APE_MODS_TORPEDO_FAULTS_REPORT_HPP

// The Fault Trace's report, for people: one block per shot, with the same data as the
// table. And what both files begin with.

#include <cstdint>
#include <string>
#include <vector>

#include "mods/torpedo_faults/settings.hpp"
#include "mods/torpedo_faults/shot_table.hpp"
#include "mods/torpedo_faults/text_file.hpp"
#include "mods/torpedo_faults/trace.hpp"

namespace ape {
namespace torpedo_faults {

// What holds for every shot of one game start.
struct Session {
  std::string version;  // APE's
  std::string started;  // date and time
  Settings settings{};
  TextOptions options;
  std::uint32_t seed = 0;  // the one in use
};

// "multiplier=1.00 course=1 ..."
std::string settings_text(const Settings& s);

std::vector<TraceRow> session_rows(const Session& session);
std::string report_header(const Session& session);

// A shot that is over: its last row is the result.
std::string report_block(const Shot& shot, const Settings& settings);

// A note that belongs to no shot.
std::string report_note(const TraceRow& row);

}  // namespace torpedo_faults
}  // namespace ape

#endif  // APE_MODS_TORPEDO_FAULTS_REPORT_HPP
