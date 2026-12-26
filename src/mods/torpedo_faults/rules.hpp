#ifndef APE_MODS_TORPEDO_FAULTS_RULES_HPP
#define APE_MODS_TORPEDO_FAULTS_RULES_HPP

// Torpedo faults' rules (.scratch/torpedo-faults/PRD.md): what goes wrong with a
// shot, and what that does to the torpedo while it runs.
//
// Pure: no Windows calls, no game memory, no files. Two entry points: order_shot()
// when a shot is ordered, step() in every simulation step of its run. The game side
// (src/ape_act/torpedo_faults.cpp) feeds them and does what they return.
//
// Units here are metres, seconds and knots; the game side converts.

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
// The other way round. False when there is no fault of that name.
bool launch_fault_named(const std::string& name, LaunchFault& out);

// -- Random numbers ----------------------------------------------------------

// A value in [0, 100) that depends only on the seed, the shot's number and what
// it is for. So shots don't influence each other, and a roll added later changes
// none of the others.
double roll_pct(std::uint32_t seed, int shot, const char* purpose);

// -- When a shot is ordered --------------------------------------------------

struct ShotInputs {
  TorpedoType type = TorpedoType::T1;
  int tube = 1;                  // as the player counts them, from 1
  float set_depth_m = 0;
  bool dud_torpedoes_on = true;  // the game's realism option; off = no faults
};

struct LaunchChance {
  LaunchFault fault;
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
};

// `forced` is the tester's choice for this shot, or null to roll.
Plan order_shot(const Settings& settings, std::uint32_t seed, int shot,
                const ShotInputs& in, const LaunchFault* forced);

// The trace rows for an order: its inputs, then each Launch Fault.
std::vector<TraceRow> order_rows(int shot, int salvo, const ShotInputs& in,
                                 const Plan& plan);

// -- When a torpedo runs -----------------------------------------------------

struct TorpedoState {
  float run_m = 0;
  float speed_kn = 0;
  float depth_m = 0;
};

enum class Field {
  // The game's own failures: the chances of a dud by impact angle, and the
  // magnetic pistol's sensitivity to waves.
  StockDudChances,
  StockWaveSensitivity,
  RangeM,
};

struct Write {
  Field field;
  float value;
};

// What a shot's torpedo has done so far.
struct RunState {
  bool launched = false;
  bool stopped = false;
  double t_s = 0;
  TorpedoState last;
};

struct StepResult {
  std::vector<Write> writes;
  std::vector<TraceRow> rows;
};

// One step of a torpedo that has a plan; `dt_s` is the step's length. The first
// one switches the game's own failures off, whatever the plan.
StepResult step(int shot, const Plan& plan, RunState& run, const TorpedoState& now,
                float dt_s);

// The trace's last row for a shot, when its torpedo is gone.
TraceRow result_row(int shot, const Plan& plan, const RunState& run);

}  // namespace torpedo_faults
}  // namespace ape

#endif  // APE_MODS_TORPEDO_FAULTS_RULES_HPP
