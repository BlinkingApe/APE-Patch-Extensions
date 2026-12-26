#ifndef APE_MODS_TORPEDO_FAULTS_RULES_HPP
#define APE_MODS_TORPEDO_FAULTS_RULES_HPP

// Torpedo faults' rules (.scratch/torpedo-faults/PRD.md): what goes wrong with a
// shot, and what that does to the torpedo while it runs.
//
// Pure: no Windows calls, no game memory, no files. Two entry points: order_shot()
// when a shot is ordered, step() in every simulation step of its run. The game side
// (src/ape_act/torpedo_faults.cpp) feeds them and does what they return.
//
// Units here are metres, seconds, knots and degrees; the game side converts.

#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include "mods/torpedo_faults/settings.hpp"
#include "mods/torpedo_faults/trace.hpp"

namespace ape {
namespace torpedo_faults {

// The game's own torpedo type numbers.
enum class TorpedoType : int {
  T1 = 0, Fat1 = 1, T2 = 2, T3 = 3, Fat2 = 4, T4 = 5, T5 = 6, Lut1 = 7, Lut2 = 8,
  T11 = 9, T7 = 10,
};

// Launch Faults: settled when the shot is ordered, at most one per torpedo.
enum class LaunchFault { None, DeadTorpedo };

// The name used in the trace and the text file; "none" for None.
const char* name_of(LaunchFault fault);

// What a tester chose for one shot: exactly these faults and no others.
struct Forced {
  LaunchFault launch = LaunchFault::None;
  bool dud = false;
};

// Adds the fault of that name; "none" adds nothing. False when it can't be added:
// no fault has that name, or there is a Launch Fault already.
bool add_fault_named(const std::string& name, Forced& to);

// -- Random numbers ----------------------------------------------------------

// A value in [0, 100) that depends only on the seed, the shot's number and what
// it is for. So shots don't influence each other, and a roll added later changes
// none of the others.
double roll_pct(std::uint32_t seed, int shot, const char* purpose);

// -- When a shot is ordered --------------------------------------------------

struct Date {
  int year = 0;
  int month = 0;
  int day = 0;
};

struct ShotInputs {
  TorpedoType type = TorpedoType::T1;
  int tube = 1;                  // as the player counts them, from 1
  float set_depth_m = 0;
  Date date;
  bool dud_torpedoes_on = true;  // the game's realism option; off = no faults
};

struct LaunchChance {
  LaunchFault fault;
  double pct;
};

// At most one Launch Fault happens, so together their chances can't pass 100%:
// beyond that they all shrink in proportion.
void shrink_to_100(std::vector<LaunchChance>& chances);

// The size of a Standing Error after the player's settings. Every torpedo has it,
// so the rate can't make it more common: below 1 it shrinks the size, above 1 it
// changes nothing. 0 with its group off.
float standing_error(float size, const Settings& settings, std::uint32_t Settings::*group);

// Fails on hitting below this angle: every hit fails.
constexpr float kEveryAngle = 90;

struct DudChance {
  float below_deg;  // the impact angle; 90 is a square hit
  double pct;
};

// What will go wrong with one shot. Settled at the order and never changed.
struct Plan {
  LaunchFault launch = LaunchFault::None;
  // How it came about, for the trace: every Launch Fault the roll covered, in
  // the order their shares were laid end to end from 0.
  std::vector<LaunchChance> chances;
  double rolled = 0;
  bool forced = false;

  // Duds. The angle isn't known before the hit, so the one roll is made at the
  // order and turned into the angle below which this torpedo fails; 0 = it never
  // does. That works because a chance never rises with the angle.
  std::vector<DudChance> dud_chances;  // empty = this type has no duds
  double dud_rolled = 0;
  float fails_below_deg = 0;
  bool forced_dud_impossible = false;  // a dud was forced on a type that has none
};

// `forced` is the tester's choice for this shot, or null to roll.
Plan order_shot(const Settings& settings, std::uint32_t seed, int shot,
                const ShotInputs& in, const Forced* forced);

// The trace rows for an order: its inputs, each Launch Fault, then the dud.
std::vector<TraceRow> order_rows(int shot, int salvo, const ShotInputs& in,
                                 const Plan& plan);

// -- When a torpedo runs -----------------------------------------------------

struct TorpedoState {
  float run_m = 0;
  float speed_kn = 0;
  float depth_m = 0;
  bool armed = false;    // it has a pistol and is past the arming distance
  bool touched = false;  // it hit something since the last step and is still there
};

enum class Field {
  // All the pistol's dud chances: certain below this impact angle, none from
  // there on. 0 = never a dud; kEveryAngle = always one, a square hit included.
  FailsBelowDeg,
  // The game's own failure: the magnetic pistol's sensitivity to waves.
  StockWaveSensitivity,
  RangeM,
};

// How the game's pistol holds its dud chances. On contact it takes the first pair
// whose cosine isn't below the hit's, measured from square-on, and the torpedo
// fails by that pair's chance, from 0 to 1.
struct DudPair {
  float cosine;
  float chance;
};
// The pairs for Field::FailsBelowDeg.
std::array<DudPair, 3> dud_pairs(float fails_below_deg);

struct Write {
  Field field;
  float value;
};

// What a shot's torpedo has done so far.
struct RunState {
  bool launched = false;
  bool stopped = false;
  bool dud = false;
  double t_s = 0;
  TorpedoState last;
};

struct StepResult {
  std::vector<Write> writes;
  std::vector<TraceRow> rows;
};

// One step of a torpedo that has a plan; `dt_s` is the step's length. The first
// one replaces the game's own failures, whatever the plan.
StepResult step(int shot, const Plan& plan, RunState& run, const TorpedoState& now,
                float dt_s);

// The trace's last row for a shot, when its torpedo is gone.
TraceRow result_row(int shot, const Plan& plan, const RunState& run);

}  // namespace torpedo_faults
}  // namespace ape

#endif  // APE_MODS_TORPEDO_FAULTS_RULES_HPP
