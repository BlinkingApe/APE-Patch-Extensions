// Torpedo faults' game side. See torpedo_faults.hpp, and "Reference" in
// .scratch/torpedo-faults/PRD.md for every address and offset used here.
//
// Two kinds of hook (the exception in ADR-0001):
//   - the game's two calls to its fire function go to fire_wrapper(), which
//     starts the shot's table entry and then calls the original;
//   - in the class tables of the four torpedo classes, the steering slot (called
//     once per step) and the destructor slot go to steer_hook() and
//     destroy_hook(), which call what the slot held. steer_hook() leaves that out
//     once a fault has taken over the steering.
// All of them run on the game's own thread. run() sets everything up on APE's.

#include "ape_act/torpedo_faults.hpp"

#include <share.h>
#include <windows.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <limits>
#include <optional>
#include <string>
#include <vector>

#include "ape_act/code_scan.hpp"
#include "ape_act/game_root.hpp"
#include "ape_act/torpedo_faults_settings.hpp"
#include "mods/torpedo_faults/chain_explosion.hpp"
#include "mods/torpedo_faults/hsie_fix.hpp"
#include "mods/torpedo_faults/loaded_torpedo.hpp"
#include "mods/torpedo_faults/report.hpp"
#include "mods/torpedo_faults/rules.hpp"
#include "mods/torpedo_faults/shot_table.hpp"
#include "mods/torpedo_faults/text_file.hpp"
#include "mods/torpedo_faults/trace.hpp"
#include "mods/torpedo_faults/tube_blocks.hpp"

namespace ape {
namespace torpedo_faults {

namespace {

using Address = std::uint32_t;

// -- Where things are --------------------------------------------------------

// sh3.exe, absolute: it always loads at its fixed base.
constexpr Address kFireFunction = 0x510A90;
constexpr Address kSingleFireCall = 0x511F1C;
constexpr Address kSalvoFireCall = 0x512297;
constexpr Address kCallLength = 5;  // E8 and a 32-bit distance
constexpr Address kLockedTarget = 0x5547EC;  // the ship the player has locked, or null
// The game's own code that reads it before a shot: mov ecx, [kLockedTarget].
constexpr Address kLockedTargetCode = 0x511C32;
constexpr std::uint8_t kLockedTargetCodeBytes[] = {0x8B, 0x0D, 0xEC, 0x47, 0x55, 0x00};
// h.sie's torpedo failure fix: its code tests this byte and does nothing at 0.
constexpr Address kHsieSwitch = 0x63CF12;
constexpr Address kHsieCode = 0x63404A;
constexpr std::uint8_t kHsieCodeBytes[] = {0x80, 0x3D, 0x12, 0xCF, 0x63, 0x00, 0xFF};

// sh3sim.act, from its load address.
struct TorpedoClass {
  const char* name;
  Address steering_slot;
  Address steering;  // what that slot holds
  Address destructor_slot;
};
constexpr int kClassCount = 4;
constexpr int kLut = 1, kFat = 2;
// The destructor slot is each table's first, so a torpedo's own first field points there.
constexpr TorpedoClass kClasses[kClassCount] = {
    {"straight-running", 0x37724, 0x2F190, 0x376B0},
    {"LUT", 0x3768C, 0x231A0, 0x37618},
    {"FAT", 0x37934, 0x231A0, 0x378C0},
    {"homing", 0x377C4, 0x236B0, 0x37750},
};
// A destructor starts with this: push esi; mov esi, ecx.
constexpr std::uint8_t kDestructorBytes[] = {0x56, 0x8B, 0xF1};

// Multiplayer.act, from its load address. hsie_fix.hpp has its values.
constexpr Address kGameMode = 0x59854;

// sh3sim.act, from its load address: the first link of the list of ships.
constexpr Address kShips = 0x44980;
constexpr Address kNextLink = 0x04;
constexpr Address kLinkShip = 0x0C;
constexpr Address kShipAheadX = 0x94;    // the direction it points in
constexpr Address kShipAheadZ = 0xAC;
constexpr Address kShipPosition = 0xB0;  // x, height, z in metres
constexpr Address kShipLength = 0x188;

// The torpedo. From its first step on, a distance is in units of 10 m.
constexpr Address kSceneObject = 0x2C;
constexpr Address kWorld = 0x48;
constexpr Address kRealism = 0x4C;
constexpr Address kOwner = 0x84;  // a boat; not set yet at the order
constexpr Address kType = 0xA8;
constexpr Address kSetDepth = 0xBC;
constexpr Address kDiveLimit = 0xC0;
constexpr Address kBlastEffect = 0xD8;  // cleared when it explodes, sinks or runs aground
constexpr Address kPistol = 0xE8;
constexpr Address kCourse = 0xF4;
constexpr Address kTimeToTarget = 0xF8;  // seconds, counting down; the dials' own without a target
constexpr Address kSpeed = 0xFC;
constexpr Address kRange = 0x100;
constexpr Address kRun = 0x104;
constexpr Address kYaw = 0x108;
constexpr Address kTurnRate = 0x110;
// Only in a FAT or LUT.
constexpr Address kPatternRadius = 0x120;
constexpr Address kPatternFirstRun = 0x124;
constexpr Address kPatternHeading = 0x128;
constexpr Address kPatternLeg = 0x12C;
constexpr Address kPatternTurn = 0x130;
constexpr Address kPatternPhase = 0x134;  // 0 to 3, in the order of Pattern::Phase
constexpr float kDegreesPerRadian = 57.2957795f;
constexpr float kMetresPerUnit = 10.0f;
constexpr float kUnitsPerKnot = 0.0515f;  // per second

constexpr Address kSceneX = 0x5C;            // in the scene object
constexpr Address kSceneHeight = 0x60;
constexpr Address kSceneZ = 0x64;
constexpr Address kDudTorpedoes = 0x28;      // in the realism settings
constexpr Address kPlayerObject = 0x7F8;     // in the world
constexpr Address kBoatObject = 0x2C;        // in the boat
constexpr Address kYear = 0x82C;             // in the world; 16-bit, like the next two
constexpr Address kMonth = 0x82E;
constexpr Address kDay = 0x832;
constexpr Address kHour = 0x834;             // 16-bit, like the minute and second after it
constexpr Address kWind = 0x3D0;             // m/s
constexpr Address kScene = 0xC4;
constexpr Address kSceneOrigin = 0x2240;     // in the scene; it has a position as well
constexpr float kMetresPerDegree = 120000;

// The pistol.
constexpr Address kArmingDistance = 0x00;
// The pair before these, at 0x04, is for a contact without closing speed.
constexpr Address kDudPairs = 0x0C;
constexpr Address kMagnetic = 0x24;  // one byte
constexpr Address kMagneticPeak = 0x28;  // the strongest reading so far
constexpr Address kWaveSensitivity = 0x2C;

// The game's own instructions that use the fields above, in sh3sim.act. Each must be
// there exactly once, or the fields may not be where this code expects them. A field
// that is added here needs its instruction added, too. ?? is an address or a distance.
struct FieldUse {
  const char* fields;
  const char* pattern;
};
constexpr FieldUse kFieldUses[] = {
    {"the torpedo's type", "8B 83 A8 00 00 00 33 F6 83 F8 0A"},
    {"the torpedo's world and its date",
     "8B 4B 48 66 8B 81 2C 08 00 00 66 3D 97 07 77 13 75 0A 66 83 B9 2E 08 00 00 07"},
    {"the torpedo's realism settings",
     "33 C0 89 46 48 E8 ?? ?? ?? ?? 8D 7E 58 53 8B CF 89 46 4C"},
    {"the 'Dud torpedoes' option", "E8 ?? ?? ?? ?? 3B C3 74 39 39 58 28 8B C6 75 34"},
    {"the torpedo's owner", "3B 8D 84 00 00 00 75 17 D9 85 04 01 00 00"},
    {"the torpedo's set depth", "00 00 00 00 D9 47 60 D9 E0 D8 A5 BC 00 00 00"},
    {"the torpedo's dive limit",
     "D8 8D C0 00 00 00 D8 A5 0C 01 00 00 D9 05 ?? ?? ?? ?? D9 C1 DA E9 DF E0 F6 C4 44 7B 45"},
    {"the torpedo's course and yaw", "75 64 D9 85 F4 00 00 00 D8 A5 08 01 00 00"},
    {"the torpedo's time to the target",
     "D9 85 F8 00 00 00 D8 A4 24 AC 00 00 00 D9 95 F8 00 00 00"},
    {"the torpedo's turn rate", "D8 8D 10 01 00 00 D9 5C 24 10"},
    {"the torpedo's run, range and speed",
     "D9 85 04 01 00 00 D8 9D 00 01 00 00 DF E0 F6 C4 41 75 1C D9 05 ?? ?? ?? ?? D9 85 FC 00 00 00"},
    {"the pattern's phase", "8B 91 34 01 00 00 83 FA 03 0F 87"},
    {"the pattern's first run", "D9 81 04 01 00 00 D8 99 24 01 00 00"},
    {"the pattern's heading, turn and radius",
     "D9 81 28 01 00 00 C7 81 34 01 00 00 01 00 00 00 D8 A1 30 01 00 00 D9 99 F4 00 00 00 "
     "D9 81 FC 00 00 00 D8 B1 20 01 00 00"},
    {"the pattern's legs", "D8 99 2C 01 00 00 DF E0 F6 C4 01 75"},
    {"the torpedo's scene object and blast effect",
     "8B 45 2C 83 C0 5C 50 55 C7 85 D8 00 00 00 00 00 00 00"},
    {"the torpedo's pistol and its arming distance",
     "8B 8D E8 00 00 00 85 C9 0F 84 ?? ?? ?? ?? D9 85 04 01 00 00 D8 19"},
    {"the pistol's magnetic setting", "8A 46 24 84 C0 89 74 24 10 0F 84"},
    {"the pistol's strongest magnetic reading", "D8 59 28 DF E0 F6 C4 05 7B 42 D9 41 28"},
    {"the pistol's wave sensitivity", "D9 82 B8 0D 00 00 D8 4E 2C"},
    {"the pistol's dud angles",
     "83 C1 04 8D 9B 00 00 00 00 D8 11 DF E0 F6 C4 41 7B 0D 46 83 C1 08 83 FE 04"},
    {"the pistol's dud chances", "8B 4C 24 10 D8 5C F1 08"},
    {"the ships in their list", "8B 75 0C 8B 06 68 97 99 D9 2D"},
    {"the next ship in the list", "8B 6D 04 85 ED 0F 85 26 FE FF FF D9 44 24 10"},
    {"a ship's length", "D9 86 88 01 00 00 8B 7B 2C"},
    {"a ship's position and direction, x", "D8 8E 94 00 00 00 D8 AE B0 00 00 00"},
    {"a ship's position and direction, z", "D8 8E AC 00 00 00 D8 AE B8 00 00 00"},
};
// sh3sim.act doesn't use the world's hour, minute and second; sh3.exe copies all three.
constexpr FieldUse kClockUse = {
    "the game's clock",
    "66 8B 82 34 08 00 00 66 89 41 2C 8B 15 ?? ?? ?? ?? 8B 82 D8 00 00 00 "
    "66 8B 90 36 08 00 00 66 89 51 2E A1 ?? ?? ?? ?? 8B 90 D8 00 00 00 "
    "66 8B 82 38 08 00 00 66 89 41 30"};

// The same for the list of ships: here the instruction holds the address itself.
constexpr char kShipsCode[] = "8B 2D ?? ?? ?? ?? 85 ED C7 44 24 24 CD CC CC 3D";
constexpr Address kShipsCodeAddress = 2;

// What the fire function's owner leads to.
constexpr Address kTubeSystem = 0x494;
constexpr Address kTubes = 0xAC;
constexpr Address kTubeSize = 0x38;  // the torpedo is each tube's first field
constexpr Address kBoat = 0x84;

// -- What the feature holds while the game runs ------------------------------

struct State {
  Session session;
  ShotTable shots;
  Salvos salvos;
  TubeBlocks blocks;
  Address sim = 0;                  // where sh3sim.act is
  std::uint8_t hsie_original = 0;   // h.sie's switch as APE found it
  std::FILE* table = nullptr;       // both null = the trace is off
  std::FILE* report = nullptr;
  const void* ordered = nullptr;    // the torpedo inside the original fire function
};
State* g_state = nullptr;  // set before the first hook goes in, never deleted

// -- The trace ---------------------------------------------------------------

bool tracing() { return g_state->table != nullptr; }

void write(std::FILE* file, const std::string& what) {
  std::fputs(what.c_str(), file);
  std::fflush(file);  // so it survives a crash
}

void write_rows(const std::vector<TraceRow>& rows) {
  std::string lines;
  for (const TraceRow& r : rows) lines += table_line(r);
  if (!lines.empty()) write(g_state->table, lines);
}

void trace_order(Shot& shot) {
  if (!tracing()) return;
  shot.ordered = order_rows(shot.number, shot.salvo, shot.in, shot.plan);
  write_rows(shot.ordered);
}

void trace_events(Shot& shot, const std::vector<TraceRow>& rows) {
  if (!tracing()) return;
  write_rows(rows);
  shot.events.insert(shot.events.end(), rows.begin(), rows.end());
}

// The shot is over: its last rows, and its block in the report.
void trace_end(Shot& shot, const std::vector<TraceRow>& rows) {
  if (!tracing()) return;
  trace_events(shot, rows);
  write(g_state->report, report_block(shot, g_state->session.settings));
}

// About no shot in particular.
void trace_note(const TraceRow& row) {
  if (!tracing()) return;
  write_rows({row});
  write(g_state->report, report_note(row));
}

// -- Reading memory ----------------------------------------------------------

// Fails rather than faults on a bad address. For everything outside the steps.
bool read_bytes(Address at, void* out, std::size_t size) {
  if (at < 0x10000) return false;  // null, or a null plus an offset
  SIZE_T n = 0;
  return ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<LPCVOID>(at), out,
                           size, &n) &&
         n == size;
}

template <typename T>
bool read(Address at, T& out) {
  return read_bytes(at, &out, sizeof out);
}

// A field of an object the game has just handed over.
template <typename T>
T& field(void* object, Address offset) {
  return *reinterpret_cast<T*>(static_cast<std::uint8_t*>(object) + offset);
}

// -- When a shot is ordered --------------------------------------------------

// -1 when it can't be read, which counts as "not single player".
std::int32_t game_mode() {
  const HMODULE module = GetModuleHandleW(L"Multiplayer.act");
  std::int32_t mode = -1;
  if (!module || !read(reinterpret_cast<Address>(module) + kGameMode, mode)) return -1;
  return mode;
}

// It is on a read-only page. False when it couldn't be written.
bool set_hsie_switch(std::uint8_t value) {
  auto* const at = reinterpret_cast<volatile std::uint8_t*>(kHsieSwitch);
  if (*at == value) return true;
  DWORD before = 0, ignored = 0;
  if (!VirtualProtect(const_cast<std::uint8_t*>(at), 1, PAGE_READWRITE, &before)) return false;
  *at = value;
  VirtualProtect(const_cast<std::uint8_t*>(at), 1, before, &ignored);
  return true;
}

// The stack as the fire function finds it. h.sie owns that function's start, so
// this is read, never changed.
struct FireCall {
  Address return_address;
  Address owner;
  std::int32_t tube;  // from 0
  float speed_kn;
  float set_depth_m;
  float gyro_angle;
  float run_time;
  float spread;
};
// Entered from the salvo call: how many shots of the salvo have been fired.
constexpr Address kSalvoShotsFired = 0x3C;

// Reads one order. False when it isn't one of the player's own torpedoes.
bool read_order(const FireCall& call, Address& torpedo, ShotInputs& in) {
  Address system, tubes, boat, boat_object, world, player_object, realism, pistol, scene, origin;
  std::int32_t type, dud_torpedoes;
  std::int16_t year, month, day, clock[3];
  float wind, origin_z, boat_z;
  if (!read(call.owner + kTubeSystem, system) || !read(system + kTubes, tubes) ||
      !read(tubes + static_cast<Address>(call.tube) * kTubeSize, torpedo) ||
      !read(system + kBoat, boat) || !read(boat + kBoatObject, boat_object) ||
      !read(torpedo + kWorld, world) || !read(world + kPlayerObject, player_object) ||
      !read(torpedo + kRealism, realism) || !read(realism + kDudTorpedoes, dud_torpedoes) ||
      !read(torpedo + kType, type) || !read(world + kYear, year) ||
      !read(world + kMonth, month) || !read(world + kDay, day) || !read(world + kHour, clock) ||
      !read(world + kWind, wind) || !read(world + kScene, scene) ||
      !read(scene + kSceneOrigin, origin) || !read(origin + kSceneZ, origin_z) ||
      !read(player_object + kSceneZ, boat_z))
    return false;
  if (boat_object != player_object) return false;
  in.type = static_cast<TorpedoType>(type);
  in.tube = call.tube + 1;
  in.set_depth_m = call.set_depth_m;  // the torpedo still holds the old one
  in.speed_kn = call.speed_kn;
  std::uint8_t magnetic = 0;
  in.magnetic = read(torpedo + kPistol, pistol) && read(pistol + kMagnetic, magnetic) && magnetic;
  Address target = 0;
  in.target_locked = read(kLockedTarget, target) && target != 0;
  in.date = {year, month, day};
  in.time_of_day_s = (clock[0] * 60 + clock[1]) * 60 + clock[2];
  in.wind_ms = wind;
  in.latitude_deg = (origin_z + boat_z) * kMetresPerUnit / kMetresPerDegree;
  in.dud_torpedoes_on = dud_torpedoes != 0;
  return true;
}

// The answers of the fire function that matter here.
constexpr int kFired = 0;
constexpr int kRefusedSilently = 1;  // no message, and a salvo goes on

// Returns kFired to let the game fire, or the answer to give in its place.
int __cdecl before_fire(const FireCall* call) {
  State& s = *g_state;
  s.ordered = nullptr;
  try {
    Address torpedo = 0;
    ShotInputs in;
    const std::int32_t mode = game_mode();
    // h.sie reads it as soon as the original fire function starts.
    set_hsie_switch(hsie_switch(mode, s.hsie_original));
    if (mode != kSinglePlayer || !read_order(*call, torpedo, in)) return kFired;
    void* const key = reinterpret_cast<void*>(torpedo);
    const std::int64_t now_s = game_seconds(in);
    if (const int left_s = s.blocks.left_s(key, now_s)) {
      trace_note(blocked_row(in.tube, left_s));
      return kRefusedSilently;
    }

    std::int32_t fired_before = 0;
    const bool salvo = call->return_address == kSalvoFireCall + kCallLength;
    if (salvo) read(reinterpret_cast<Address>(call) + kSalvoShotsFired, fired_before);

    Shot& shot = s.shots.start(key, s.salvos.begins(salvo, fired_before, in.tube, now_s));
    s.ordered = shot.torpedo;
    shot.in = in;
    const TextOptions& options = s.session.options;
    shot.plan = order_shot(s.session.settings, s.session.seed, shot.number, in,
                           options.forced(shot.number), options.rates);
    trace_order(shot);
    if (shot.plan.blocked_s > 0) {
      s.ordered = nullptr;
      s.salvos.refused();
      s.blocks.start(key, now_s, shot.plan.blocked_s);
      trace_end(shot, {launch_failure_row(shot.number, shot.plan.blocked_s)});
      s.shots.drop(key);
      return kRefusedSilently;
    }
  } catch (...) {
    // Out of memory: the shot goes ahead as the game has it.
  }
  return kFired;
}

void __cdecl after_fire(int answer) {
  State& s = *g_state;
  if (!s.ordered || answer == kFired) return;
  s.salvos.refused();
  try {
    if (Shot* const shot = s.shots.find(s.ordered))
      trace_end(*shot, {refused_row(shot->number, answer)});
  } catch (...) {
  }
  s.shots.drop(s.ordered);
}

Address g_fire_function = kFireFunction;

// Stands in for the fire function at both calls: stdcall, seven arguments. The
// original gets every register as the caller left it, because its start is
// h.sie's own assembly.
__declspec(naked) void fire_wrapper() {
  __asm {
    pushfd
    pushad
    mov ebp, esp
    sub esp, 512
    and esp, -16
    fxsave [esp]
    mov esi, esp
    lea eax, [ebp + 36]          // past pushad and pushfd: the return address
    push eax
    cld
    call before_fire
    fxrstor [esi]
    mov esp, ebp
    test eax, eax
    jnz refused
    popad
    popfd

    push dword ptr [esp + 28]    // each push moves the next argument here
    push dword ptr [esp + 28]
    push dword ptr [esp + 28]
    push dword ptr [esp + 28]
    push dword ptr [esp + 28]
    push dword ptr [esp + 28]
    push dword ptr [esp + 28]
    call dword ptr [g_fire_function]

    pushfd
    pushad
    push eax
    cld
    call after_fire
    add esp, 4
    popad
    popfd
    ret 28

  refused:                       // the original isn't called: eax is the answer
    mov [ebp + 28], eax          // where popad takes it from
    popad
    popfd
    ret 28
  }
}

// -- When a torpedo runs -----------------------------------------------------

// By its class: a torpedo of another one is too small to hold a pattern.
bool has_pattern(void* torpedo) {
  const Address its_class = field<Address>(torpedo, 0);
  return its_class == g_state->sim + kClasses[kLut].destructor_slot ||
         its_class == g_state->sim + kClasses[kFat].destructor_slot;
}

std::optional<Pattern> pattern_of(void* torpedo) {
  if (!has_pattern(torpedo)) return std::nullopt;
  const auto phase = field<std::uint32_t>(torpedo, kPatternPhase);
  if (phase > 3) return std::nullopt;  // the game leaves such a torpedo alone, too
  Pattern p;
  p.phase = static_cast<Pattern::Phase>(phase);
  p.first_run_m = field<float>(torpedo, kPatternFirstRun) * kMetresPerUnit;
  p.leg_m = field<float>(torpedo, kPatternLeg) * kMetresPerUnit;
  p.radius_m = field<float>(torpedo, kPatternRadius) * kMetresPerUnit;
  p.heading_deg = field<float>(torpedo, kPatternHeading) * kDegreesPerRadian;
  p.turn_deg = field<float>(torpedo, kPatternTurn) * kDegreesPerRadian;
  return p;
}

void apply(void* torpedo, const Write& w) {
  void* const pistol = field<void*>(torpedo, kPistol);
  switch (w.field) {
    case Field::FailsBelowDeg:
      if (pistol) field<std::array<DudPair, 3>>(pistol, kDudPairs) = dud_pairs(w.value);
      break;
    case Field::StockWaveSensitivity:
      if (pistol) field<float>(pistol, kWaveSensitivity) = w.value;
      break;
    case Field::Magnetic:
      if (pistol) field<std::uint8_t>(pistol, kMagnetic) = w.value != 0;
      break;
    case Field::RangeM:
      field<float>(torpedo, kRange) = w.value / kMetresPerUnit;
      break;
    case Field::SetDepthM:
      field<float>(torpedo, kSetDepth) = w.value / kMetresPerUnit;
      break;
    case Field::CourseDeg:
      field<float>(torpedo, kCourse) = w.value / kDegreesPerRadian;
      break;
    case Field::TurnRadiusM:
      // In radians per second, from the speed in units per second.
      field<float>(torpedo, kTurnRate) =
          field<float>(torpedo, kSpeed) / (w.value / kMetresPerUnit);
      break;
    case Field::PatternHeadingDeg:
      if (has_pattern(torpedo)) field<float>(torpedo, kPatternHeading) = w.value / kDegreesPerRadian;
      break;
    case Field::PatternTurnDeg:
      if (has_pattern(torpedo)) field<float>(torpedo, kPatternTurn) = w.value / kDegreesPerRadian;
      break;
    case Field::ExplodeNow:
      // Armed, and with a peak above every reading: the magnetic pistol fires when the
      // reading has fallen below its peak. The game does the rest later in this step.
      if (pistol) {
        field<float>(pistol, kArmingDistance) = 0;
        field<std::uint8_t>(pistol, kMagnetic) = 1;
        field<float>(pistol, kMagneticPeak) = 2;
      }
      break;
    case Field::DiveLimitDeg:
      field<float>(torpedo, kDiveLimit) = w.value / kDegreesPerRadian;
      break;
  }
}

// Safe also for a torpedo that isn't the one now stepping.
std::optional<Point> position_of(const void* torpedo) {
  Address scene = 0;
  Point at;
  if (!read(reinterpret_cast<Address>(torpedo) + kSceneObject, scene) ||
      !read(scene + kSceneX, at.x) || !read(scene + kSceneZ, at.z))
    return std::nullopt;
  return Point{at.x * kMetresPerUnit, at.z * kMetresPerUnit};
}

// The ships within `within_m` of a torpedo, the player's own boat included.
std::vector<Ship> ships_near(void* torpedo, float within_m) {
  std::vector<Ship> near_ones;
  Address scene = 0, world = 0, player_object = 0, link = 0;
  float x, z;
  if (!read(reinterpret_cast<Address>(torpedo) + kSceneObject, scene) ||
      !read(scene + kSceneX, x) || !read(scene + kSceneZ, z) ||
      !read(reinterpret_cast<Address>(torpedo) + kWorld, world) ||
      !read(world + kPlayerObject, player_object) || !read(g_state->sim + kShips, link))
    return near_ones;
  const Point from = {x * kMetresPerUnit, z * kMetresPerUnit};
  constexpr int kMostShips = 1000;  // in case the list never ends
  for (int i = 0; link && i < kMostShips; ++i) {
    Ship s;
    Address ship = 0, object = 0;
    float position[3];
    if (read(link + kLinkShip, ship) && read(ship + kShipPosition, position) &&
        std::hypot(position[0] - from.x, position[2] - from.z) <= within_m &&
        read(ship + kShipAheadX, s.ahead.x) && read(ship + kShipAheadZ, s.ahead.z) &&
        read(ship + kShipLength, s.length_m) && read(ship + kBoatObject, object)) {
      s.centre = {position[0], position[2]};
      s.id = reinterpret_cast<const void*>(ship);
      s.own_boat = object == player_object;
      near_ones.push_back(s);
    }
    if (!read(link + kNextLink, link)) break;
  }
  return near_ones;
}

void read_surroundings(void* torpedo, TorpedoState& now) {
  Address world = 0, world_scene = 0, origin = 0;
  float origin_x, origin_z;
  if (!read(reinterpret_cast<Address>(torpedo) + kWorld, world) ||
      !read(world + kScene, world_scene) || !read(world_scene + kSceneOrigin, origin) ||
      !read(origin + kSceneX, origin_x) || !read(origin + kSceneZ, origin_z))
    return;
  now.origin_x_m = static_cast<double>(origin_x) * kMetresPerUnit;
  now.origin_z_m = static_cast<double>(origin_z) * kMetresPerUnit;
  now.ships = ships_near(torpedo, kShipsWithinM);
}

// The player's boat. Read with care, because the torpedo can outlive it.
std::optional<Point> own_boat(void* torpedo) {
  Address player_object;
  Point at;
  if (!read(field<Address>(torpedo, kWorld) + kPlayerObject, player_object) ||
      !read(player_object + kSceneX, at.x) || !read(player_object + kSceneZ, at.z))
    return std::nullopt;
  return Point{at.x * kMetresPerUnit, at.z * kMetresPerUnit};
}

TorpedoState state_of(void* torpedo) {
  void* const scene = field<void*>(torpedo, kSceneObject);
  void* const pistol = field<void*>(torpedo, kPistol);
  TorpedoState now;
  now.run_m = field<float>(torpedo, kRun) * kMetresPerUnit;
  now.speed_kn = field<float>(torpedo, kSpeed) / kUnitsPerKnot;
  now.depth_m = scene ? -field<float>(scene, kSceneHeight) * kMetresPerUnit : 0;
  if (scene)
    now.at = {field<float>(scene, kSceneX) * kMetresPerUnit,
              field<float>(scene, kSceneZ) * kMetresPerUnit};
  now.own_boat = own_boat(torpedo);
  now.pattern = pattern_of(torpedo);
  now.set_depth_m = field<float>(torpedo, kSetDepth) * kMetresPerUnit;
  now.range_m = field<float>(torpedo, kRange) * kMetresPerUnit;
  now.yaw_deg = field<float>(torpedo, kYaw) * kDegreesPerRadian;
  now.course_deg = field<float>(torpedo, kCourse) * kDegreesPerRadian;
  now.to_target_s = field<float>(torpedo, kTimeToTarget);
  if (pistol) now.arming_m = field<float>(pistol, kArmingDistance) * kMetresPerUnit;
  now.magnetic = pistol && field<std::uint8_t>(pistol, kMagnetic);
  now.armed = pistol && field<float>(torpedo, kRun) > field<float>(pistol, kArmingDistance);
  return now;
}

// Other when it can't be read: then the torpedo is left alone.
Owner owner_of(void* torpedo) {
  const Address owner = field<Address>(torpedo, kOwner);
  if (!owner) return Owner::None;
  Address object = 0, player_object = 0;
  if (!read(owner + kBoatObject, object) ||
      !read(field<Address>(torpedo, kWorld) + kPlayerObject, player_object))
    return Owner::Other;
  return object == player_object ? Owner::Player : Owner::Other;
}

// A torpedo without an entry: from a save, or another boat's.
void on_step_without_order(void* torpedo) {
  if (!is_loaded(game_mode(), owner_of(torpedo), field<float>(torpedo, kRun) * kMetresPerUnit) ||
      !g_state->shots.new_loaded(torpedo))
    return;
  const StepResult r = meet_loaded(field<TorpedoType>(torpedo, kType), state_of(torpedo));
  for (const Write& w : r.writes) apply(torpedo, w);
  for (const TraceRow& row : r.rows) trace_note(row);
}

void on_step(void* torpedo, float dt) {
  try {
    Shot* const shot = g_state->shots.find(torpedo);
    if (!shot) return on_step_without_order(torpedo);
    TorpedoState now = state_of(torpedo);
    // Outside the steering, the game changes a running torpedo's course only when it
    // hits something without exploding: it turns along the surface.
    now.touched = shot->course && *shot->course != field<float>(torpedo, kCourse);
    if (needs_ships(shot->plan, shot->run)) read_surroundings(torpedo, now);
    const StepResult r = step(shot->number, shot->plan, shot->run, now, dt);
    for (const Write& w : r.writes) apply(torpedo, w);
    trace_events(*shot, r.rows);
    trace_events(*shot, start_chain(*shot, g_state->shots, position_of));
  } catch (...) {
  }
}

// From a torpedo to the nearest ship's hull; the player's own boat is one of them.
float nearest_ship_m(void* torpedo) {
  constexpr float kAnywhere = std::numeric_limits<float>::infinity();
  float nearest = kAnywhere;
  Address scene = 0;
  Point from;
  if (!read(reinterpret_cast<Address>(torpedo) + kSceneObject, scene) ||
      !read(scene + kSceneX, from.x) || !read(scene + kSceneZ, from.z))
    return nearest;
  from.x *= kMetresPerUnit;
  from.z *= kMetresPerUnit;
  for (const Ship& s : ships_near(torpedo, kAnywhere))
    nearest = (std::min)(nearest, distance_to_hull_m(from, s));
  return nearest;
}

void on_destroyed(void* torpedo) {
  g_state->blocks.drop(torpedo);
  Shot* const shot = g_state->shots.find(torpedo);
  try {
    if (shot && tracing()) {
      Ending ending;
      ending.by_itself = field<void*>(torpedo, kBlastEffect) == nullptr;
      ending.nearest_ship_m = nearest_ship_m(torpedo);
      trace_end(*shot, end_rows(shot->number, shot->plan, shot->run, ending));
    }
  } catch (...) {
  }
  g_state->shots.drop(torpedo);
}

using Steering = void(__thiscall*)(void* torpedo, float dt);
using Destructor = void*(__thiscall*)(void* torpedo, int flags);
Steering g_steering[kClassCount];
Destructor g_destructor[kClassCount];

// Methods of the game's classes: thiscall, written as fastcall with an unused
// second register.
template <int Class>
void __fastcall steer_hook(void* torpedo, void*, float dt) {
  on_step(torpedo, dt);
  if (g_state->shots.game_steers(torpedo)) g_steering[Class](torpedo, dt);
  if (Shot* const shot = g_state->shots.find(torpedo))
    shot->course = field<float>(torpedo, kCourse);
}

template <int Class>
void* __fastcall destroy_hook(void* torpedo, void*, int flags) {
  on_destroyed(torpedo);
  return g_destructor[Class](torpedo, flags);
}

// -- Checking and hooking ----------------------------------------------------

struct Hook {
  Address at;       // four bytes, replaced in one go
  Address original;
  Address mine;
  DWORD protection;  // that lets them be written, without taking away execution
};

template <typename F>
Address address_of(F* function) {
  return reinterpret_cast<Address>(function);
}

// Swaps four bytes in one step, so the game never sees half of them, even if it
// runs this code right now.
bool swap_in(const Hook& h, Address value) {
  DWORD before = 0, ignored = 0;
  void* const at = reinterpret_cast<void*>(h.at);
  if (!VirtualProtect(at, 4, h.protection, &before)) return false;
  InterlockedExchange(static_cast<volatile LONG*>(at), static_cast<LONG>(value));
  VirtualProtect(at, 4, before, &ignored);
  FlushInstructionCache(GetCurrentProcess(), at, 4);
  return true;
}

// Reads every site and compares it with what this code was written against. Returns
// what doesn't match, one line each; empty means every hook in `hooks` may go in:
// steering and destructor for each class in turn, then the two fire calls.
std::vector<std::string> check_sites(Address sim, Address sim_size, std::vector<Hook>& hooks) {
  const Address steer[kClassCount] = {address_of(steer_hook<0>), address_of(steer_hook<1>),
                                      address_of(steer_hook<2>), address_of(steer_hook<3>)};
  const Address destroy[kClassCount] = {
      address_of(destroy_hook<0>), address_of(destroy_hook<1>), address_of(destroy_hook<2>),
      address_of(destroy_hook<3>)};
  std::vector<std::string> wrong;

  for (int i = 0; i < kClassCount; ++i) {
    const TorpedoClass& c = kClasses[i];
    Address held = 0;
    if (!read(sim + c.steering_slot, held) || held != sim + c.steering)
      wrong.push_back(text("%s torpedoes' steering slot, sh3sim.act+0x%X, holds 0x%08X instead "
                           "of 0x%08X", c.name, c.steering_slot, held, sim + c.steering));
    hooks.push_back({sim + c.steering_slot, held, steer[i], PAGE_READWRITE});

    std::uint8_t start[sizeof kDestructorBytes] = {};
    held = 0;
    if (!read(sim + c.destructor_slot, held) || held < sim || held >= sim + sim_size ||
        !read(held, start) || std::memcmp(start, kDestructorBytes, sizeof start) != 0)
      wrong.push_back(text("%s torpedoes' destructor slot, sh3sim.act+0x%X, holds 0x%08X, which "
                           "isn't a destructor in sh3sim.act", c.name, c.destructor_slot, held));
    hooks.push_back({sim + c.destructor_slot, held, destroy[i], PAGE_READWRITE});
  }

  for (const Address call : {kSingleFireCall, kSalvoFireCall}) {
    std::uint8_t opcode = 0;
    Address distance = 0;
    const Address next = call + kCallLength;
    if (!read(call, opcode) || !read(call + 1, distance) || opcode != 0xE8 ||
        next + distance != kFireFunction)
      wrong.push_back(text("the %s fire call, sh3.exe 0x%X, doesn't call 0x%X",
                           call == kSingleFireCall ? "single" : "salvo", call, kFireFunction));
    hooks.push_back({call + 1, distance, address_of(fire_wrapper) - next, PAGE_EXECUTE_READWRITE});
  }

  std::uint8_t code[sizeof kHsieCodeBytes] = {};
  if (!read(kHsieCode, code) || std::memcmp(code, kHsieCodeBytes, sizeof code) != 0)
    wrong.push_back(text("h.sie's torpedo failure code, sh3.exe 0x%X, isn't the known one",
                         kHsieCode));

  std::uint8_t lock[sizeof kLockedTargetCodeBytes] = {};
  if (!read(kLockedTargetCode, lock) ||
      std::memcmp(lock, kLockedTargetCodeBytes, sizeof lock) != 0)
    wrong.push_back(text("the code that reads the locked target, sh3.exe 0x%X, isn't the known one",
                         kLockedTargetCode));

  const char* why_not = nullptr;
  Address ships = 0;
  const std::uint8_t* const at =
      find_in_code(reinterpret_cast<HMODULE>(sim), kShipsCode, &why_not);
  if (!at || !read(reinterpret_cast<Address>(at) + kShipsCodeAddress, ships) ||
      ships != sim + kShips)
    wrong.push_back(text("sh3sim.act's code for the list of ships: %s",
                         why_not ? why_not : "the list is somewhere else"));

  for (const FieldUse& use : kFieldUses) {
    const char* why = nullptr;
    if (!find_in_code(reinterpret_cast<HMODULE>(sim), use.pattern, &why))
      wrong.push_back(text("sh3sim.act's code for %s: %s", use.fields, why));
  }
  const char* why = nullptr;
  if (!find_in_code(GetModuleHandleW(nullptr), kClockUse.pattern, &why))
    wrong.push_back(text("sh3.exe's code for %s: %s", kClockUse.fields, why));
  return wrong;
}

// All of them or none. False when one couldn't be written; the others are back as
// they were.
bool install(const std::vector<Hook>& hooks) {
  for (std::size_t i = 0; i < hooks.size(); ++i) {
    if (swap_in(hooks[i], hooks[i].mine)) continue;
    while (i-- > 0) swap_in(hooks[i], hooks[i].original);
    return false;
  }
  return true;
}

// sh3sim.act may load after ape.act. Null if it never does.
HMODULE wait_for_sh3sim() {
  constexpr DWORD kPollMs = 100;
  constexpr DWORD kGiveUpMs = 5 * 60 * 1000;
  for (DWORD waited = 0; waited < kGiveUpMs; waited += kPollMs) {
    if (GetModuleHandleW(L"sh3sim.act")) {
      // It can be listed before it is ready to use. Loading it once more waits for
      // that, and keeps it in memory for as long as the hooks are.
      return LoadLibraryW(L"sh3sim.act");
    }
    Sleep(kPollMs);
  }
  return nullptr;
}

// -- Setting up --------------------------------------------------------------

std::uint32_t random_seed() {
  LARGE_INTEGER ticks{};
  QueryPerformanceCounter(&ticks);
  FILETIME now{};
  GetSystemTimeAsFileTime(&now);
  const auto seed = static_cast<std::uint32_t>(ticks.QuadPart) * 2654435761u ^ now.dwLowDateTime ^
                    GetCurrentProcessId();
  return seed ? seed : 1;  // 0 means "random" in the text file
}

ParsedText read_text_file(Logger& log) {
  std::string content;
  std::FILE* f = nullptr;
  if (fopen_s(&f, (game_root() + "\\" + kTextFileName).c_str(), "rb") != 0 || !f) return {};
  char buf[4096];
  while (const std::size_t n = std::fread(buf, 1, sizeof buf, f)) content.append(buf, n);
  std::fclose(f);
  ParsedText parsed = parse_text_file(content);
  log.logf("[torpedo-faults] %s read", kTextFileName);
  for (const std::string& note : parsed.notes)
    log.logf("[torpedo-faults] %s: %s", kTextFileName, note.c_str());
  return parsed;
}

// A new pair of files for this start of the game, named after the date and time.
void open_trace(Logger& log) {
  State& s = *g_state;
  const std::string folder = game_root() + "\\ape-torpedo-trace";
  CreateDirectoryA(folder.c_str(), nullptr);  // it may be there already
  SYSTEMTIME t{};
  GetLocalTime(&t);
  const std::string path = folder + text("\\%04u-%02u-%02u_%02u%02u%02u", t.wYear, t.wMonth, t.wDay,
                                         t.wHour, t.wMinute, t.wSecond);
  // Others may read them while the game runs, which fopen_s doesn't allow.
  std::FILE* const table = _fsopen((path + "-table.tsv").c_str(), "w", _SH_DENYWR);
  std::FILE* const report = _fsopen((path + "-report.txt").c_str(), "w", _SH_DENYWR);
  if (!table || !report) {
    if (table) std::fclose(table);
    if (report) std::fclose(report);
    log.logf("[torpedo-faults] no trace: can't write %s", path.c_str());
    return;
  }
  s.session.started = text("%04u-%02u-%02u %02u:%02u:%02u", t.wYear, t.wMonth, t.wDay, t.wHour,
                           t.wMinute, t.wSecond);
  std::string start = table_header();
  for (const TraceRow& r : session_rows(s.session)) start += table_line(r);
  write(table, start);
  write(report, report_header(s.session));
  log.logf("[torpedo-faults] trace: %s-table.tsv and -report.txt", path.c_str());
  s.report = report;
  s.table = table;  // last: from here on the game's thread writes, too
}

}  // namespace

void run(Logger& log) {
  const Settings settings = read_deployed_settings();
  if (const char* why = rejected(settings)) {
    log.logf("[torpedo-faults] not started: settings rejected (%s)", why);
    return;
  }
  const HMODULE module = wait_for_sh3sim();
  if (!module) {
    log.logf("[torpedo-faults] not started: sh3sim.act never loaded");
    return;
  }

  const Address sim = reinterpret_cast<Address>(module);
  const auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(module);
  const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS32*>(sim + dos->e_lfanew);
  std::vector<Hook> hooks;
  const std::vector<std::string> wrong = check_sites(sim, nt->OptionalHeader.SizeOfImage, hooks);
  if (!wrong.empty()) {
    for (const std::string& w : wrong) log.logf("[torpedo-faults] mismatch: %s", w.c_str());
    log.logf("[torpedo-faults] not started: this game isn't one it knows. Nothing was changed");
    return;
  }

  // Everything the hooks use comes before the first of them.
  g_state = new State;
  g_state->sim = sim;
  g_state->hsie_original = *reinterpret_cast<const std::uint8_t*>(kHsieSwitch);
  Session& session = g_state->session;
  session.version = APE_VERSION;
  session.settings = settings;
  session.options = read_text_file(log).options;
  session.seed = session.options.seed ? session.options.seed : random_seed();
  for (int i = 0; i < kClassCount; ++i) {
    g_steering[i] = reinterpret_cast<Steering>(hooks[2 * i].original);
    g_destructor[i] = reinterpret_cast<Destructor>(hooks[2 * i + 1].original);
  }
  if (!install(hooks)) {
    log.logf("[torpedo-faults] not started: a hook couldn't be written. All were taken out again");
    return;
  }
  // Last, so that a failed start leaves h.sie's fix working. From here on, each order
  // sets it for its own game mode.
  if (!set_hsie_switch(hsie_switch(kSinglePlayer, g_state->hsie_original))) {
    for (const Hook& h : hooks) swap_in(h, h.original);
    log.logf("[torpedo-faults] not started: h.sie's torpedo failures couldn't be switched off");
    return;
  }
  log.logf("[torpedo-faults] started: %s, seed %u", settings_text(settings).c_str(),
           session.seed);
  log.logf("[torpedo-faults] h.sie's own torpedo failures: off for single player; 0x%02X, as found, "
           "for the rest", g_state->hsie_original);
  const std::string rates = changed_rates(session.options.rates);
  if (!rates.empty()) log.logf("[torpedo-faults] rates from the text file: %s", rates.c_str());
  if (session.options.trace) open_trace(log);
}

}  // namespace torpedo_faults
}  // namespace ape
