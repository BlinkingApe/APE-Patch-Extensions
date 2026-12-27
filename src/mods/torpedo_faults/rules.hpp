#ifndef APE_MODS_TORPEDO_FAULTS_RULES_HPP
#define APE_MODS_TORPEDO_FAULTS_RULES_HPP

// Torpedo faults' rules (.scratch/torpedo-faults/PRD.md): what goes wrong with a
// shot, and what that does to the torpedo while it runs.
//
// Pure: no Windows calls, no game memory, no files. order_shot() is for when a shot
// is ordered, step() for every simulation step of its run, end_rows() for when its
// torpedo is gone. The game side (src/ape_act/torpedo_faults.cpp) feeds them and does
// what they return.
//
// Each Launch Fault is a file of its own in launch_faults/; launch_fault.hpp says how
// to add one.
//
// Units here are metres, seconds, knots and degrees; the game side converts.

#include <array>
#include <cstdint>
#include <limits>
#include <optional>
#include <string>
#include <vector>

#include "mods/torpedo_faults/pattern.hpp"
#include "mods/torpedo_faults/rates.hpp"
#include "mods/torpedo_faults/self_check.hpp"
#include "mods/torpedo_faults/settings.hpp"
#include "mods/torpedo_faults/trace.hpp"

namespace ape {
namespace torpedo_faults {

constexpr float kDegreesPerRadian = 57.2957795f;

// The game's own torpedo type numbers.
enum class TorpedoType : int {
  T1 = 0, Fat1 = 1, T2 = 2, T3 = 3, Fat2 = 4, T4 = 5, T5 = 6, Lut1 = 7, Lut2 = 8,
  T11 = 9, T7 = 10,
};

const char* type_name(TorpedoType type);  // as the player knows it: "T II"

// Launch Faults: settled when the shot is ordered, at most one per torpedo.
enum class LaunchFault {
  None,
  CircularRun,
  TurnsBack,
  VeersOff,
  HomingFailure,
  ErraticRun,
  SurfaceRunner,
  TooDeep,
  Premature,
  ProgramFailure,
  DeadTorpedo,
  LaunchFailure,
  StopsEarly
};

// The name used in the trace and the text file; "none" for None.
const char* name_of(LaunchFault fault);

// What a tester chose for one shot: exactly these faults and no others.
struct Forced {
  LaunchFault launch = LaunchFault::None;
  bool dud = false;
  int form = -1;  // of the launch fault; -1 = roll it
  bool no_keel_explosion = false;
  bool chain_explosion = false;  // if it is a premature, it sets off all it can
  bool end_of_run = false;
  bool wake_explosion = false;
};

// Adds the fault of that name; "none" adds nothing. A Launch Fault's name can be
// followed by ':' and one of its forms. False when it can't be added: no fault or
// form has that name, or there is a Launch Fault already.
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
  float speed_kn = 0;            // its speed setting, which can change until the launch
  bool magnetic = false;         // the pistol's setting; the alternative is impact
  Date date;
  int time_of_day_s = 0;
  float wind_ms = 0;
  float latitude_deg = 0;        // north is positive
  bool target_locked = false;    // without, the time to the target means nothing
  bool dud_torpedoes_on = true;  // the game's realism option; off = no faults
};

// One Launch Fault's share of the roll.
struct LaunchChance {
  LaunchFault fault;
  double pct;        // after the multiplier
  bool off = false;  // its group is switched off, and so it has no share
  std::string why;   // the rules that changed the chance; empty = none did
};

// An error that every torpedo it applies to has.
struct StandingError {
  const char* name;
  bool off = false;    // its group is switched off
  std::string detail;  // its size, and the range it came from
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

// What is off with every pattern.
struct PatternDrift {
  float deeper_m = 0;     // while it turns
  float heading_deg = 0;  // the whole pattern, to port
  float port_wider = 0;   // the part by which turns to port are wider: 0.1 = a tenth
};

// The rules that depend on a G7a's speed, as they are on the other side of the limit
// between 44 knots and its slower settings.
struct OtherSpeed {
  bool fast = false;  // that side
  bool magnetic_withdrawn = false;
  float depth_error_m = 0;
  std::string depth_detail;  // as in StandingError
};

// What will go wrong with one shot. Settled at the order and never changed.
struct Plan {
  // What roll_pct() takes, for whatever else a fault has to roll.
  std::uint32_t seed = 0;
  int shot = 0;
  TorpedoType type = TorpedoType::T1;

  LaunchFault launch = LaunchFault::None;
  int form = -1;  // which of the launch fault's forms; -1 = it has none
  // How it came about, for the trace: every Launch Fault the roll covered, in
  // the order their shares were laid end to end from 0. The ones that can't happen
  // to this type are left out.
  std::vector<LaunchChance> chances;
  double rolled = 0;
  bool forced = false;
  // Above 0 = the order is refused, and the torpedo can't be fired for this many
  // seconds of game time.
  float blocked_s = 0;
  // Faults that were forced but can't happen to this type, by name.
  std::vector<std::string> not_possible;

  std::vector<StandingError> standing;
  float depth_error_m = 0;  // positive is too deep
  PatternDrift drift;

  float set_depth_m = 0;      // as ordered
  float speed_kn = 0;         // as ordered
  bool runs_straight = true;  // no pattern and no homing
  bool target_locked = false;

  // The magnetic pistol doesn't work on this date: set to it, the torpedo still
  // explodes only on contact.
  bool magnetic_withdrawn = false;

  // The player can switch the speed until the launch. If that crosses the limit, this
  // holds there instead of magnetic_withdrawn and depth_error_m, by the same rolls. None =
  // it makes no difference.
  std::optional<OtherSpeed> other_speed;

  // Duds. The angle isn't known before the hit, so the one roll is made at the
  // order and turned into the angle below which this torpedo fails; 0 = it never
  // does. That works because a chance never rises with the angle.
  std::vector<DudChance> dud_chances;  // empty = this type has no duds
  double dud_rolled = 0;
  float fails_below_deg = 0;

  // Whether it won't explode under a ship, rolled in advance as well. Matters only if
  // it is set to magnetic. No chance = it can't happen to this type.
  std::optional<double> keel_pct;
  double keel_rolled = 0;
  bool no_keel_explosion = false;

  bool pistol_off = false;  // the group that both belong to is switched off

  // Exploding at the end of its range, rolled only there. The chance depends on what the
  // pistol counts as by then. None = it isn't rolled at all.
  struct EndOfRun {
    double magnetic_pct, impact_pct;
    bool forced;  // what the tester chose, if the shot's faults are forced
  };
  std::optional<EndOfRun> end_of_run;
  // The same for exploding in a ship's wake, rolled on entering the first one.
  struct Wake {
    double pct;
    bool forced;
  };
  std::optional<Wake> wake;
  // The same for each torpedo near this one, if this one is a premature.
  struct Chain {
    double pct;
    bool forced;
  };
  std::optional<Chain> chain;
};

// `forced` is the tester's choice for this shot, or null to roll.
Plan order_shot(const Settings& settings, std::uint32_t seed, int shot,
                const ShotInputs& in, const Forced* forced, const Rates& rates = Rates());

// The trace rows for an order: its inputs, the rules that changed a chance, the
// Standing Errors, each Launch Fault, then the rolls made in advance.
std::vector<TraceRow> order_rows(int shot, int salvo, const ShotInputs& in,
                                 const Plan& plan);

// -- When a torpedo runs -----------------------------------------------------

struct Point {
  float x = 0, z = 0;  // metres; z is north
};
struct Ship {
  Point centre;
  Point ahead;  // a vector of length 1
  float length_m = 0;
  const void* id = nullptr;  // the same in every step
  bool own_boat = false;
};
// From a point to the line along the middle of a ship's hull.
float distance_to_hull_m(Point from, const Ship& ship);

struct TorpedoState {
  float run_m = 0;
  float speed_kn = 0;
  float depth_m = 0;
  float set_depth_m = 0;
  float range_m = 0;
  float yaw_deg = 0;     // where it points
  float course_deg = 0;  // where it is steering to; port is positive in both
  float to_target_s = 0;  // until it is where its target should be, as calculated
  float arming_m = 0;     // its pistol works beyond this run
  bool magnetic = false;
  bool armed = false;    // it has a pistol and is past the arming distance
  bool touched = false;  // it hit something since the last step and is still there
  std::optional<Pattern> pattern;  // of a FAT or LUT
  Point at;
  std::optional<Point> own_boat;  // the player's; empty = there is none any more

  // Both filled in only when needs_ships() (wake.hpp) asks for them. The game's zero point
  // moves now and then, and every position with it.
  double origin_x_m = 0, origin_z_m = 0;
  std::vector<Ship> ships;  // at least those within kShipsWithinM of the torpedo
};
constexpr float kShipsWithinM = 1000;

// "run 262.6 m, depth 4.0 m, 30.0 kn", for the trace.
std::string where(const TorpedoState& s);

enum class Field {
  // All the pistol's dud chances: certain below this impact angle, none from
  // there on. 0 = never a dud; kEveryAngle = always one, a square hit included.
  FailsBelowDeg,
  Magnetic,  // the pistol's magnetic part: 0 = off
  // The game's own failure: the magnetic pistol's sensitivity to waves.
  StockWaveSensitivity,
  RangeM,
  SetDepthM,     // below 0 is above the water
  DiveLimitDeg,  // how steeply it goes up or down at most
  CourseDeg,     // the game turns there from the yaw as it is, without going the short way
  TurnRadiusM,   // the torpedo's speed settles the turn rate this takes
  PatternHeadingDeg,  // these two only for a torpedo that has a pattern
  PatternTurnDeg,
  ExplodeNow,    // its pistol goes off within this step; the value has no meaning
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

// Swinging up and down about a depth, and from side to side about a course.
struct Hunt {
  float centre_m = 0, swing_m = 0;
  int to = 0;  // 1 = going down, -1 = up; 0 = it doesn't hunt
};
struct Snake {
  float course_deg = 0, swing_deg = 0, leg_s = 0;
  int to = 0;  // 1 = to port of the course, -1 = to starboard; 0 = it doesn't snake
  double until_s = 0;
};

// The premature that may set a torpedo off in its next step (chain_explosion.hpp).
struct NearPremature {
  int shot = 0;
  float away_m = 0;
  double pct = 0;
  bool forced = false;
};

// A ship's speed isn't known. This works it out from where the ship is, step by step.
struct ShipTrack {
  const void* id = nullptr;
  double x = 0, z = 0;     // when last seen
  bool measuring = false;  // it has moved since it was first seen
  double from_x = 0, from_z = 0, from_s = 0;  // the last measurement
  double speed_ms = 0;
};

// What a shot's torpedo has done so far.
struct RunState {
  bool launched = false;
  bool stopped = false;
  bool touched = false;  // it has hit something without exploding
  bool hit_armed = false;  // and its pistol was armed then
  bool dud = false;
  bool set_to_magnetic = false;  // the pistol's setting when it was launched
  // As in the plan, but for the speed it was launched at.
  bool magnetic_withdrawn = false;
  float depth_error_m = 0;
  double t_s = 0;
  bool fault_begun = false;  // the launch fault, if it waits for a point in the run
  bool fault_dropped = false;  // the torpedo wasn't fired as ordered, and it can't happen
  float full_range_m = 0;  // at the launch, before a fault could cut it
  bool end_of_run = false;  // it has got there
  bool wake_entered = false;
  std::vector<ShipTrack> tracks;
  const char* set_off_by = nullptr;  // the Situational Fault that made it explode
  // Whether the game's own steering, a pattern or homing, may run in this step. Once a
  // fault has taken over it stays off.
  bool game_steers = true;
  double aims_again_s = 0;  // when a torpedo that homes on a point takes its next aim
  Hunt hunt;
  Snake snake;
  bool drifting = false;  // it is in a turn of its pattern
  float drifted_m = 0;    // and this much deeper for it
  bool has_drifted = false;
  std::optional<NearPremature> near_premature;
  bool chain_over = false;  // its salvo has had its first premature: no other starts a chain
  TorpedoState last;
  float steers_to_m = 0;  // its depth: as set, and then as the faults changed it
  SelfCheck check;
};

struct StepResult {
  std::vector<Write> writes;
  std::vector<TraceRow> rows;
};

// One step of a torpedo that has a plan; `dt_s` is the step's length. The first
// one replaces the game's own failures, whatever the plan.
StepResult step(int shot, const Plan& plan, RunState& run, const TorpedoState& now,
                float dt_s);

// How a torpedo came to be gone.
struct Ending {
  // It exploded, sank or ran aground. Otherwise the game removed it, for instance
  // because the mission is over.
  bool by_itself = true;
  // From its last position to the nearest hull; infinite if there is no ship.
  float nearest_ship_m = std::numeric_limits<float>::infinity();
};

// The trace's last rows for a shot, when its torpedo is gone. The very last is its
// result, with the self-check's verdict.
std::vector<TraceRow> end_rows(int shot, const Plan& plan, const RunState& run,
                               const Ending& ending);

// The result of a shot that the game itself refused with this answer.
TraceRow refused_row(int shot, int answer);

// The result of a shot that failed to launch.
TraceRow launch_failure_row(int shot, float blocked_s);

// An order for a torpedo that is still blocked, `left_s` seconds before the block ends.
// It isn't a shot.
TraceRow blocked_row(int tube, int left_s);

// An order that was left alone because the game isn't in single player; the mode is as in
// hsie_fix.hpp.
TraceRow other_mode_row(std::int32_t game_mode);

}  // namespace torpedo_faults
}  // namespace ape

#endif  // APE_MODS_TORPEDO_FAULTS_RULES_HPP
