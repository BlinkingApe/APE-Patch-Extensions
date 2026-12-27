#ifndef APE_MODS_TORPEDO_FAULTS_LAUNCH_FAULT_HPP
#define APE_MODS_TORPEDO_FAULTS_LAUNCH_FAULT_HPP

// What a Launch Fault is made of. Private to the rules.
//
// To add one:
//   1. its chances and their keys in rates.hpp;
//   2. a file here with its LaunchFaultRule, like dead_torpedo.cpp, and that file in
//      CMakeLists.txt;
//   3. its name in the enum LaunchFault (rules.hpp), and its rule below and in
//      kLaunchFaults (rules.cpp).
// Circling, turning, hunting and snaking are in movements.hpp, for any fault.
// The roll, the text file, ForceFaults, both trace files and the self-check then
// know it. The fault's own part of the self-check is what it sets in Expected.

#include <array>
#include <cstdint>
#include <optional>
#include <string>

#include "mods/torpedo_faults/rules.hpp"

namespace ape {
namespace torpedo_faults {

struct Chance {
  double pct;       // before the multiplier
  std::string why;  // for the trace, when a rule changed the chance from the table's
};

// One of the ways a fault can show itself.
struct Form {
  const char* name;
  int parts;  // its share: parts out of all the forms' parts
};
constexpr int kMaxForms = 4;
using Forms = std::array<Form, kMaxForms>;  // unused ones at the end have no parts

// The form a roll from 0 to 100 gives, and the one with this name; -1 if none.
int form_at(const Forms& forms, double rolled_pct);
int form_named(const Forms& forms, const std::string& name);

// Rolled for this shot, evenly spread from `low` to `high`. The same purpose always
// gives the same value.
float rolled_between(const Plan& plan, const char* purpose, float low, float high);

// One step, as a fault sees it.
struct Moment {
  const Plan& plan;
  const TorpedoState& now;
  RunState& run;  // run.check.expected is the fault's to change
  StepResult& out;
  bool first;     // the torpedo has just been launched

  void write(Field field, float value) { out.writes.push_back({field, value}); }
  // From now on it steers to this depth, and the self-check expects it there, give or
  // take the tolerance.
  void go_to_depth(float depth_m, float tolerance_m = kDepthTolerance);
  // From now on it steers this much deeper than it did; less than 0 = shallower,
  // but never above 1 m. Returns the change, which that limit can have made smaller.
  float go_deeper(float by_m);
  // It explodes within this step, armed or not and whatever its pistol, and the
  // self-check expects that. Nothing comes after it: the game destroys the torpedo.
  void explode();
  // A row for the trace: what the fault has just done.
  void did(const char* name, const std::string& detail);
  // Rolls a Situational Fault, now that the torpedo has got that far, with its row for
  // the trace. A shot with forced faults isn't rolled: then `forced` is the answer.
  bool roll(const char* name, double pct, bool forced, const std::string& detail);
};

struct LaunchFaultRule {
  LaunchFault fault;
  const char* name;
  std::uint32_t Settings::*group;
  // Nothing if it can't happen to this type of torpedo.
  std::optional<Chance> (*chance)(const ShotInputs&, const Rates&);
  // Every step while the torpedo runs, until it hits something or stops.
  void (*step)(Moment&);
  Forms forms;
  // It begins at a point on the way, and run.fault_begun says so. Until then the
  // torpedo has no fault, and one that is gone by then never had it.
  bool waits = false;
  // Whether this type can show that form; null = every type can show all of them.
  bool (*has_form)(TorpedoType type, int form) = nullptr;
};

extern const LaunchFaultRule kCircularRun;
extern const LaunchFaultRule kTurnsBack;
extern const LaunchFaultRule kVeersOff;
extern const LaunchFaultRule kHomingFailure;
extern const LaunchFaultRule kErraticRun;
extern const LaunchFaultRule kSurfaceRunner;
extern const LaunchFaultRule kTooDeep;
extern const LaunchFaultRule kPremature;
extern const LaunchFaultRule kProgramFailure;
extern const LaunchFaultRule kDeadTorpedo;
extern const LaunchFaultRule kLaunchFailure;
extern const LaunchFaultRule kStopsEarly;

// A chance after the player's settings: every chance goes through here with its fault's
// group, so the rate and the groups hold for all of them.
double with_settings(double pct, const Settings& settings, std::uint32_t Settings::*group);

constexpr float kMetresPerSecondPerKnot = 0.515f;  // the game's own

// The columns of the PRD's rate tables.
// Early is up to 31 May 1940, Late from 1 February 1942.
enum class Column { Early, Middle, Late, Homing, T4 };
Column column_of(const ShotInputs& in);
// The chance from this torpedo's column. An empty one means that it can't happen to it.
std::optional<Chance> chance_by_column(const ShotInputs& in, std::optional<double> early,
                                       std::optional<double> middle, std::optional<double> late,
                                       std::optional<double> homing, std::optional<double> t4);
bool is_g7a(TorpedoType type);  // T I, FAT I and LUT I
bool is_g7e(TorpedoType type);  // T II, T III, FAT II and LUT II
bool is_lut(TorpedoType type);
bool has_pattern(TorpedoType type);  // FAT and LUT
// A G7a on the fastest of its three speeds, 44 knots.
bool g7a_fast(TorpedoType type, float speed_kn);
bool g7a_fast(const ShotInputs& in);

// Wind above 10 m/s.
bool rough(const ShotInputs& in);

// Dates that rates change on: whether it is that day or later.
bool from(const Date& date, int year, int month, int day);

}  // namespace torpedo_faults
}  // namespace ape

#endif  // APE_MODS_TORPEDO_FAULTS_LAUNCH_FAULT_HPP
