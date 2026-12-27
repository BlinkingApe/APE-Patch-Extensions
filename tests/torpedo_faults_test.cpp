// Torpedo faults' rules, under vendored doctest (.scratch/torpedo-faults/PRD.md,
// seam 1). The main() lives in depth_stress_test.cpp.

#include "doctest.h"

#include <algorithm>
#include <clocale>
#include <cmath>
#include <cstdint>
#include <limits>
#include <optional>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include "mods/torpedo_faults/chain_explosion.hpp"
#include "mods/torpedo_faults/hsie_fix.hpp"
#include "mods/torpedo_faults/launch_faults/launch_fault.hpp"
#include "mods/torpedo_faults/loaded_torpedo.hpp"
#include "mods/torpedo_faults/magnetic_pistol.hpp"
#include "mods/torpedo_faults/rates.hpp"
#include "mods/torpedo_faults/report.hpp"
#include "mods/torpedo_faults/rules.hpp"
#include "mods/torpedo_faults/settings.hpp"
#include "mods/torpedo_faults/shot_table.hpp"
#include "mods/torpedo_faults/text_file.hpp"
#include "mods/torpedo_faults/trace.hpp"
#include "mods/torpedo_faults/tube_blocks.hpp"
#include "mods/torpedo_faults/wake.hpp"

namespace tf = ape::torpedo_faults;
using tf::LaunchFault;
using tf::TorpedoType;

namespace {

tf::ShotInputs shot_of(TorpedoType type) {
  tf::ShotInputs in;
  in.type = type;
  in.date = {1942, 6, 15};
  return in;
}

tf::Plan order(const tf::Settings& s, std::uint32_t seed, int shot, const tf::ShotInputs& in) {
  return tf::order_shot(s, seed, shot, in, nullptr);
}

// Its share of the roll, or null when it can't happen to this torpedo.
const tf::LaunchChance* share_of(const tf::Plan& plan, LaunchFault fault) {
  for (const tf::LaunchChance& c : plan.chances)
    if (c.fault == fault) return &c;
  return nullptr;
}
double chance_of(const tf::Plan& plan, LaunchFault fault) {
  const tf::LaunchChance* const c = share_of(plan, fault);
  return c ? c->pct : -1;
}
double dead_chance(const tf::Plan& plan) { return chance_of(plan, LaunchFault::DeadTorpedo); }

// The first row of that kind and name.
tf::TraceRow row_of(const std::vector<tf::TraceRow>& rows, const std::string& kind,
                    const std::string& name) {
  for (const tf::TraceRow& r : rows)
    if (r.kind == kind && r.name == name) return r;
  FAIL("no such row: " << kind << " " << name);
  return {};
}

// The share of many shots that get a dead torpedo, in percent.
double dead_pct(const tf::Settings& s, const tf::ShotInputs& in) {
  int dead = 0;
  const int shots = 100000;
  for (int i = 1; i <= shots; ++i)
    if (order(s, 7, i, in).launch == LaunchFault::DeadTorpedo) ++dead;
  return 100.0 * dead / shots;
}

// The value written to `field`, or -1 when it isn't written.
float written(const tf::StepResult& r, tf::Field field) {
  for (const tf::Write& w : r.writes)
    if (w.field == field) return w.value;
  return -1;
}

// Below which angle each of many shots fails.
std::vector<float> dud_limits(const tf::Settings& s, const tf::ShotInputs& in) {
  std::vector<float> limits;
  for (int i = 1; i <= 50000; ++i) limits.push_back(order(s, 11, i, in).fails_below_deg);
  return limits;
}
// The share of those shots that would fail on hitting at `angle` degrees.
double dud_pct(const std::vector<float>& limits, double angle) {
  int duds = 0;
  for (const float below : limits)
    if (angle < below || below == 90) ++duds;
  return 100.0 * duds / limits.size();
}

tf::TorpedoState at(float run_m, float speed_kn, float depth_m) {
  tf::TorpedoState s;
  s.run_m = run_m;
  s.speed_kn = speed_kn;
  s.depth_m = depth_m;
  return s;
}

// The table's line for the row of that name; empty if there is none.
std::string line_of(const std::vector<tf::TraceRow>& rows, const std::string& name) {
  for (const tf::TraceRow& r : rows)
    if (r.name == name) return tf::table_line(r);
  return "";
}

// The shot's last row, for a torpedo that ended by itself, beside a ship.
tf::TraceRow result_of(const tf::Plan& plan, const tf::RunState& run) {
  tf::Ending end;
  end.nearest_ship_m = 5;
  return tf::end_rows(1, plan, run, end).back();
}

tf::TorpedoState armed(float run_m) {
  tf::TorpedoState s = at(run_m, 30, 4);
  s.armed = true;
  return s;
}

}  // namespace

// -- the settings struct -----------------------------------------------------

TEST_CASE("torpedo settings as built: every group on, rate 1") {
  const tf::Settings s = tf::kDefaultSettings;
  CHECK(tf::rejected(s) == nullptr);
  CHECK(s.multiplier == 1.0f);
  for (const std::uint32_t group : {s.course, s.depth, s.pistol, s.pattern, s.propulsion})
    CHECK(group == 1);
}

TEST_CASE("torpedo settings with a wrong marker or version are rejected") {
  for (int i = 0; i < 8; ++i) {
    tf::Settings s = tf::kDefaultSettings;
    s.magic[i] ^= 0x20;
    CAPTURE(i);
    CHECK(tf::rejected(s) != nullptr);
  }
  tf::Settings s = tf::kDefaultSettings;
  s.version = tf::kSettingsVersion + 1;
  CHECK(tf::rejected(s) != nullptr);
}

// -- the launch roll ---------------------------------------------------------

TEST_CASE("dead torpedo: its chance for each torpedo type") {
  const struct {
    TorpedoType type;
    double pct;
  } expected[] = {
      {TorpedoType::T1, 0.75},   {TorpedoType::Fat1, 0.75}, {TorpedoType::Lut1, 0.75},
      {TorpedoType::T2, 0.75},   {TorpedoType::T3, 0.75},   {TorpedoType::Fat2, 0.75},
      {TorpedoType::Lut2, 0.75}, {TorpedoType::T7, 0.75},   {TorpedoType::T4, 0.9},
      {TorpedoType::T5, 0.9},    {TorpedoType::T11, 0.9},
  };
  for (const auto& e : expected) {
    CAPTURE(static_cast<int>(e.type));
    const tf::Plan plan = order(tf::kDefaultSettings, 1, 1, shot_of(e.type));
    CHECK(dead_chance(plan) == doctest::Approx(e.pct));
  }
  // Many shots; the G7a's early, when it is common enough to count.
  tf::ShotInputs early = shot_of(TorpedoType::T1);
  early.date = {1940, 5, 31};
  CHECK(dead_pct(tf::kDefaultSettings, early) == doctest::Approx(3).epsilon(0.06));
  CHECK(dead_pct(tf::kDefaultSettings, shot_of(TorpedoType::T5)) ==
        doctest::Approx(0.9).epsilon(0.06));
}

TEST_CASE("the player's rate and the propulsion group apply to a dead torpedo") {
  tf::Settings s = tf::kDefaultSettings;
  s.course = s.depth = 0;  // so that the shares never add up to more than 100%
  s.multiplier = 3.0f;
  CHECK(dead_chance(order(s, 1, 1, shot_of(TorpedoType::T2))) == doctest::Approx(2.25));
  s.multiplier = 200.0f;
  tf::Rates only_dead;  // the propulsion group's other fault would halve its share
  only_dead.launch_failure_late = 0;
  CHECK(dead_chance(tf::order_shot(s, 1, 1, shot_of(TorpedoType::T2), nullptr, only_dead)) == 100);
  s.propulsion = 0;
  CHECK(dead_chance(order(s, 1, 1, shot_of(TorpedoType::T2))) == 0);
  CHECK(dead_pct(s, shot_of(TorpedoType::T2)) == 0);
}

TEST_CASE("the launch faults lie in the order of the PRD's table") {
  const auto faults = [](TorpedoType type) {
    std::vector<LaunchFault> out;
    for (const tf::LaunchChance& c : order(tf::kDefaultSettings, 1, 1, shot_of(type)).chances)
      out.push_back(c.fault);
    return out;
  };
  CHECK((faults(TorpedoType::T1) ==
         std::vector<LaunchFault>{LaunchFault::CircularRun, LaunchFault::TurnsBack,
                                  LaunchFault::VeersOff, LaunchFault::ErraticRun,
                                  LaunchFault::SurfaceRunner, LaunchFault::TooDeep,
                                  LaunchFault::Premature, LaunchFault::DeadTorpedo,
                                  LaunchFault::LaunchFailure}));
  CHECK((faults(TorpedoType::T5) ==
         std::vector<LaunchFault>{LaunchFault::HomingFailure, LaunchFault::SurfaceRunner,
                                  LaunchFault::Premature, LaunchFault::DeadTorpedo,
                                  LaunchFault::LaunchFailure}));
  REQUIRE(faults(TorpedoType::T7).size() == 9);
  CHECK(faults(TorpedoType::T7).back() == LaunchFault::StopsEarly);
}

TEST_CASE("launch chances that add up to more than 100% shrink in proportion") {
  std::vector<tf::LaunchChance> chances = {{LaunchFault::DeadTorpedo, 90},
                                           {LaunchFault::DeadTorpedo, 45},
                                           {LaunchFault::DeadTorpedo, 0},
                                           {LaunchFault::DeadTorpedo, 15}};
  tf::shrink_to_100(chances);
  CHECK(chances[0].pct == doctest::Approx(60));
  CHECK(chances[1].pct == doctest::Approx(30));
  CHECK(chances[2].pct == 0);
  CHECK(chances[3].pct == doctest::Approx(10));
}

TEST_CASE("launch chances of 100% or less together stay as they are") {
  std::vector<tf::LaunchChance> chances = {{LaunchFault::DeadTorpedo, 70},
                                           {LaunchFault::DeadTorpedo, 30}};
  tf::shrink_to_100(chances);
  CHECK(chances[0].pct == 70);
  CHECK(chances[1].pct == 30);
}

TEST_CASE("a standing error shrinks with a rate below 1 and never grows; its group off, there is none") {
  tf::Settings s = tf::kDefaultSettings;
  const auto depth_error = [&s](float m) {
    return tf::standing_error(m, s, &tf::Settings::depth);
  };
  CHECK(depth_error(2.0f) == 2.0f);
  s.multiplier = 0.1f;
  CHECK(depth_error(2.0f) == doctest::Approx(0.2));
  CHECK(depth_error(-1.5f) == doctest::Approx(-0.15));
  s.multiplier = 3.0f;
  CHECK(depth_error(2.0f) == 2.0f);
  s.pattern = 0;
  CHECK(depth_error(2.0f) == 2.0f);
  s.depth = 0;
  CHECK(depth_error(2.0f) == 0.0f);
}

TEST_CASE("each group switches off its own faults and no others") {
  const tf::ShotInputs in = shot_of(TorpedoType::T2);
  const auto dead = [&in](const tf::Settings& s) { return dead_chance(order(s, 1, 1, in)); };
  const auto dud = [&in](const tf::Settings& s) { return order(s, 1, 1, in).dud_chances[1].pct; };
  tf::Settings s = tf::kDefaultSettings;
  s.course = s.depth = s.pattern = 0;
  CHECK(dead(s) == doctest::Approx(0.75));
  CHECK(dud(s) == doctest::Approx(50));
  s.propulsion = 0;
  CHECK(dead(s) == 0);
  CHECK(dud(s) == doctest::Approx(50));
  s = tf::kDefaultSettings;
  s.pistol = 0;
  CHECK(dead(s) == doctest::Approx(0.75));
  CHECK(dud(s) == 0);
}

TEST_CASE("the lowest rate gives a tenth of each chance, but a certain dud stays certain") {
  tf::Settings s = tf::kDefaultSettings;
  s.multiplier = 0.1f;
  const tf::Plan plan = order(s, 1, 1, shot_of(TorpedoType::T2));
  CHECK(dead_chance(plan) == doctest::Approx(0.075));
  CHECK(plan.dud_chances[0].pct == 100);
  CHECK(plan.dud_chances[1].pct == doctest::Approx(5));
  CHECK(plan.dud_chances[2].pct == doctest::Approx(0.05));
}

TEST_CASE("every group off: no torpedo fails, and the game's own failures stay off") {
  tf::Settings s = tf::kDefaultSettings;
  s.multiplier = 3.0f;
  s.course = s.depth = s.pistol = s.pattern = s.propulsion = 0;
  for (const TorpedoType type : {TorpedoType::T1, TorpedoType::T2, TorpedoType::T5,
                                 TorpedoType::T7, TorpedoType::Lut2})
    for (int shot = 1; shot <= 2000; ++shot) {
      tf::ShotInputs in = shot_of(type);
      in.date = {1940, 4, 1};
      const tf::Plan plan = order(s, 5, shot, in);
      REQUIRE(plan.launch == LaunchFault::None);
      REQUIRE(plan.fails_below_deg == 0);
      tf::RunState run;
      const tf::StepResult first = tf::step(shot, plan, run, at(0, 30, 4), 0.05f);
      REQUIRE(written(first, tf::Field::FailsBelowDeg) == 0);
      REQUIRE(written(first, tf::Field::StockWaveSensitivity) == 0);
      REQUIRE(first.writes.size() == 2);
    }
}

TEST_CASE("'Dud torpedoes' off: no fault, not even a forced one") {
  tf::Settings s = tf::kDefaultSettings;
  s.multiplier = 100.0f;
  tf::ShotInputs in = shot_of(TorpedoType::T2);
  in.dud_torpedoes_on = false;
  const tf::Forced forced = {LaunchFault::DeadTorpedo, true};
  CHECK(order(s, 1, 1, in).launch == LaunchFault::None);
  CHECK(tf::order_shot(s, 1, 1, in, &forced).launch == LaunchFault::None);
  CHECK(tf::order_shot(s, 1, 1, in, &forced).fails_below_deg == 0);
}

TEST_CASE("'Dud torpedoes' off: the game's own failures stay off, and nothing else is changed") {
  tf::ShotInputs in = shot_of(TorpedoType::T2);
  in.magnetic = true;
  in.wind_ms = 15;
  in.dud_torpedoes_on = false;
  const tf::Forced forced = {LaunchFault::CircularRun, true};
  for (const tf::Forced* f : {static_cast<const tf::Forced*>(nullptr), &forced}) {
    const tf::Plan plan = tf::order_shot(tf::kDefaultSettings, 1, 1, in, f);
    CHECK(plan.standing.empty());
    tf::RunState run;
    const tf::StepResult first = tf::step(1, plan, run, at(0, 30, 4), 0.05f);
    CHECK(written(first, tf::Field::FailsBelowDeg) == 0);
    CHECK(written(first, tf::Field::StockWaveSensitivity) == 0);
    CHECK(first.writes.size() == 2);
    CHECK(tf::step(1, plan, run, at(600, 30, 4), 0.05f).writes.empty());
  }
}

TEST_CASE("h.sie's failures are off for single-player orders and as it had them for all others") {
  constexpr int kSingle = 0, kMultiplayer = 1, kReplay = 2, kLoading = 3, kUnknown = -1;
  for (const int original : {0xFF, 0x01, 0x00}) {
    const auto as_h_sie_had_it = static_cast<std::uint8_t>(original);
    CHECK(tf::hsie_switch(kSingle, as_h_sie_had_it) == 0);
    for (const int mode : {kMultiplayer, kReplay, kLoading, kUnknown})
      CHECK(tf::hsie_switch(mode, as_h_sie_had_it) == original);
  }
}

TEST_CASE("a forced fault ignores its chance and its group") {
  tf::Settings s = tf::kDefaultSettings;
  s.propulsion = 0;
  const tf::Forced dead = {LaunchFault::DeadTorpedo, false};
  CHECK(tf::order_shot(s, 1, 1, shot_of(TorpedoType::T5), &dead).launch == dead.launch);
  s.propulsion = 1;
  s.multiplier = 100.0f;
  const tf::Forced none;
  CHECK(tf::order_shot(s, 1, 1, shot_of(TorpedoType::T5), &none).launch == LaunchFault::None);
}

// -- failure to launch, and stopping early -----------------------------------

TEST_CASE("failure to launch and stopping early: their chance for each type and period") {
  const tf::Date last_early = {1940, 5, 31}, first_middle = {1940, 6, 1},
                 last_middle = {1942, 1, 31}, first_late = {1942, 2, 1};
  const struct {
    TorpedoType type;
    tf::Date date;
    double launch_failure, stops_early;  // -1 = can't happen
  } expected[] = {
      {TorpedoType::T1, last_early, 1, -1},      {TorpedoType::T1, first_middle, 1, -1},
      {TorpedoType::T2, last_early, 1, -1},      {TorpedoType::T3, last_middle, 1, -1},
      {TorpedoType::T1, first_late, 0.5, -1},    {TorpedoType::T3, first_late, 0.5, -1},
      {TorpedoType::Fat1, first_late, 0.5, -1},  {TorpedoType::Fat2, first_late, 0.5, -1},
      {TorpedoType::Lut1, first_late, 0.5, -1},  {TorpedoType::Lut2, first_late, 0.5, -1},
      {TorpedoType::T4, first_late, 5.2, -1},    {TorpedoType::T5, first_late, 5.2, -1},
      {TorpedoType::T11, first_late, 5.2, -1},   {TorpedoType::T7, last_early, 0.5, 5},
      {TorpedoType::T7, first_late, 0.5, 5},
  };
  for (const auto& e : expected) {
    CAPTURE(tf::type_name(e.type));
    tf::ShotInputs in = shot_of(e.type);
    in.date = e.date;
    tf::Settings s = tf::kDefaultSettings;
    const tf::Plan plan = order(s, 1, 1, in);
    CHECK(chance_of(plan, LaunchFault::LaunchFailure) == doctest::Approx(e.launch_failure));
    CHECK(chance_of(plan, LaunchFault::StopsEarly) == doctest::Approx(e.stops_early));
    s.propulsion = 0;
    const tf::Plan off = order(s, 1, 1, in);
    CHECK(share_of(off, LaunchFault::LaunchFailure)->off);
    CHECK((e.stops_early < 0 || share_of(off, LaunchFault::StopsEarly)->off));
  }
}

TEST_CASE("the Expected Failure Rate: a square hit in calm weather, by type, period and pistol") {
  // Every fault that spoils such a shot. Homing torpedoes can also explode in a wake.
  const auto fails = [](TorpedoType type, tf::Date date, bool magnetic) {
    tf::ShotInputs in = shot_of(type);
    in.date = date;
    in.magnetic = magnetic;
    in.set_depth_m = 5;
    const tf::Plan plan = order(tf::kDefaultSettings, 1, 1, in);
    double works = 1;
    for (const tf::LaunchChance& c : plan.chances) works -= c.pct / 100;
    if (magnetic && !plan.magnetic_withdrawn && plan.keel_pct)
      works *= 1 - *plan.keel_pct / 100;
    else if (!plan.dud_chances.empty())
      works *= 1 - plan.dud_chances.back().pct / 100;
    return 100 * (1 - works);
  };
  using T = TorpedoType;
  const struct {
    T type;
    tf::Date date;
    bool magnetic;
    double pct;
  } expected[] = {
      {T::T1, {1940, 5, 15}, false, 26.2},  {T::T2, {1940, 5, 15}, false, 22.6},
      {T::T1, {1940, 5, 15}, true, 38.8},   {T::T2, {1940, 5, 15}, true, 35.2},
      {T::T1, {1941, 6, 15}, false, 12.44}, {T::T2, {1941, 6, 15}, true, 12.44},
      {T::T1, {1943, 9, 15}, false, 4.73},  {T::T3, {1943, 9, 15}, false, 4.73},
      {T::T1, {1943, 9, 15}, true, 7.19},   {T::T3, {1943, 9, 15}, true, 6.2},
      {T::Fat1, {1943, 9, 15}, false, 5.72}, {T::Lut2, {1944, 9, 15}, false, 5.72},
      {T::Fat1, {1943, 9, 15}, true, 8.18}, {T::Lut2, {1944, 9, 15}, true, 7.19},
      {T::T5, {1944, 6, 15}, true, 9.6},    {T::T11, {1945, 1, 15}, true, 9.6},
      {T::T4, {1943, 7, 15}, false, 7.6},   {T::T7, {1944, 6, 15}, false, 9.25},
  };
  for (const auto& e : expected) {
    CAPTURE(tf::type_name(e.type));
    CAPTURE(e.date.year);
    CAPTURE(e.magnetic);
    CHECK(fails(e.type, e.date, e.magnetic) == doctest::Approx(e.pct).epsilon(0.001));
  }
}

TEST_CASE("many shots of every type and period fail as often as the PRD says, each in one way at most") {
  // In the PRD's order: circular run, turns back, veers off, homing failure, erratic run,
  // surface runner, too deep, premature, program failure, dead torpedo, failure to launch,
  // stops early. `total` is their sum.
  constexpr LaunchFault kFaults[] = {
      LaunchFault::CircularRun,    LaunchFault::TurnsBack,   LaunchFault::VeersOff,
      LaunchFault::HomingFailure,  LaunchFault::ErraticRun,  LaunchFault::SurfaceRunner,
      LaunchFault::TooDeep,        LaunchFault::Premature,   LaunchFault::ProgramFailure,
      LaunchFault::DeadTorpedo,    LaunchFault::LaunchFailure, LaunchFault::StopsEarly};
  constexpr bool kMag = true, kImp = false;
  using T = TorpedoType;
  const struct {
    std::vector<TorpedoType> types;
    tf::Date date;
    bool magnetic;
    float speed_kn, wind_ms, latitude_deg, set_depth_m;
    double pct[12];
    double total;
  } cases[] = {
      // Early.
      {{T::T1, T::Fat1, T::Lut1}, {1940, 5, 31}, kImp, 30, 0, 50, 5,
       {1.5, .75, .75, 0, 7, 4, 0, 0, 0, 3, 1, 0}, 18},
      {{T::T1, T::Fat1, T::Lut1}, {1940, 5, 31}, kMag, 30, 0, 50, 5,
       {1.5, .75, .75, 0, 7, 4, 0, 14, 0, 3, 1, 0}, 32},
      {{T::T2, T::T3, T::Fat2, T::Lut2}, {1940, 5, 31}, kImp, 30, 0, 50, 5,
       {1.5, .75, .75, 0, 3, 4, 0, 0, 0, 3, 1, 0}, 14},
      {{T::T2, T::T3, T::Fat2, T::Lut2}, {1940, 5, 31}, kMag, 30, 0, 50, 5,
       {1.5, .75, .75, 0, 3, 4, 0, 14, 0, 3, 1, 0}, 28},
      // Early, with the magnetic pistol withdrawn: at 44 knots, and in autumn 1939.
      {{T::T1}, {1940, 5, 31}, kMag, 44, 0, 50, 5, {1.5, .75, .75, 0, 7, 4, 0, 0, 0, 3, 1, 0}, 18},
      {{T::T1}, {1939, 10, 2}, kMag, 30, 0, 50, 5, {1.5, .75, .75, 0, 7, 4, 0, 0, 0, 3, 1, 0}, 18},
      {{T::T2}, {1939, 11, 7}, kMag, 30, 0, 50, 5, {1.5, .75, .75, 0, 3, 4, 0, 0, 0, 3, 1, 0}, 14},
      // The surface runner's season, and set shallow in rough weather: 12% at most.
      {{T::T2}, {1940, 3, 31}, kImp, 30, 0, 56, 5, {1.5, .75, .75, 0, 3, 6, 0, 0, 0, 3, 1, 0}, 16},
      {{T::T2}, {1940, 3, 31}, kImp, 30, 11, 56, 3.5f,
       {1.5, .75, .75, 0, 3, 12, 0, 0, 0, 3, 1, 0}, 22},
      // Middle: its first and last day.
      {{T::T1, T::T2, T::T3}, {1940, 6, 1}, kMag, 30, 0, 50, 5,
       {1, .5, .5, 0, 1, 2, 4, 0, 0, 2, 1, 0}, 12},
      {{T::T1, T::T2, T::T3}, {1942, 1, 31}, kMag, 30, 0, 50, 5,
       {1, .5, .5, 0, 1, 2, 4, 0, 0, 2, 1, 0}, 12},
      {{T::T2}, {1942, 1, 31}, kImp, 30, 0, 56, 5, {1, .5, .5, 0, 1, 3, 4, 0, 0, 2, 1, 0}, 13},
      // Late, with the magnetic pistol still withdrawn.
      {{T::T1, T::T2, T::T3}, {1942, 2, 1}, kMag, 30, 0, 50, 5,
       {.5, .25, .25, 0, .5, 1, .5, 0, 0, .75, .5, 0}, 4.25},
      {{T::Fat1, T::Fat2, T::Lut1, T::Lut2}, {1942, 11, 30}, kMag, 30, 0, 50, 5,
       {.5, .25, .25, 0, .5, 1, .5, 0, 1, .75, .5, 0}, 5.25},
      // Late prematures.
      {{T::T3}, {1942, 12, 1}, kMag, 30, 0, 50, 5,
       {.5, .25, .25, 0, .5, 1, .5, 1, 0, .75, .5, 0}, 5.25},
      {{T::T3}, {1943, 7, 31}, kMag, 30, 11, 50, 5,
       {.5, .25, .25, 0, .5, 1, .5, 6, 0, .75, .5, 0}, 10.25},
      {{T::Lut2}, {1943, 8, 1}, kMag, 30, 11, 50, 5,
       {.5, .25, .25, 0, .5, 1, .5, 1, 1, .75, .5, 0}, 6.25},
      {{T::T1}, {1943, 8, 1}, kMag, 44, 11, 50, 5,
       {.5, .25, .25, 0, .5, 1, .5, 2, 0, .75, .5, 0}, 6.25},
      // The homing torpedoes, whatever the pistol, and the Walter torpedo.
      {{T::T5, T::T11}, {1944, 6, 15}, kImp, 24, 0, 50, 5,
       {0, 0, 0, 1.2, 0, .3, 0, 2, 0, .9, 5.2, 0}, 9.6},
      {{T::T4}, {1943, 6, 15}, kMag, 20, 0, 50, 5, {0, 0, 0, 1.2, 0, .3, 0, 0, 0, .9, 5.2, 0}, 7.6},
      {{T::T7}, {1944, 1, 15}, kMag, 45, 11, 56, 2,
       {.5, .25, .25, 0, .5, 1, .5, 0, 0, .75, .5, 5}, 9.25},
  };
  for (const auto& c : cases)
    for (const TorpedoType type : c.types) {
      const int shots = c.total < 12 ? 40000 : 10000;  // more where the faults are rare
      tf::ShotInputs in = shot_of(type);
      in.date = c.date;
      in.magnetic = c.magnetic;
      in.speed_kn = c.speed_kn;
      in.wind_ms = c.wind_ms;
      in.latitude_deg = c.latitude_deg;
      in.set_depth_m = c.set_depth_m;
      CAPTURE(tf::type_name(type));
      CAPTURE(c.date.year);
      CAPTURE(c.date.month);
      CAPTURE(c.magnetic);
      int seen[12] = {}, faulty = 0;
      for (int shot = 1; shot <= shots; ++shot) {
        const tf::Plan plan = order(tf::kDefaultSettings, 29, shot, in);
        faulty += plan.launch != LaunchFault::None;
        for (int f = 0; f < 12; ++f) seen[f] += plan.launch == kFaults[f];
        if (shot > 1000) continue;  // slow
        int faults = 0;
        for (const tf::TraceRow& r : tf::order_rows(shot, 1, in, plan))
          faults += std::string(r.kind) == "launch" && r.happened == "yes";
        REQUIRE(faults == (plan.launch != LaunchFault::None ? 1 : 0));
      }
      // Within four standard deviations.
      const auto close = [shots](int n, double pct) {
        const double p = pct / 100, off = 1.0 * n / shots - p;
        return std::fabs(off) <= 4 * std::sqrt(p * (1 - p) / shots);
      };
      int counted = 0;
      for (int f = 0; f < 12; ++f) {
        CAPTURE(tf::name_of(kFaults[f]));
        CAPTURE(100.0 * seen[f] / shots);
        CHECK(close(seen[f], c.pct[f]));
        counted += seen[f];
      }
      CHECK(counted == faulty);
      CHECK(close(faulty, c.total));
    }
}

TEST_CASE("many shots fail to launch or stop early as often as their chances say") {
  const auto pct = [](TorpedoType type, LaunchFault fault) {
    const int shots = 40000;
    int n = 0;
    for (int i = 1; i <= shots; ++i)
      n += order(tf::kDefaultSettings, 3, i, shot_of(type)).launch == fault;
    return 100.0 * n / shots;
  };
  CHECK(pct(TorpedoType::T5, LaunchFault::LaunchFailure) == doctest::Approx(5.2).epsilon(0.06));
  CHECK(pct(TorpedoType::T7, LaunchFault::StopsEarly) == doctest::Approx(5).epsilon(0.06));
}

// -- circular runs, turning back, veering off and erratic runs ---------------

TEST_CASE("the course faults and the erratic run: their chance for each type and period") {
  const tf::Date last_early = {1940, 5, 31}, first_middle = {1940, 6, 1},
                 last_middle = {1942, 1, 31}, first_late = {1942, 2, 1};
  const struct {
    TorpedoType type;
    tf::Date date;
    double circular, turns_back, veers_off, erratic;  // -1 = can't happen
  } expected[] = {
      {TorpedoType::T1, last_early, 1.5, 0.75, 0.75, 7},
      {TorpedoType::Fat1, last_early, 1.5, 0.75, 0.75, 7},
      {TorpedoType::Lut1, last_early, 1.5, 0.75, 0.75, 7},
      {TorpedoType::T2, last_early, 1.5, 0.75, 0.75, 3},
      {TorpedoType::T3, last_early, 1.5, 0.75, 0.75, 3},
      {TorpedoType::Fat2, last_early, 1.5, 0.75, 0.75, 3},
      {TorpedoType::Lut2, last_early, 1.5, 0.75, 0.75, 3},
      {TorpedoType::T1, first_middle, 1, 0.5, 0.5, 1},
      {TorpedoType::T2, last_middle, 1, 0.5, 0.5, 1},
      {TorpedoType::T1, first_late, 0.5, 0.25, 0.25, 0.5},
      {TorpedoType::Lut1, first_late, 0.5, 0.25, 0.25, 0.5},
      {TorpedoType::T2, first_late, 0.5, 0.25, 0.25, 0.5},
      {TorpedoType::Fat2, first_late, 0.5, 0.25, 0.25, 0.5},
      {TorpedoType::T7, last_early, 0.5, 0.25, 0.25, 0.5},  // always the late rate
      {TorpedoType::T7, first_late, 0.5, 0.25, 0.25, 0.5},
      {TorpedoType::T4, first_late, -1, -1, -1, -1},
      {TorpedoType::T5, first_late, -1, -1, -1, -1},
      {TorpedoType::T11, first_late, -1, -1, -1, -1},
  };
  for (const auto& e : expected) {
    CAPTURE(tf::type_name(e.type));
    CAPTURE(e.date.month);
    tf::ShotInputs in = shot_of(e.type);
    in.date = e.date;
    const tf::Plan plan = order(tf::kDefaultSettings, 1, 1, in);
    CHECK(chance_of(plan, LaunchFault::CircularRun) == doctest::Approx(e.circular));
    CHECK(chance_of(plan, LaunchFault::TurnsBack) == doctest::Approx(e.turns_back));
    CHECK(chance_of(plan, LaunchFault::VeersOff) == doctest::Approx(e.veers_off));
    CHECK(chance_of(plan, LaunchFault::ErraticRun) == doctest::Approx(e.erratic));
  }
}

TEST_CASE("many shots get the course faults and the erratic run as often as their chances say") {
  tf::ShotInputs in = shot_of(TorpedoType::T1);
  in.date = {1940, 5, 31};
  const int shots = 60000;
  int circular = 0, turns_back = 0, veers_off = 0, erratic = 0;
  for (int i = 1; i <= shots; ++i) switch (order(tf::kDefaultSettings, 3, i, in).launch) {
      case LaunchFault::CircularRun: ++circular; break;
      case LaunchFault::TurnsBack: ++turns_back; break;
      case LaunchFault::VeersOff: ++veers_off; break;
      case LaunchFault::ErraticRun: ++erratic; break;
      default: break;
    }
  CHECK(100.0 * circular / shots == doctest::Approx(1.5).epsilon(0.1));
  CHECK(100.0 * turns_back / shots == doctest::Approx(0.75).epsilon(0.15));
  CHECK(100.0 * veers_off / shots == doctest::Approx(0.75).epsilon(0.15));
  CHECK(100.0 * erratic / shots == doctest::Approx(7).epsilon(0.05));
}

TEST_CASE("circling and turning belong to the Course group, erratic runs to Depth") {
  const LaunchFault course[] = {LaunchFault::CircularRun, LaunchFault::TurnsBack,
                                LaunchFault::VeersOff};
  tf::Settings s = tf::kDefaultSettings;
  s.course = 0;
  tf::Plan plan = order(s, 1, 1, shot_of(TorpedoType::T2));
  for (const LaunchFault f : course) {
    REQUIRE(share_of(plan, f) != nullptr);
    CHECK(share_of(plan, f)->off);
    CHECK(chance_of(plan, f) == 0);
  }
  CHECK(chance_of(plan, LaunchFault::ErraticRun) == doctest::Approx(0.5));
  s = tf::kDefaultSettings;
  s.depth = s.pistol = s.pattern = s.propulsion = 0;
  s.multiplier = 3;
  plan = order(s, 1, 1, shot_of(TorpedoType::T2));
  CHECK(chance_of(plan, LaunchFault::CircularRun) == doctest::Approx(1.5));
  CHECK(chance_of(plan, LaunchFault::TurnsBack) == doctest::Approx(0.75));
  CHECK(chance_of(plan, LaunchFault::VeersOff) == doctest::Approx(0.75));
  CHECK(chance_of(plan, LaunchFault::ErraticRun) == 0);
  CHECK(share_of(plan, LaunchFault::ErraticRun)->off);
}

// -- the magnetic pistol: withdrawn, and prematures --------------------------

namespace {

tf::ShotInputs magnetic(TorpedoType type, tf::Date date, float speed_kn = 30, float wind_ms = 0) {
  tf::ShotInputs in = shot_of(type);
  in.magnetic = true;
  in.date = date;
  in.speed_kn = speed_kn;
  in.wind_ms = wind_ms;
  return in;
}
double premature_chance(const tf::ShotInputs& in) {
  return chance_of(order(tf::kDefaultSettings, 1, 1, in), LaunchFault::Premature);
}

}  // namespace

TEST_CASE("the magnetic pistol is withdrawn on these days, by type and speed") {
  const struct {
    tf::Date date;
    bool g7a, g7a_fast, g7e;
  } expected[] = {
      {{1939, 9, 1}, false, false, false},   {{1939, 10, 1}, false, false, false},
      {{1939, 10, 2}, true, true, false},    {{1939, 10, 17}, true, true, false},
      {{1939, 10, 18}, true, true, true},    {{1939, 11, 7}, true, true, true},
      {{1939, 11, 8}, false, true, false},   {{1940, 5, 31}, false, true, false},
      {{1940, 6, 1}, true, true, true},      {{1942, 11, 30}, true, true, true},
      {{1942, 12, 1}, true, true, false},    {{1943, 7, 31}, true, true, false},
      {{1943, 8, 1}, false, false, false},   {{1945, 5, 1}, false, false, false},
  };
  const auto withdrawn = [](TorpedoType type, tf::Date date, float speed_kn) {
    return order(tf::kDefaultSettings, 1, 1, magnetic(type, date, speed_kn)).magnetic_withdrawn;
  };
  for (const auto& e : expected) {
    CAPTURE(e.date.year);
    CAPTURE(e.date.month);
    CAPTURE(e.date.day);
    for (const TorpedoType type : {TorpedoType::T1, TorpedoType::Fat1, TorpedoType::Lut1}) {
      CHECK(withdrawn(type, e.date, 30) == e.g7a);
      CHECK(withdrawn(type, e.date, 40) == e.g7a);
      CHECK(withdrawn(type, e.date, 44) == e.g7a_fast);
    }
    for (const TorpedoType type :
         {TorpedoType::T2, TorpedoType::T3, TorpedoType::Fat2, TorpedoType::Lut2})
      CHECK(withdrawn(type, e.date, 30) == e.g7e);
    for (const TorpedoType type :
         {TorpedoType::T4, TorpedoType::T5, TorpedoType::T11, TorpedoType::T7})
      CHECK_FALSE(withdrawn(type, e.date, 44));
  }
}

TEST_CASE("the withdrawal follows the pistol group and 'Dud torpedoes', not the rate") {
  tf::ShotInputs in = magnetic(TorpedoType::T2, {1941, 1, 1});
  tf::Settings s = tf::kDefaultSettings;
  s.multiplier = 0.1f;
  CHECK(order(s, 1, 1, in).magnetic_withdrawn);
  s.pistol = 0;
  CHECK_FALSE(order(s, 1, 1, in).magnetic_withdrawn);
  s.pistol = 1;
  in.dud_torpedoes_on = false;
  CHECK_FALSE(order(s, 1, 1, in).magnetic_withdrawn);
}

TEST_CASE("premature: its chance by type, date and weather, none while withdrawn") {
  const struct {
    TorpedoType type;
    tf::Date date;
    float speed_kn, wind_ms;
    double pct;  // -1 = can't happen
  } expected[] = {
      {TorpedoType::T1, {1939, 10, 1}, 44, 0, 14},   {TorpedoType::T1, {1939, 10, 2}, 30, 0, 0},
      {TorpedoType::T1, {1939, 11, 8}, 30, 0, 14},   {TorpedoType::T1, {1939, 11, 8}, 44, 0, 0},
      {TorpedoType::T2, {1939, 10, 17}, 30, 15, 14}, {TorpedoType::T2, {1939, 10, 18}, 30, 0, 0},
      {TorpedoType::T2, {1940, 5, 31}, 30, 0, 14},   {TorpedoType::T2, {1940, 6, 1}, 30, 0, 0},
      {TorpedoType::T2, {1942, 11, 30}, 30, 15, 0},  {TorpedoType::T2, {1942, 12, 1}, 30, 10, 1},
      {TorpedoType::T3, {1942, 12, 1}, 30, 10.1f, 6}, {TorpedoType::Fat2, {1943, 7, 31}, 30, 10.1f, 6},
      {TorpedoType::T3, {1943, 8, 1}, 30, 10.1f, 1}, {TorpedoType::Lut2, {1944, 6, 1}, 30, 0, 1},
      {TorpedoType::Fat1, {1943, 7, 31}, 30, 15, 0}, {TorpedoType::Fat1, {1943, 8, 1}, 30, 15, 2},
      {TorpedoType::Lut1, {1944, 6, 1}, 44, 0, 2},   {TorpedoType::T5, {1943, 10, 1}, 24.5f, 15, 2},
      {TorpedoType::T11, {1945, 1, 1}, 24.5f, 0, 2}, {TorpedoType::T4, {1943, 7, 1}, 20, 15, -1},
      {TorpedoType::T7, {1944, 6, 1}, 45, 15, -1},
  };
  for (const auto& e : expected) {
    CAPTURE(tf::type_name(e.type));
    CAPTURE(e.date.year);
    CAPTURE(e.date.month);
    CAPTURE(e.date.day);
    tf::ShotInputs in = magnetic(e.type, e.date, e.speed_kn, e.wind_ms);
    CHECK(premature_chance(in) == doctest::Approx(e.pct));
    // Set to impact, only a homing torpedo can still do it.
    in.magnetic = false;
    const bool homing = e.type == TorpedoType::T5 || e.type == TorpedoType::T11;
    CHECK(premature_chance(in) == doctest::Approx(homing || e.pct < 0 ? e.pct : 0));
  }
}

TEST_CASE("premature: the trace says when rough weather raised its chance") {
  const auto note = [](float wind_ms) {
    const tf::ShotInputs in = magnetic(TorpedoType::T3, {1943, 1, 1}, 30, wind_ms);
    return line_of(tf::order_rows(1, 1, in, order(tf::kDefaultSettings, 1, 1, in)), "premature");
  };
  CHECK(note(15) == "1\t0.00\tnote\tpremature\t\t\t\trough weather 6%\n");
  CHECK(note(5).find("\tlaunch\tpremature\t1.00\t") != std::string::npos);
}

TEST_CASE("no explosion under the keel: 10% early, 1% after that, G7a and G7e only") {
  const struct {
    TorpedoType type;
    tf::Date date;
    double pct;
  } expected[] = {{TorpedoType::T1, {1940, 5, 31}, 10}, {TorpedoType::T1, {1940, 6, 1}, 1},
                  {TorpedoType::T2, {1940, 5, 31}, 10}, {TorpedoType::T2, {1940, 6, 1}, 1},
                  {TorpedoType::T2, {1942, 12, 1}, 1},  {TorpedoType::Lut2, {1944, 6, 1}, 1}};
  for (const auto& e : expected) {
    CAPTURE(tf::type_name(e.type));
    CAPTURE(e.pct);
    const tf::ShotInputs in = magnetic(e.type, e.date);
    int fail = 0;
    const int shots = 40000;
    for (int i = 1; i <= shots; ++i) fail += order(tf::kDefaultSettings, 9, i, in).no_keel_explosion;
    CHECK(100.0 * fail / shots == doctest::Approx(e.pct).epsilon(0.1));
    CHECK(order(tf::kDefaultSettings, 9, 1, in).keel_pct == doctest::Approx(e.pct));
    tf::Settings s = tf::kDefaultSettings;
    s.multiplier = 3;
    CHECK(order(s, 9, 1, in).keel_pct == doctest::Approx(3 * e.pct));
    s.pistol = 0;
    CHECK(order(s, 9, 1, in).keel_pct == 0);
  }
  const tf::Forced forced = [] {
    tf::Forced f;
    REQUIRE(tf::add_fault_named("no_keel_explosion", f));
    return f;
  }();
  for (const TorpedoType type :
       {TorpedoType::T4, TorpedoType::T5, TorpedoType::T11, TorpedoType::T7}) {
    const tf::ShotInputs in = magnetic(type, {1944, 6, 1});
    const tf::Plan plan = tf::order_shot(tf::kDefaultSettings, 1, 1, in, &forced);
    CHECK_FALSE(plan.no_keel_explosion);
    CHECK(line_of(tf::order_rows(1, 1, in, plan), "not_possible").find("no_keel_explosion") !=
          std::string::npos);
    CHECK(line_of(tf::order_rows(1, 1, in, plan), "no_keel_explosion").empty());
  }
}

TEST_CASE("the roll for the keel explosion has its line, rolled, forced or switched off") {
  const tf::ShotInputs in = magnetic(TorpedoType::T2, {1940, 1, 1});
  tf::Plan plan = order(tf::kDefaultSettings, 1, 1, in);
  plan.keel_rolled = 6.5;
  plan.no_keel_explosion = true;
  CHECK(line_of(tf::order_rows(1, 1, in, plan), "no_keel_explosion") ==
        "1\t0.00\troll\tno_keel_explosion\t10.00\t6.50\tyes\twon't explode under a ship\n");
  plan.no_keel_explosion = false;
  CHECK(line_of(tf::order_rows(1, 1, in, plan), "no_keel_explosion") ==
        "1\t0.00\troll\tno_keel_explosion\t10.00\t6.50\tno\tworks\n");
  tf::Forced none;
  CHECK(line_of(tf::order_rows(1, 1, in, tf::order_shot(tf::kDefaultSettings, 1, 1, in, &none)),
                "no_keel_explosion")
            .find("\t10.00\tforced\tno\t") != std::string::npos);
  tf::Settings s = tf::kDefaultSettings;
  s.pistol = 0;
  CHECK(line_of(tf::order_rows(1, 1, in, order(s, 1, 1, in)), "no_keel_explosion")
            .find("roll\tno_keel_explosion\toff\t") != std::string::npos);
}

TEST_CASE("the trace notes a magnetic pistol that is withdrawn") {
  tf::ShotInputs in = magnetic(TorpedoType::T2, {1942, 6, 15});
  const auto note = [&in] {
    return line_of(tf::order_rows(1, 1, in, order(tf::kDefaultSettings, 1, 1, in)),
                   "magnetic_pistol");
  };
  CHECK(note() == "1\t0.00\tnote\tmagnetic_pistol\t\t\t\twithdrawn on this date: works as impact\n");
  in.magnetic = false;
  CHECK(note().empty());
}

// -- depth: the normal error -------------------------------------------------

namespace {

// How much deeper than set each of many torpedoes without a Launch Fault is steered,
// in metres.
std::vector<float> depth_errors(const tf::Settings& s, const tf::ShotInputs& in,
                                float set_depth_m = 10) {
  const tf::Forced none;
  std::vector<float> out;
  for (int shot = 1; shot <= 8000; ++shot) {
    const tf::Plan plan = tf::order_shot(s, 5, shot, in, &none);
    tf::RunState run;
    tf::TorpedoState start = at(0, in.speed_kn, 1);
    start.set_depth_m = set_depth_m;
    const float to = written(tf::step(shot, plan, run, start, 0.05f), tf::Field::SetDepthM);
    out.push_back(to < 0 ? 0 : to - set_depth_m);
  }
  std::sort(out.begin(), out.end());
  return out;
}
// The error that this share of them stays below.
float below(const std::vector<float>& sorted, double share) {
  return sorted[static_cast<std::size_t>(share * (sorted.size() - 1))];
}

tf::ShotInputs g7a_at(float speed_kn, tf::Date date) {
  tf::ShotInputs in = shot_of(TorpedoType::T1);
  in.speed_kn = speed_kn;
  in.date = date;
  return in;
}

}  // namespace

TEST_CASE("early depth error: evenly spread from 0 to 2.7 m too deep, to 1.9 m for a G7a at 44 kn") {
  const struct {
    TorpedoType type;
    float speed_kn;
    double most;
  } expected[] = {{TorpedoType::T1, 40, 2.7},
                  {TorpedoType::T1, 44, 1.9},
                  {TorpedoType::Lut1, 44, 1.9},
                  {TorpedoType::T2, 30, 2.7}};
  for (const auto& e : expected) {
    CAPTURE(static_cast<int>(e.type));
    CAPTURE(e.speed_kn);
    tf::ShotInputs in = shot_of(e.type);
    in.speed_kn = e.speed_kn;
    in.date = {1940, 5, 31};
    const std::vector<float> m = depth_errors(tf::kDefaultSettings, in);
    CHECK(m.front() >= 0);
    CHECK(below(m, 0.25) == doctest::Approx(e.most * 0.25).epsilon(0.05));
    CHECK(below(m, 0.5) == doctest::Approx(e.most * 0.5).epsilon(0.05));
    CHECK(below(m, 0.75) == doctest::Approx(e.most * 0.75).epsilon(0.05));
    CHECK(m.back() <= e.most + 0.001);
    CHECK(m.back() > e.most - 0.02);
  }
}

TEST_CASE("late depth error: up to 1.5 m either way, small ones most common, for every type") {
  for (const TorpedoType type : {TorpedoType::T1, TorpedoType::T5, TorpedoType::T7,
                                 TorpedoType::Lut2}) {
    CAPTURE(static_cast<int>(type));
    tf::ShotInputs in = shot_of(type);
    in.speed_kn = 44;
    in.date = {1940, 6, 1};
    const std::vector<float> m = depth_errors(tf::kDefaultSettings, in);
    CHECK(m.front() >= -1.501f);
    CHECK(m.front() < -1.45f);
    CHECK(m.back() <= 1.501f);
    CHECK(m.back() > 1.45f);
    CHECK(below(m, 0.5) == doctest::Approx(0).scale(1).epsilon(0.03));
    // In a triangle, an eighth of it lies beyond half its width on each side.
    CHECK(below(m, 0.125) == doctest::Approx(-0.75).epsilon(0.05));
    CHECK(below(m, 0.875) == doctest::Approx(0.75).epsilon(0.05));
  }
}

TEST_CASE("the depth error never lifts a torpedo above 1 m, and one set to 1 m can still run deep") {
  const tf::ShotInputs in = shot_of(TorpedoType::T2);
  const std::vector<float> two = depth_errors(tf::kDefaultSettings, in, 2);
  CHECK(two.front() == doctest::Approx(-1));
  CHECK(two.back() > 1.4f);
  const std::vector<float> one = depth_errors(tf::kDefaultSettings, in, 1);
  CHECK(one.front() == 0);
  CHECK(one.back() > 1.4f);
}

TEST_CASE("the depth error follows the depth group and a rate below 1") {
  const tf::ShotInputs in = g7a_at(30, {1940, 1, 1});
  tf::Settings s = tf::kDefaultSettings;
  s.multiplier = 0.1f;
  CHECK(depth_errors(s, in).back() == doctest::Approx(0.27).epsilon(0.02));
  s.multiplier = 3;
  CHECK(depth_errors(s, in).back() == doctest::Approx(2.7).epsilon(0.01));
  s.depth = 0;
  CHECK(depth_errors(s, in).back() == 0);
}

TEST_CASE("a torpedo that runs too deep does so on top of its depth error") {
  const tf::Forced too_deep = {LaunchFault::TooDeep}, none;
  const tf::ShotInputs in = g7a_at(30, {1940, 1, 1});
  bool below_both = false;
  for (int shot = 1; shot <= 200; ++shot) {
    const auto depth = [&](const tf::Forced& f) {
      const tf::Plan plan = tf::order_shot(tf::kDefaultSettings, 1, shot, in, &f);
      tf::RunState run;
      tf::TorpedoState start = at(0, 30, 1);
      start.set_depth_m = 4;
      tf::step(shot, plan, run, start, 0.05f);
      return run.steers_to_m;
    };
    const float more = depth(too_deep) - depth(none);
    REQUIRE(more >= 0.999f);
    REQUIRE(more <= 3.001f);
    below_both = below_both || depth(too_deep) > 4 + 2.7f;
  }
  CHECK(below_both);
}

TEST_CASE("the depth error's row gives its size and the range it came from") {
  const auto row = [](const tf::Settings& s, const tf::ShotInputs& in) {
    tf::Plan plan = order(s, 1, 1, in);
    return row_of(tf::order_rows(1, 1, in, plan), "standing", "depth_error");
  };
  tf::Settings s = tf::kDefaultSettings;
  const auto range = [](const tf::TraceRow& r) { return r.detail.substr(r.detail.find(" m ") + 3); };
  CHECK(range(row(s, g7a_at(30, {1940, 1, 1}))) == "(range 0 to +2.7)");
  CHECK(range(row(s, g7a_at(44, {1940, 1, 1}))) == "(range 0 to +1.9)");
  CHECK(range(row(s, shot_of(TorpedoType::T2))) == "(range -1.5 to +1.5)");
  s.multiplier = 0.5f;
  CHECK(range(row(s, g7a_at(44, {1940, 1, 1}))) == "(range 0 to +0.95)");
  s.depth = 0;
  const tf::TraceRow off = row(s, shot_of(TorpedoType::T2));
  CHECK(off.chance_pct == "off");
  CHECK(off.detail.empty());
}

// -- depth: running too deep -------------------------------------------------

TEST_CASE("too deep: its chance on both sides of each date, by type") {
  const struct {
    tf::Date date;
    double pct;
  } expected[] = {{{1939, 9, 1}, 0},  {{1940, 5, 31}, 0},  {{1940, 6, 1}, 4},
                  {{1942, 1, 31}, 4}, {{1942, 2, 1}, 0.5}, {{1945, 4, 1}, 0.5}};
  const auto pct = [](TorpedoType type, tf::Date date) {
    tf::ShotInputs in = shot_of(type);
    in.date = date;
    return chance_of(order(tf::kDefaultSettings, 1, 1, in), LaunchFault::TooDeep);
  };
  for (const auto& e : expected) {
    CAPTURE(e.date.year);
    CAPTURE(e.date.month);
    for (const TorpedoType type : {TorpedoType::T1, TorpedoType::Fat1, TorpedoType::Lut1,
                                   TorpedoType::T2, TorpedoType::T3, TorpedoType::Fat2,
                                   TorpedoType::Lut2})
      CHECK(pct(type, e.date) == doctest::Approx(e.pct));
    for (const TorpedoType type : {TorpedoType::T4, TorpedoType::T5, TorpedoType::T11})
      CHECK(pct(type, e.date) == -1);
  }
  CHECK(pct(TorpedoType::T7, {1945, 1, 1}) == doctest::Approx(0.5));
  CHECK(pct(TorpedoType::T7, {1940, 1, 1}) == doctest::Approx(0.5));  // always the late rate
}

TEST_CASE("a torpedo that runs too deep goes 1 to 3 m below what it was set to") {
  float least = 100, most = 0;
  for (int shot = 1; shot <= 2000; ++shot) {
    tf::Plan plan;
    plan.shot = shot;
    plan.launch = LaunchFault::TooDeep;
    tf::RunState run;
    tf::TorpedoState start = at(0, 30, 1);
    start.set_depth_m = 5;
    const float deeper = written(tf::step(shot, plan, run, start, 0.05f), tf::Field::SetDepthM) - 5;
    least = std::min(least, deeper);
    most = std::max(most, deeper);
    REQUIRE(tf::step(shot, plan, run, at(1, 30, 1), 0.05f).writes.empty());
  }
  CHECK(least >= 1);
  CHECK(least < 1.02f);
  CHECK(most <= 3);
  CHECK(most > 2.98f);
}

// -- depth: surface runners: their chance ------------------------------------

namespace {

struct SurfaceCase {
  tf::Date date;
  float latitude_deg, set_depth_m, wind_ms;
  double pct;
};
tf::ShotInputs surface_shot(TorpedoType type, const SurfaceCase& c) {
  tf::ShotInputs in = shot_of(type);
  in.date = c.date;
  in.latitude_deg = c.latitude_deg;
  in.set_depth_m = c.set_depth_m;
  in.wind_ms = c.wind_ms;
  return in;
}
tf::LaunchChance surface_chance(const tf::ShotInputs& in, const tf::Rates& rates = tf::Rates()) {
  for (const tf::LaunchChance& c :
       tf::order_shot(tf::kDefaultSettings, 1, 1, in, nullptr, rates).chances)
    if (c.fault == LaunchFault::SurfaceRunner) return c;
  return {LaunchFault::None, -1};
}

}  // namespace

TEST_CASE("surface runner: its chance on both sides of each limit") {
  const SurfaceCase cases[] = {
      {{1939, 10, 1}, 60, 5, 5, 4},
      {{1940, 5, 31}, 60, 5, 5, 4},
      {{1940, 6, 1}, 60, 5, 5, 2},
      {{1941, 7, 1}, 60, 5, 5, 2},
      {{1942, 1, 31}, 50, 5, 5, 2},
      {{1942, 2, 1}, 50, 5, 5, 1},
      {{1942, 7, 1}, 60, 5, 5, 1},
      // December to March, north of 55 N: half as much again.
      {{1940, 2, 15}, 60, 5, 5, 6},
      {{1940, 11, 30}, 60, 5, 5, 2},
      {{1940, 12, 1}, 60, 5, 5, 3},
      {{1941, 1, 15}, 60, 5, 5, 3},
      {{1941, 3, 31}, 60, 5, 5, 3},
      {{1941, 4, 1}, 60, 5, 5, 2},
      {{1941, 1, 15}, 55.1f, 5, 5, 3},
      {{1941, 1, 15}, 55, 5, 5, 2},
      {{1941, 1, 15}, -60, 5, 5, 2},
      {{1943, 1, 15}, 60, 5, 5, 1.5},
      // Set shallower than 3 m, or than 4 m in rough weather.
      {{1941, 7, 1}, 60, 2.9f, 5, 4},
      {{1941, 7, 1}, 60, 3, 5, 2},
      {{1941, 7, 1}, 60, 2.9999998f, 5, 2},  // 3 m, as the game's sums can give it
      {{1941, 7, 1}, 60, 3, 10.1f, 4},
      {{1941, 7, 1}, 60, 3, 10, 2},
      {{1941, 7, 1}, 60, 3.9f, 15, 4},
      {{1941, 7, 1}, 60, 4, 15, 2},
      {{1941, 7, 1}, 60, 2, 15, 4},  // doubled once, not twice
      // Both.
      {{1940, 1, 15}, 60, 2.9f, 5, 12},
      {{1941, 1, 15}, 60, 2.9f, 5, 6},
      {{1941, 1, 15}, 60, 3.9f, 15, 6},
      {{1943, 1, 15}, 60, 2.9f, 5, 3},
  };
  for (const SurfaceCase& c : cases) {
    CAPTURE(c.date.year);
    CAPTURE(c.date.month);
    CAPTURE(c.date.day);
    CAPTURE(c.latitude_deg);
    CAPTURE(c.set_depth_m);
    CAPTURE(c.wind_ms);
    for (const TorpedoType type : {TorpedoType::T1, TorpedoType::Fat1, TorpedoType::Lut1,
                                   TorpedoType::T2, TorpedoType::T3, TorpedoType::Fat2,
                                   TorpedoType::Lut2})
      CHECK(surface_chance(surface_shot(type, c)).pct == doctest::Approx(c.pct));
    // Flat rates, whatever the season, the depth and the weather.
    for (const TorpedoType type : {TorpedoType::T4, TorpedoType::T5, TorpedoType::T11})
      CHECK(surface_chance(surface_shot(type, c)).pct == doctest::Approx(0.3));
    CHECK(surface_chance(surface_shot(TorpedoType::T7, c)).pct == doctest::Approx(1));
  }
}

TEST_CASE("surface runner: at most 12% before the player's rate, which comes on top") {
  const SurfaceCase worst = {{1940, 1, 15}, 60, 2, 15, 12};
  const tf::ShotInputs in = surface_shot(TorpedoType::T1, worst);
  tf::Rates rates;
  rates.surface_runner_early = 6;
  CHECK(surface_chance(in, rates).pct == doctest::Approx(12));
  tf::Settings s = tf::kDefaultSettings;
  s.multiplier = 3;
  CHECK(chance_of(order(s, 1, 1, in), LaunchFault::SurfaceRunner) == doctest::Approx(36));
}

TEST_CASE("surface runner: the trace says which rules changed the chance") {
  const auto why = [](const SurfaceCase& c) {
    return surface_chance(surface_shot(TorpedoType::T1, c)).why;
  };
  CHECK(why({{1941, 7, 1}, 60, 5, 15}) == "");
  CHECK(why({{1941, 1, 1}, 60, 5, 5}) == "winter north of 55 N 3%");
  CHECK(why({{1941, 7, 1}, 60, 2.5f, 5}) == "doubled (set 2.5 m) = 4%");
  CHECK(why({{1939, 12, 9}, 58.3f, 3.5f, 12}) ==
        "winter north of 55 N 6%, doubled (set 3.5 m, rough) = 12%");
}

// -- duds --------------------------------------------------------------------

TEST_CASE("duds: the chance on both sides of every angle and date limit") {
  const struct {
    bool late;
    double angle, pct;
  } expected[] = {
      {false, 1, 100},   {false, 9.9, 100}, {false, 10.1, 75}, {false, 20.9, 75},
      {false, 21.1, 33}, {false, 49.9, 33}, {false, 50.1, 10}, {false, 90, 10},
      {true, 1, 100},    {true, 5.9, 100},  {true, 6.1, 50},   {true, 9.9, 50},
      {true, 10.1, 0.5}, {true, 50.1, 0.5}, {true, 90, 0.5},
  };
  tf::ShotInputs in = shot_of(TorpedoType::T1);
  in.date = {1940, 5, 31};
  const std::vector<float> early = dud_limits(tf::kDefaultSettings, in);
  in.date = {1940, 6, 1};
  const std::vector<float> late = dud_limits(tf::kDefaultSettings, in);
  in.date = {1942, 1, 31};
  CHECK(dud_limits(tf::kDefaultSettings, in) == late);  // no change in February 1942
  in.date = {1942, 2, 1};
  CHECK(dud_limits(tf::kDefaultSettings, in) == late);
  for (const auto& e : expected) {
    CAPTURE(e.late);
    CAPTURE(e.angle);
    CHECK(dud_pct(e.late ? late : early, e.angle) ==
          doctest::Approx(e.pct).epsilon(e.pct < 1 ? 0.15 : 0.03));
  }
  // The other G7a and G7e torpedoes are no different, shot by shot.
  for (const TorpedoType type : {TorpedoType::Fat1, TorpedoType::Lut1, TorpedoType::T2,
                                 TorpedoType::T3, TorpedoType::Fat2, TorpedoType::Lut2})
    for (const tf::Date date : {tf::Date{1940, 5, 31}, tf::Date{1940, 6, 1}})
      for (int shot = 1; shot <= 500; ++shot) {
        CAPTURE(static_cast<int>(type));
        tf::ShotInputs a = shot_of(TorpedoType::T1), b = shot_of(type);
        a.date = b.date = date;
        CHECK(order(tf::kDefaultSettings, 11, shot, a).fails_below_deg ==
              order(tf::kDefaultSettings, 11, shot, b).fails_below_deg);
      }
}

TEST_CASE("homing, contact homing and Walter torpedoes are never duds, not even forced ones") {
  const tf::Forced dud = {LaunchFault::None, true};
  for (const TorpedoType type :
       {TorpedoType::T4, TorpedoType::T5, TorpedoType::T11, TorpedoType::T7}) {
    CAPTURE(static_cast<int>(type));
    const tf::ShotInputs in = shot_of(type);
    CHECK(order(tf::kDefaultSettings, 11, 1, in).dud_chances.empty());
    const tf::Plan forced = tf::order_shot(tf::kDefaultSettings, 1, 1, in, &dud);
    CHECK(forced.fails_below_deg == 0);
    // The game's own chances are still overwritten: a T V's are nonsense.
    tf::RunState run;
    CHECK(written(tf::step(1, forced, run, at(0, 30, 1), 0.05f), tf::Field::FailsBelowDeg) == 0);
    // And the tester is told.
    const std::vector<tf::TraceRow> rows = tf::order_rows(1, 1, in, forced);
    REQUIRE(rows.size() > 1);
    CHECK(tf::table_line(rows[1]).find("note\tnot_possible\t\t\t\tdud was forced") != std::string::npos);
  }
}

TEST_CASE("the player's rate and the pistol group apply to duds") {
  tf::Settings s = tf::kDefaultSettings;
  tf::ShotInputs in = shot_of(TorpedoType::T2);
  in.date = {1940, 1, 1};
  s.multiplier = 3.0f;
  const std::vector<float> triple = dud_limits(s, in);
  CHECK(dud_pct(triple, 15) == 100);  // capped
  CHECK(dud_pct(triple, 90) == doctest::Approx(30).epsilon(0.03));
  s.multiplier = 0.1f;
  CHECK(dud_pct(dud_limits(s, in), 1) == 100);  // the pistol can't work there at any rate
  CHECK(dud_pct(dud_limits(s, in), 15) == doctest::Approx(7.5).epsilon(0.03));
  s.multiplier = 0.5f;
  for (const tf::Date date : {tf::Date{1940, 5, 31}, tf::Date{1940, 6, 1}, tf::Date{1942, 2, 1}}) {
    CAPTURE(date.year);
    tf::ShotInputs then = in;
    then.date = date;
    const std::vector<tf::DudChance> half = order(s, 1, 1, then).dud_chances;
    REQUIRE(half.size() >= 3);
    CHECK(half[0].pct == 100);
    CHECK(half[1].pct == doctest::Approx(date.month == 5 ? 37.5 : 25));
    CHECK(half.back().pct == doctest::Approx(date.month == 5 ? 5 : 0.25));
  }
  s.multiplier = 1.0f;
  s.pistol = 0;
  CHECK(dud_pct(dud_limits(s, in), 1) == 0);
}

TEST_CASE("the pistol's pairs make the game fail a torpedo on the right side of its limit") {
  // The game's rule: the first pair whose cosine from square-on isn't below the
  // hit's counts, and the torpedo fails when a number from 0 to 1 is below its chance.
  const auto chance_at = [](float limit, double cosine) {
    for (const tf::DudPair& p : tf::dud_pairs(limit))
      if (cosine <= p.cosine) return p.chance;
    return -1.0f;
  };
  const struct {
    float limit;
    double cosine;  // sines of the angles named, from a table
    bool fails;
  } expected[] = {
      {6, 0.1028, true},   {6, 0.1063, false},     // 5.9 and 6.1 degrees
      {10, 0.1719, true},  {10, 0.1754, false},    // 9.9 and 10.1
      {21, 0.3567, true},  {21, 0.3600, false},    // 20.9 and 21.1
      {50, 0.7649, true},  {50, 0.7672, false},    // 49.9 and 50.1
      {90, 0.0175, true},  {90, 1.0, true},        // 1 and square
      {0, 0.0175, false},  {0, 1.0, false},
  };
  for (const auto& e : expected) {
    CAPTURE(e.limit);
    CAPTURE(e.cosine);
    const float chance = chance_at(e.limit, e.cosine);
    if (e.fails)
      CHECK(chance > 1);  // the game's number can round up to 1
    else
      CHECK(chance == 0);
  }
}

TEST_CASE("a forced dud fails at every angle; a shot forced without one at none") {
  const tf::ShotInputs in = shot_of(TorpedoType::T1);
  const tf::Forced dud = {LaunchFault::None, true}, none;
  for (int shot = 1; shot <= 300; ++shot) {
    CHECK(tf::order_shot(tf::kDefaultSettings, 1, shot, in, &dud).fails_below_deg == 90);
    CHECK(tf::order_shot(tf::kDefaultSettings, 1, shot, in, &none).fails_below_deg == 0);
  }
}

TEST_CASE("a torpedo that failed on contact fails at every later one") {
  tf::Plan plan;
  plan.fails_below_deg = 10;
  tf::RunState run;
  CHECK(written(tf::step(1, plan, run, armed(0), 0.05f), tf::Field::FailsBelowDeg) == 10);
  tf::TorpedoState hit = armed(400);
  hit.touched = true;
  const tf::StepResult first = tf::step(1, plan, run, hit, 0.05f);
  CHECK(written(first, tf::Field::FailsBelowDeg) == 90);
  REQUIRE(first.rows.size() == 1);
  CHECK(first.rows[0].name == "dud");
  CHECK(result_of(plan, run).name == "dud");
}

TEST_CASE("a hard hit that fails takes the pistol with it, and is a dud all the same") {
  tf::Plan plan;
  plan.fails_below_deg = 90;
  tf::RunState run;
  tf::step(1, plan, run, armed(0), 0.05f);
  tf::step(1, plan, run, armed(400), 0.05f);
  tf::TorpedoState hit = at(401, 0, 4);  // stopped, and not armed any more
  hit.touched = true;
  tf::step(1, plan, run, hit, 0.05f);
  CHECK(result_of(plan, run).name == "dud");
}

TEST_CASE("a contact before arming is no dud, and changes nothing for a later one") {
  tf::Plan plan;
  plan.fails_below_deg = 21;
  tf::RunState run;
  tf::step(1, plan, run, at(0, 30, 1), 0.05f);
  tf::TorpedoState hit = at(100, 30, 4);
  hit.touched = true;
  const tf::StepResult r = tf::step(1, plan, run, hit, 0.05f);
  CHECK(r.writes.empty());
  REQUIRE(r.rows.size() == 1);
  CHECK(r.rows[0].name == "contact");
  CHECK(result_of(plan, run).name == "none");
}

TEST_CASE("a torpedo without a dud still explodes after brushing past something") {
  const tf::Plan plan;
  tf::RunState run;
  tf::step(1, plan, run, armed(0), 0.05f);
  tf::TorpedoState hit = armed(400);
  hit.touched = true;
  CHECK(tf::step(1, plan, run, hit, 0.05f).writes.empty());
  CHECK(result_of(plan, run).name == "none");
}

TEST_CASE("the dud's row says how it was rolled and below which angle it fails") {
  tf::ShotInputs in = shot_of(TorpedoType::T2);
  in.date = {1940, 1, 1};
  tf::Plan plan = order(tf::kDefaultSettings, 1, 1, in);
  plan.dud_rolled = 40;
  plan.fails_below_deg = 21;
  CHECK(line_of(tf::order_rows(1, 1, in, plan), "dud") ==
        "1\t0.00\troll\tdud\t\t40.00\t\tfails if it hits below 21 degrees "
        "(below 10: 100.00%, 21: 75.00%, 50: 33.00%, 90: 10.00%)\n");
  const tf::Forced dud = {LaunchFault::DeadTorpedo, true};
  const tf::TraceRow forced = row_of(
      tf::order_rows(1, 1, in, tf::order_shot(tf::kDefaultSettings, 1, 1, in, &dud)), "roll", "dud");
  CHECK(forced.rolled == "forced");
}

// -- the rolls themselves ----------------------------------------------------

TEST_CASE("a roll depends on seed, shot and purpose, and on nothing else") {
  const double r = tf::roll_pct(42, 5, "launch");
  // Whatever else is rolled in between, and in whatever order.
  for (int shot = 1; shot <= 50; ++shot) tf::roll_pct(42, shot, "something else");
  CHECK(tf::roll_pct(42, 5, "launch") == r);
  CHECK(tf::roll_pct(43, 5, "launch") != r);
  CHECK(tf::roll_pct(42, 6, "launch") != r);
  CHECK(tf::roll_pct(42, 5, "something else") != r);
}

TEST_CASE("rolls are spread evenly over 0 to 100, for neighbouring shots and seeds") {
  int by_shot[10] = {}, by_seed[10] = {};
  const int n = 100000;
  for (int i = 1; i <= n; ++i) {
    const double a = tf::roll_pct(1, i, "launch");
    const double b = tf::roll_pct(static_cast<std::uint32_t>(i), 1, "launch");
    REQUIRE((a >= 0 && a < 100 && b >= 0 && b < 100));
    ++by_shot[static_cast<int>(a / 10)];
    ++by_seed[static_cast<int>(b / 10)];
  }
  for (int i = 0; i < 10; ++i) {
    CHECK(by_shot[i] == doctest::Approx(n / 10).epsilon(0.05));
    CHECK(by_seed[i] == doctest::Approx(n / 10).epsilon(0.05));
  }
}

TEST_CASE("a shot's plan is the same whatever the other shots are") {
  tf::Settings s = tf::kDefaultSettings;
  s.multiplier = 15.0f;  // 45%, so that both outcomes turn up
  const tf::Forced dead = {LaunchFault::DeadTorpedo, false};
  for (int shot = 1; shot <= 40; ++shot) {
    const tf::Plan alone = order(s, 9, shot, shot_of(TorpedoType::T2));
    tf::order_shot(s, 9, shot - 1, shot_of(TorpedoType::T5), &dead);
    const tf::Plan again = order(s, 9, shot, shot_of(TorpedoType::T2));
    CHECK(alone.launch == again.launch);
    CHECK(alone.rolled == again.rolled);
  }
}

// -- a torpedo's run ---------------------------------------------------------

TEST_CASE("the first step switches the game's own failures off, with or without a fault") {
  for (const LaunchFault fault : {LaunchFault::None, LaunchFault::DeadTorpedo}) {
    tf::Plan plan;
    plan.launch = fault;
    tf::RunState run;
    const tf::StepResult first = tf::step(1, plan, run, at(0, 30, 1), 0.05f);
    CHECK(written(first, tf::Field::FailsBelowDeg) == 0);
    CHECK(written(first, tf::Field::StockWaveSensitivity) == 0);
    CHECK(tf::step(1, plan, run, at(1, 30, 1), 0.05f).writes.empty());
  }
}

TEST_CASE("a dead torpedo gets no range; one without a fault keeps its own") {
  tf::Plan dead, none;
  dead.launch = LaunchFault::DeadTorpedo;
  tf::RunState a, b;
  CHECK(written(tf::step(1, dead, a, at(0, 30, 1), 0.05f), tf::Field::RangeM) == 0);
  CHECK(written(tf::step(2, none, b, at(0, 30, 1), 0.05f), tf::Field::RangeM) == -1);
}

TEST_CASE("stopping is noted once, with the time since launch") {
  tf::Plan plan;
  tf::RunState run;
  tf::step(1, plan, run, at(0, 30, 1), 0.5f);
  CHECK(tf::step(1, plan, run, at(7, 30, 1), 0.5f).rows.empty());
  const tf::StepResult stop = tf::step(1, plan, run, at(14, 0, 2), 0.5f);
  REQUIRE(stop.rows.size() == 1);
  CHECK(tf::table_line(stop.rows[0]) ==
        "1\t1.00\tdid\tstopped\t\t\t\trun 14.0 m, depth 2.0 m, 0.0 kn\n");
  CHECK(tf::step(1, plan, run, at(15, 0, 9), 0.5f).rows.empty());
}

// -- the self-check ----------------------------------------------------------

namespace {

// A torpedo that moves about as the game's do: it needs time to reach its depth and
// its course. The writes the rules ask for go to `t`.
struct Torpedo {
  tf::TorpedoState t;
  tf::RunState run;
  tf::Plan plan;
  float arming_m = 250;
  float turn_radius_m = 95;
  float dt_s = 0.05f;  // a longer one makes a long run cheap to test
  bool obeys = true;  // false: what a fault asks for doesn't reach it
  // From 400 m on the game's own homing sets this course at every step, as long as the
  // rules let it steer.
  std::optional<float> game_homes_to_deg;
  float leg_from_m = 0;  // where the leg of its pattern, t.pattern, began
  // Where the player's boat is; it starts at 0, 0, heading north.
  std::optional<tf::Point> boat = tf::Point{0, 0};
  // What the rules have written since the first step, with the state it was in then.
  struct Written {
    tf::Write write;
    tf::TorpedoState at;
    double t_s;
  };
  std::vector<Written> writes;
  float dive_limit_deg = 3;
  bool exploded = false;    // because a fault set it off
  float stuck_at_m = -100;  // it goes to this depth whatever it is steered to
  std::vector<tf::TraceRow> rows;

  explicit Torpedo(const tf::Plan& p, float set_depth_m = 4) : plan(p) {
    t.depth_m = 1;
    t.speed_kn = 30;
    t.set_depth_m = set_depth_m;
    t.range_m = 5000;
    t.magnetic = true;
    plan.set_depth_m = 4;
  }

  void one_step() {
    t.arming_m = arming_m;
    t.armed = t.speed_kn > 0 && t.run_m > arming_m;
    const tf::TorpedoState before = t;
    const bool first = !run.launched;
    const double t_s = run.t_s;
    t.own_boat = boat;
    const tf::StepResult r = tf::step(1, plan, run, t, dt_s);
    rows.insert(rows.end(), r.rows.begin(), r.rows.end());
    for (const tf::Write& w : r.writes) {
      if (!first) writes.push_back({w, before, t_s});
      if (w.field == tf::Field::Magnetic) t.magnetic = w.value != 0;  // no fault: the date
      if (!obeys) continue;
      if (w.field == tf::Field::RangeM) t.range_m = w.value;
      if (w.field == tf::Field::SetDepthM) t.set_depth_m = w.value;
      if (w.field == tf::Field::DiveLimitDeg) dive_limit_deg = w.value;
      if (w.field == tf::Field::CourseDeg) t.course_deg = w.value;
      if (w.field == tf::Field::TurnRadiusM) turn_radius_m = w.value;
      if (w.field == tf::Field::PatternHeadingDeg) t.pattern->heading_deg = w.value;
      if (w.field == tf::Field::PatternTurnDeg) t.pattern->turn_deg = w.value;
      if (w.field == tf::Field::ExplodeNow) exploded = true;
    }
    if (game_homes_to_deg && t.run_m > 400 && run.game_steers) t.course_deg = *game_homes_to_deg;
    if (t.pattern && run.game_steers) run_pattern(*t.pattern);
  }
  std::vector<Written> written_to(tf::Field field) const {
    std::vector<Written> out;
    for (const Written& w : writes)
      if (w.write.field == field) out.push_back(w);
    return out;
  }
  // Runs until its run is `to_m` metres, or it explodes.
  Torpedo& go(float to_m) {
    while (t.run_m < to_m && !exploded) {
      one_step();
      move();
    }
    return *this;
  }
  // The same, but the motor stops at its range.
  Torpedo& go_to_range() {
    one_step();
    go(t.range_m + 0.5f);
    if (exploded) return *this;
    t.speed_kn = 0;
    for (int i = 0; i < 30; ++i) {
      t.depth_m += 1;
      one_step();
      t.run_m += 0.5f;
    }
    return *this;
  }
  // It hits something; a hard hit stops it.
  Torpedo& hit(bool hard) {
    t.touched = true;
    if (hard) t.speed_kn = 0;
    one_step();
    return *this;
  }
  std::string end(float nearest_ship_m, bool by_itself = true) const {
    tf::Ending e;
    e.by_itself = by_itself;
    e.nearest_ship_m = nearest_ship_m;
    return tf::end_rows(1, plan, run, e).back().detail;
  }

 private:
  // As the game does it: it turns to and fro about the pattern's heading.
  void run_pattern(tf::Pattern& p) {
    using Phase = tf::Pattern::Phase;
    const auto turn = [&](Phase phase) {
      p.phase = phase;
      t.course_deg = p.heading_deg - p.turn_deg;
      p.turn_deg = -p.turn_deg;
    };
    if (p.phase == Phase::FirstRun) {
      if (t.run_m <= p.first_run_m) return;
      turn(Phase::FirstTurn);
      turn_radius_m = p.radius_m;
    } else if (p.phase == Phase::Leg) {
      if (t.run_m - leg_from_m >= p.leg_m) turn(Phase::Turn);
    } else if (t.yaw_deg == t.course_deg) {
      leg_from_m = p.phase == Phase::FirstTurn ? t.run_m - p.leg_m / 2 : t.run_m;
      p.phase = Phase::Leg;
    }
  }
  void move() {
    const float to = stuck_at_m > -100 ? stuck_at_m : t.set_depth_m;
    const float step_m = 15.4f * dt_s, to_go = to - t.depth_m;
    t.run_m += step_m;
    t.depth_m += step_m * 0.01745f * dive_limit_deg * (to_go > 10 ? 1 : to_go < -10 ? -1 : to_go / 10);
    const float turn = t.course_deg - t.yaw_deg;
    const float most = step_m / turn_radius_m * 57.29578f;
    if (t.run_m > 10)
      t.yaw_deg = turn > most ? t.yaw_deg + most : turn < -most ? t.yaw_deg - most : t.course_deg;
    t.at.x -= step_m * std::sin(t.yaw_deg / 57.29578f);  // port is positive
    t.at.z += step_m * std::cos(t.yaw_deg / 57.29578f);
  }
};

bool ok(const std::string& detail) { return detail.find("[check: ok]") != std::string::npos; }
bool mismatch(const std::string& detail, const char* why) {
  return detail.find("[check: MISMATCH: ") != std::string::npos &&
         detail.find(why) != std::string::npos;
}

const tf::Plan kNoFault;

tf::Plan dead_torpedo() {
  tf::Plan plan;
  plan.launch = LaunchFault::DeadTorpedo;
  return plan;
}
tf::Plan dud() {
  tf::Plan plan;
  plan.fails_below_deg = 90;
  return plan;
}

}  // namespace

TEST_CASE("self-check: a torpedo without a fault that hits, or runs its range, is ok") {
  CHECK(ok(Torpedo(kNoFault).go(467).end(8)));
  CHECK(ok(Torpedo(kNoFault).go_to_range().end(3000)));
}

TEST_CASE("self-check: a long climb and a wide turn after the launch are ok") {
  Torpedo t(kNoFault);
  t.t.depth_m = 60;  // fired from a submerged boat
  t.t.course_deg = -120;
  CHECK(ok(t.go_to_range().end(3000)));
}

TEST_CASE("self-check: a dead torpedo that stops at once is ok; one that runs is not") {
  CHECK(ok(Torpedo(dead_torpedo()).go_to_range().end(400)));
  Torpedo runs(dead_torpedo());
  runs.go(1).t.range_m = 5000;
  CHECK(mismatch(runs.go(467).end(8), "still running after"));
}

TEST_CASE("self-check: stopping short of its range is a wrong ending") {
  Torpedo t(kNoFault);
  t.go(1).t.range_m = 2000;
  CHECK(mismatch(t.go_to_range().end(3000), "its planned range is 5000 m"));
}

TEST_CASE("self-check: h.sie's fake failure, a depth of 25 m nobody ordered") {
  CHECK(mismatch(Torpedo(kNoFault, 25).go(600).end(3000), "4.0 m was planned"));
  Torpedo ordered(kNoFault, 25);
  ordered.plan.set_depth_m = 25;
  CHECK(ok(ordered.go_to_range().end(3000)));
  // A player may also change the depth between the order and the launch.
  CHECK(ok(Torpedo(kNoFault, 9).go_to_range().end(3000)));
}

TEST_CASE("self-check: a depth or course that changes on the way is a wrong movement") {
  Torpedo deep(kNoFault);
  deep.go(400).t.set_depth_m = 7;
  CHECK(mismatch(deep.go_to_range().end(3000), "4.0 m was planned"));
  Torpedo turns(kNoFault);
  turns.go(400).t.course_deg = 10;
  CHECK(mismatch(turns.go_to_range().end(3000), "off its planned course"));
  Torpedo homing(kNoFault);
  homing.plan.runs_straight = false;
  homing.go(400).t.course_deg = 90;
  CHECK(ok(homing.go_to_range().end(3000)));
}

TEST_CASE("self-check: a planned turn or depth is ok, and one that doesn't come is not") {
  for (const bool obeys : {true, false}) {
    CAPTURE(obeys);
    Torpedo t(kNoFault);
    t.go(400).run.check.expected.course_deg = 60.0f;
    t.run.check.expected.depth_m = 7.0f;
    if (obeys) {
      t.t.course_deg = 60;
      t.t.set_depth_m = 7;
    }
    CHECK(ok(t.go_to_range().end(3000)) == obeys);
  }
}

TEST_CASE("which torpedoes are expected to run straight") {
  for (const TorpedoType t : {TorpedoType::T1, TorpedoType::T2, TorpedoType::T3, TorpedoType::T7})
    CHECK(order(tf::kDefaultSettings, 1, 1, shot_of(t)).runs_straight);
  for (const TorpedoType t : {TorpedoType::Fat1, TorpedoType::Fat2, TorpedoType::T4,
                              TorpedoType::T5, TorpedoType::Lut1, TorpedoType::Lut2,
                              TorpedoType::T11})
    CHECK_FALSE(order(tf::kDefaultSettings, 1, 1, shot_of(t)).runs_straight);
}

TEST_CASE("self-check: an explosion with no ship near wasn't planned") {
  CHECK(mismatch(Torpedo(kNoFault).go(467).end(300), "exploded early"));
  CHECK(mismatch(Torpedo(kNoFault).go(467).end(std::numeric_limits<float>::infinity()),
                 "exploded early"));
  Torpedo planned(kNoFault);
  planned.go(467).run.check.expected.explodes = true;
  CHECK(ok(planned.end(300)));
  CHECK(mismatch(planned.go_to_range().end(300), "didn't explode as planned"));
}

TEST_CASE("self-check: a dud that sinks is ok, one that explodes is not") {
  CHECK(ok(Torpedo(dud()).go(467).hit(true).end(8)));
  CHECK(mismatch(Torpedo(dud()).go(467).hit(false).end(8), "a dud exploded after all"));
  // Without a contact, only the magnetic pistol can have set it off.
  CHECK(ok(Torpedo(dud()).go(467).end(8)));
  Torpedo impact(dud());
  impact.t.magnetic = false;
  CHECK(mismatch(impact.go(467).end(8), "dud at every angle"));
}

TEST_CASE("self-check: failing on contact without a planned dud is the game's own failure") {
  CHECK(mismatch(Torpedo(kNoFault).go(467).hit(true).end(8), "no dud was planned"));
  // Not armed yet: a rule of the game, not a failure.
  CHECK(ok(Torpedo(kNoFault).go(100).hit(true).end(8)));
}

TEST_CASE("self-check: a torpedo the game takes away in mid-run is ok, and didn't explode") {
  const std::string detail = Torpedo(kNoFault).go(467).end(300, false);
  CHECK(ok(detail));
  CHECK(detail.find("removed by the game") == 0);
}

TEST_CASE("the distance to a ship is measured from the line along its hull") {
  // 100 m long, heading along x.
  const tf::Ship ship = {{0, 0}, {1, 0}, 100};
  CHECK(tf::distance_to_hull_m({30, 7}, ship) == doctest::Approx(7));
  CHECK(tf::distance_to_hull_m({-53, 4}, ship) == doctest::Approx(5));
}

// -- what each launch fault does ---------------------------------------------

namespace {

// Shot number `shot` with these faults forced, joined by '+', and a form if named.
tf::Plan forced_plan(const std::string& fault, int shot, TorpedoType type = TorpedoType::T2) {
  tf::Forced forced;
  std::istringstream names(fault);
  for (std::string name; std::getline(names, name, '+');)
    REQUIRE(tf::add_fault_named(name, forced));
  return tf::order_shot(tf::kDefaultSettings, 21, shot, shot_of(type), &forced);
}

// The lowest and highest of many values.
struct Spread {
  double low = 1e9, high = -1e9;
  int positive = 0, count = 0;
  void add(double v) {
    low = v < low ? v : low;
    high = v > high ? v : high;
    positive += v > 0;
    ++count;
  }
  // They reach to within a twentieth of both ends, and not past them.
  bool covers(double from, double to) const {
    const double room = (to - from) / 20;
    return low >= from && low < from + room && high <= to && high > to - room;
  }
  bool both_sides_alike() const { return positive > count * 0.4 && positive < count * 0.6; }
};

}  // namespace

TEST_CASE("a T VII that stops early does so at 20 to 90% of its range") {
  Spread parts;
  for (int shot = 1; shot <= 2000; ++shot) {
    const tf::Plan plan = forced_plan("stops_early", shot, TorpedoType::T7);
    tf::RunState run;
    tf::TorpedoState start = at(0, 45, 4);
    start.range_m = 8000;
    parts.add(written(tf::step(shot, plan, run, start, 0.05f), tf::Field::RangeM) / 8000);
  }
  CHECK(parts.covers(0.2, 0.9));
}

TEST_CASE("self-check: stopping early is ok, running on to the full range is not") {
  const tf::Plan plan = forced_plan("stops_early", 1, TorpedoType::T7);
  Torpedo stops(plan);
  stops.t.range_m = 8000;
  CHECK(ok(stops.go_to_range().end(9000)));
  CHECK(stops.t.run_m < 0.92f * 8000);
  Torpedo runs_on(plan);
  runs_on.obeys = false;
  runs_on.dt_s = 0.25f;
  CHECK(mismatch(runs_on.go_to_range().end(9000), "still running after"));
}

TEST_CASE("stopping early: the trace says where; other types can't be made to") {
  Torpedo t(forced_plan("stops_early", 1, TorpedoType::T7));
  t.one_step();
  const std::string detail = row_of(t.rows, "did", "stops_early").detail;
  CHECK(detail == tf::text("range cut from 5000 to %.0f m", t.t.range_m));
  const tf::Plan t5 = forced_plan("stops_early", 1, TorpedoType::T5);
  CHECK(t5.launch == LaunchFault::None);
  CHECK(t5.not_possible == std::vector<std::string>{"stops_early"});
}

TEST_CASE("circular run: half start at 10 m, half at 50 to 500 m; to either side, radius 95 to 170 m") {
  int at_once = 0;
  Spread later, radius, side;
  for (int shot = 1; shot <= 400; ++shot) {
    CAPTURE(shot);
    Torpedo t(forced_plan("circular_run", shot));
    t.t.course_deg = 40;  // it is still on its first turn
    t.go(520);
    const auto course = t.written_to(tf::Field::CourseDeg);
    const auto turn = t.written_to(tf::Field::TurnRadiusM);
    REQUIRE((course.size() == 1 && turn.size() == 1));
    const float from = course[0].at.run_m;
    if (from < 11) {
      ++at_once;
      CHECK(from >= 10);
    } else {
      later.add(from);
    }
    radius.add(turn[0].write.value);
    // Further round than it can come within the longest range.
    const float round = course[0].write.value - course[0].at.yaw_deg;
    CHECK(std::fabs(round) > 12500 / 95.0 * 57.3);
    side.add(round);
  }
  CHECK(at_once > 160);
  CHECK(at_once < 240);
  CHECK(later.covers(50, 501));  // it is seen at the next step
  CHECK(radius.covers(95, 170));
  CHECK(side.both_sides_alike());
}

TEST_CASE("circular run: a tester can pick when it starts") {
  for (int shot = 1; shot <= 50; ++shot) {
    Torpedo now(forced_plan("circular_run:at_once", shot)), later(forced_plan("circular_run:later", shot));
    CHECK(now.go(520).written_to(tf::Field::CourseDeg).at(0).at.run_m < 11);
    CHECK(later.go(520).written_to(tf::Field::CourseDeg).at(0).at.run_m >= 50);
  }
}

TEST_CASE("circular run: it circles to the end of its range, and the self-check follows it") {
  for (int shot = 1; shot <= 20; ++shot) {
    CAPTURE(shot);
    Torpedo t(forced_plan("circular_run", shot));
    t.t.course_deg = -30;
    CHECK(ok(t.go_to_range().end(300)));
    CHECK(std::fabs(t.t.yaw_deg) > 360 * 4);
    CHECK(t.writes.size() == 2);
    Torpedo back(forced_plan("circular_run:at_once", shot));
    CHECK(ok(back.go(600).end(3)));  // back at the boat
    Torpedo straight(forced_plan("circular_run", shot));
    straight.obeys = false;
    CHECK(mismatch(straight.go_to_range().end(300), "circle"));
    Torpedo wide(forced_plan("circular_run", shot));
    wide.go(520).turn_radius_m *= 1.5f;
    CHECK(mismatch(wide.go_to_range().end(300), "circle"));
  }
}

// -- prematures

namespace {

// Where torpedoes with a premature explode, for many shots with this much time to
// their target.
Spread premature_runs(float to_target_s, float arming_m, float range_m = 5000,
                      bool locked = true) {
  Spread runs;
  for (int shot = 1; shot <= 150; ++shot) {
    Torpedo t(forced_plan("premature", shot));
    t.dt_s = 0.1f;
    t.arming_m = arming_m;
    t.t.range_m = range_m;
    t.t.to_target_s = to_target_s;
    t.plan.target_locked = locked;
    t.go_to_range();
    REQUIRE(t.exploded);
    REQUIRE(ok(t.end(3000)));
    runs.add(t.t.run_m);
  }
  return runs;
}

}  // namespace

TEST_CASE("premature: between arming and 90% of the way to the target") {
  // In the game 30 knots are 15.45 m/s, so 100 s are 1545 m, and 90% of that is 1390 m.
  CHECK(premature_runs(100, 250).covers(250, 1391));
}

TEST_CASE("premature: without a usable time to the target, up to 60% of the range") {
  CHECK(premature_runs(0, 250).covers(250, 3002));
  CHECK(premature_runs(-5, 250).covers(250, 3002));
  CHECK(premature_runs(400, 250).covers(250, 3002));  // 6170 m: it never gets there
  CHECK(premature_runs(0, 150, 1000).covers(150, 602));
  // Without a target locked, the time is only what the dials were left at.
  CHECK(premature_runs(31, 250, 5000, false).covers(250, 3002));
}

TEST_CASE("premature: with the target nearer than the arming distance, just after arming") {
  for (const float to_target_s : {10.0f, 17.0f}) {  // 154 m; 262 m, but 90% of that is 236 m
    const Spread runs = premature_runs(to_target_s, 250);
    CHECK(runs.low > 250);
    CHECK(runs.high < 254);
  }
}

TEST_CASE("premature: switched to impact after the order, a G7a or G7e drops it") {
  for (const TorpedoType type : {TorpedoType::T1, TorpedoType::T2, TorpedoType::T5}) {
    CAPTURE(tf::type_name(type));
    Torpedo t(forced_plan("premature", 1, type));
    t.dt_s = 0.1f;
    t.t.magnetic = false;
    t.go_to_range();
    const bool homing = type == TorpedoType::T5;  // its pistol has no such setting
    CHECK(t.exploded == homing);
    CHECK(ok(t.end(3000)));
    CHECK(result_of(t.plan, t.run).name == (homing ? "premature" : "none"));
    if (!homing)
      CHECK(line_of(t.rows, "premature") ==
            "1\t0.00\tdid\tpremature\t\t\t\tdropped: the pistol is set to impact\n");
  }
}

TEST_CASE("premature: switched to magnetic after the order, a torpedo gets none") {
  tf::Settings s = tf::kDefaultSettings;
  s.multiplier = 3;
  tf::ShotInputs in = magnetic(TorpedoType::T2, {1940, 1, 1});
  int while_magnetic = 0;
  for (int shot = 1; shot <= 500; ++shot) {
    in.magnetic = true;
    while_magnetic += order(s, 1, shot, in).launch == LaunchFault::Premature;
    in.magnetic = false;
    REQUIRE(order(s, 1, shot, in).launch != LaunchFault::Premature);
  }
  CHECK(while_magnetic > 100);
}

// -- the magnetic pistol while a torpedo runs

namespace {

// Fired as set, on this date; its later writes to the magnetic part count too.
Torpedo fired_with(const char* fault, tf::Date date, bool set_to_magnetic = true,
                   TorpedoType type = TorpedoType::T2) {
  const tf::Forced forced =
      *tf::parse_text_file(std::string("[Trace]\nFaultTrace=1\nForceFaults=") + fault).options.forced(1);
  Torpedo t(tf::order_shot(tf::kDefaultSettings, 21, 1, magnetic(type, date), &forced));
  t.dt_s = 0.1f;
  t.t.magnetic = set_to_magnetic;
  t.go(400);
  return t;
}
const tf::Date kInUse = {1940, 1, 1}, kWithdrawn = {1941, 1, 1};

}  // namespace

TEST_CASE("a withdrawn magnetic pistol is switched off at the launch, and the torpedo hits as usual") {
  const Torpedo t = fired_with("none", kWithdrawn);
  CHECK_FALSE(t.t.magnetic);
  CHECK(line_of(t.rows, "magnetic_pistol") ==
        "1\t0.00\tdid\tmagnetic_pistol\t\t\t\twithdrawn: explodes only on contact\n");
  CHECK(ok(t.end(8)));
  CHECK(result_of(t.plan, t.run).name == "none");
}

TEST_CASE("without its keel explosion a torpedo loses only the magnetic part") {
  Torpedo t = fired_with("no_keel_explosion", kInUse);
  CHECK_FALSE(t.t.magnetic);
  CHECK(line_of(t.rows, "no_keel_explosion") ==
        "1\t0.00\tdid\tno_keel_explosion\t\t\t\tmagnetic part off: explodes only on contact\n");
  // Its chances of a dud are untouched, so it explodes on contact.
  CHECK(t.plan.fails_below_deg == 0);
  CHECK(ok(t.end(8)));
  CHECK(ok(t.go_to_range().end(3000)));
}

TEST_CASE("the magnetic part stays as it is without a fault, or when set to impact") {
  CHECK(fired_with("none", kInUse).t.magnetic);
  for (const char* fault : {"none", "no_keel_explosion"})
    for (const tf::Date date : {kInUse, kWithdrawn}) {
      const Torpedo t = fired_with(fault, date, false);
      CHECK_FALSE(t.t.magnetic);
      CHECK(line_of(t.rows, "magnetic_pistol").empty());
      CHECK(line_of(t.rows, "no_keel_explosion").empty());
    }
  for (const TorpedoType type : {TorpedoType::T4, TorpedoType::T5})
    CHECK(fired_with("none", kWithdrawn, true, type).t.magnetic);
}

TEST_CASE("self-check: a magnetic part that stays on although it was switched off is not ok") {
  Torpedo t = fired_with("none", kWithdrawn);
  t.t.magnetic = true;
  CHECK(mismatch(t.go(500).end(8), "its magnetic pistol is on"));
}

TEST_CASE("a forced premature explodes on a withdrawn date too, even with a dud planned") {
  Torpedo t = fired_with("premature+dud", kWithdrawn);
  CHECK(ok(t.go_to_range().end(3000)));
}

TEST_CASE("which pistols count as magnetic") {
  const auto counts = [](const Torpedo& t) { return tf::counts_as_magnetic(t.plan, t.run); };
  CHECK(counts(fired_with("none", kInUse)));
  CHECK(counts(fired_with("no_keel_explosion", kInUse)));  // still set to it
  CHECK_FALSE(counts(fired_with("none", kInUse, false)));
  CHECK_FALSE(counts(fired_with("none", kWithdrawn)));
  CHECK_FALSE(counts(fired_with("none", kInUse, true, TorpedoType::T4)));
  CHECK(counts(fired_with("none", kInUse, true, TorpedoType::T7)));
}

// -- the speed switched between the order and the launch

namespace {

// Ordered at one speed and launched at another; it has run 400 m since.
Torpedo switched(const tf::Plan& plan, float to_kn) {
  Torpedo t(plan);
  t.dt_s = 0.1f;
  t.t.speed_kn = to_kn;
  t.go(400);
  return t;
}
tf::Plan rolled_at(float speed_kn, int shot, tf::Date date, TorpedoType type = TorpedoType::T1) {
  return order(tf::kDefaultSettings, 1, shot, magnetic(type, date, speed_kn));
}
// The first shot that gets this launch fault at that speed, and is no dud on a square hit.
tf::Plan first_with(LaunchFault fault, float speed_kn, tf::Date date) {
  for (int shot = 1; shot <= 1000; ++shot) {
    const tf::Plan plan = rolled_at(speed_kn, shot, date);
    if (plan.launch == fault && plan.fails_below_deg < 90) return plan;
  }
  FAIL("no such shot");
  return {};
}

}  // namespace

TEST_CASE("switched to 44 knots after the order: withdrawn, and 0 to 1.9 m too deep") {
  const tf::Plan plan = first_with(LaunchFault::None, 30, kInUse);
  REQUIRE_FALSE(plan.magnetic_withdrawn);
  const Torpedo t = switched(plan, 44);
  CHECK_FALSE(t.t.magnetic);
  CHECK_FALSE(tf::counts_as_magnetic(t.plan, t.run));
  // The same roll as at the order, over the smaller range.
  CHECK(t.t.set_depth_m == doctest::Approx(4 + plan.depth_error_m * 1.9 / 2.7));
  CHECK(row_of(t.rows, "did", "speed").detail ==
        tf::text("30 kn at the order, 44 kn at the launch: the magnetic pistol is withdrawn, "
                 "depth_error %+.1f m (range 0 to +1.9)", plan.depth_error_m * 1.9 / 2.7));
  CHECK_FALSE(line_of(t.rows, "magnetic_pistol").empty());
  CHECK(ok(t.end(8)));
}

TEST_CASE("switched from 44 knots after the order: not withdrawn, and 0 to 2.7 m too deep") {
  const tf::Plan plan = first_with(LaunchFault::None, 44, kInUse);
  REQUIRE(plan.magnetic_withdrawn);
  const Torpedo t = switched(plan, 40);
  CHECK(t.t.magnetic == !plan.no_keel_explosion);
  CHECK(tf::counts_as_magnetic(t.plan, t.run));
  CHECK(t.t.set_depth_m == doctest::Approx(4 + plan.depth_error_m * 2.7 / 1.9));
  CHECK(row_of(t.rows, "did", "speed").detail ==
        tf::text("44 kn at the order, 40 kn at the launch: the magnetic pistol isn't withdrawn, "
                 "depth_error %+.1f m (range 0 to +2.7)", plan.depth_error_m * 2.7 / 1.9));
  CHECK(ok(t.end(8)));
}

TEST_CASE("self-check: a torpedo that ignores the new speed's depth error or withdrawal is not ok") {
  // The largest error, so that the two ranges are far enough apart.
  tf::Plan plan;
  for (int shot = 1; shot <= 300; ++shot) {
    const tf::Plan p = rolled_at(30, shot, kInUse);
    if (p.launch == LaunchFault::None && p.depth_error_m > plan.depth_error_m) plan = p;
  }
  Torpedo keeps_magnetic = switched(plan, 44);
  keeps_magnetic.t.magnetic = true;
  CHECK(mismatch(keeps_magnetic.go(500).end(8), "its magnetic pistol is on"));
  Torpedo shallow(plan);
  shallow.t.speed_kn = 44;
  shallow.stuck_at_m = 1;
  const std::string planned =
      tf::text("%.1f m was planned", 4 + plan.depth_error_m * 1.9 / 2.7);
  CHECK(mismatch(shallow.go(1500).end(8), planned.c_str()));
}

TEST_CASE("premature: switched to 44 knots, where the pistol is withdrawn, a torpedo drops it") {
  const tf::Plan plan = first_with(LaunchFault::Premature, 30, kInUse);
  Torpedo t(plan);
  t.t.speed_kn = 44;
  t.go_to_range();
  CHECK_FALSE(t.exploded);
  CHECK(line_of(t.rows, "premature") ==
        tf::text("%d\t0.00\tdid\tpremature\t\t\t\tdropped: the magnetic pistol is withdrawn at this "
                 "speed\n", plan.shot));
  CHECK(result_of(t.plan, t.run).name == "none");
  CHECK(ok(t.end(3000)));

  // One that a tester forces explodes on withdrawn pistols, too.
  Torpedo forced(forced_plan("premature", 1, TorpedoType::T1));
  forced.t.speed_kn = 44;
  CHECK(forced.go_to_range().exploded);
}

TEST_CASE("premature: switched from 44 knots, where none could happen, a torpedo gets none") {
  int at_30 = 0;
  for (int shot = 1; shot <= 200; ++shot) {
    at_30 += rolled_at(30, shot, kInUse).launch == LaunchFault::Premature;
    const tf::Plan plan = rolled_at(44, shot, kInUse);
    REQUIRE(plan.launch != LaunchFault::Premature);
    if (plan.launch == LaunchFault::None) REQUIRE_FALSE(switched(plan, 30).exploded);
  }
  CHECK(at_30 > 10);
}

TEST_CASE("a switched speed changes nothing where no rule depends on it") {
  const auto said = [](const tf::Plan& plan, float to_kn) {
    return !line_of(switched(plan, to_kn).rows, "speed").empty();
  };
  CHECK_FALSE(said(rolled_at(30, 1, kInUse), 40));                    // both are slow
  CHECK_FALSE(said(rolled_at(30, 1, kWithdrawn), 44));                // late: the same rules
  CHECK_FALSE(said(rolled_at(30, 1, kInUse, TorpedoType::T2), 44));  // no G7a
  tf::Settings off = tf::kDefaultSettings;
  off.pistol = off.depth = 0;
  const tf::ShotInputs in = magnetic(TorpedoType::T1, kInUse);
  CHECK_FALSE(said(order(off, 1, 1, in), 44));
  off.depth = 1;
  CHECK(said(order(off, 1, 1, in), 44));  // the depth error alone
}

TEST_CASE("premature: the trace says where it will explode, and that it does") {
  Torpedo t(forced_plan("premature", 3));
  t.plan.target_locked = true;
  t.t.to_target_s = 100;
  t.go_to_range();
  std::vector<std::string> said;
  for (const tf::TraceRow& r : t.rows)
    if (r.name == "premature") said.push_back(r.detail);
  REQUIRE(said.size() == 2);
  CHECK(said[0].find(" m of run (arms after 250 m, target at 1545 m)") != std::string::npos);
  CHECK(said[1].find("explodes at ") == 0);
  const tf::TraceRow result = result_of(t.plan, t.run);
  CHECK(result.name == "premature");
  CHECK(result.detail.find("exploded: run ") == 0);
}

TEST_CASE("premature: the trace says why it goes by the range") {
  tf::ShotInputs in = magnetic(TorpedoType::T2, {1940, 1, 1});
  tf::Forced premature;
  premature.launch = LaunchFault::Premature;
  const auto said = [&](bool locked, float to_target_s) {
    in.target_locked = locked;
    Torpedo t(tf::order_shot(tf::kDefaultSettings, 1, 1, in, &premature));
    t.t.to_target_s = to_target_s;
    return line_of(t.go(1).rows, "premature");
  };
  CHECK(said(false, 31).find("(arms after 250 m, no target locked)") != std::string::npos);
  CHECK(said(true, 400).find("(arms after 250 m, target out of range)") != std::string::npos);
  CHECK(said(true, 0).find("(arms after 250 m, time to target unknown)") != std::string::npos);
}

TEST_CASE("premature: a hit before that is an ordinary hit") {
  Torpedo t(forced_plan("premature", 1));
  t.t.to_target_s = 300;
  t.go(260);
  REQUIRE_FALSE(t.exploded);
  CHECK(ok(t.end(8)));
}

TEST_CASE("the result names a fault only if it came about before the torpedo was gone") {
  // All of these wait for a point in the run that lies beyond 40 m.
  for (const char* fault : {"premature", "circular_run:later", "turns_back", "veers_off",
                            "erratic_run"}) {
    CAPTURE(fault);
    Torpedo t(forced_plan(fault, 1));
    CHECK(result_of(t.go(40).plan, t.run).name == "none");
    const std::string name = std::string(fault).substr(0, std::string(fault).find(':'));
    CHECK(result_of(t.go_to_range().plan, t.run).name == name);
  }
  // One that hits a ship before it would have stopped was sound until then.
  Torpedo stops(forced_plan("stops_early", 1, TorpedoType::T7));
  CHECK(result_of(stops.go(40).plan, stops.run).name == "none");
  CHECK(result_of(stops.go_to_range().plan, stops.run).name == "stops_early");
  for (const char* form : {"circle", "veer", "own_boat", "depth"}) {
    CAPTURE(form);
    Torpedo t(forced_plan(std::string("homing_failure:") + form, 1, TorpedoType::T5));
    const bool at_once = std::string(form) == "depth";
    CHECK(result_of(t.go(390).plan, t.run).name == (at_once ? "homing_failure" : "none"));
    CHECK(result_of(t.go(450).plan, t.run).name == "homing_failure");
  }
  // These are there from the launch on.
  for (const char* fault : {"too_deep", "surface_runner", "dead_torpedo"}) {
    CAPTURE(fault);
    Torpedo t(forced_plan(fault, 1));
    CHECK(result_of(t.go(40).plan, t.run).name == fault);
  }
}

TEST_CASE("the result of a premature that hits a ship first, and is a dud there") {
  Torpedo t(forced_plan("premature+dud", 1));
  t.go(260);
  REQUIRE_FALSE(t.exploded);
  t.hit(true);
  CHECK(result_of(t.plan, t.run).name == "dud");
}

TEST_CASE("self-check: a premature that doesn't explode is not ok") {
  Torpedo t(forced_plan("premature", 1));
  t.obeys = false;
  CHECK(mismatch(t.go_to_range().end(3000), "was to explode"));
}

// -- the end of the run

namespace {

// Runs 1000 m without a hit. A premature is far more common than the end of the run, so
// no Launch Fault: a plan for that comes from the tester.
Torpedo ran_out(const tf::Plan& plan, bool set_to_magnetic = true) {
  Torpedo t(plan);
  t.plan.launch = LaunchFault::None;
  t.dt_s = 0.1f;
  t.t.range_m = 1000;
  t.t.magnetic = set_to_magnetic;
  t.go_to_range();
  return t;
}
tf::Plan rolled_plan(const tf::ShotInputs& in, int shot = 1, const tf::Settings& s = tf::kDefaultSettings) {
  return order(s, 5, shot, in);
}
std::string end_of_run_chance(TorpedoType type, tf::Date date, bool set_to_magnetic) {
  const Torpedo t = ran_out(rolled_plan(magnetic(type, date)), set_to_magnetic);
  return row_of(t.rows, "roll", "end_of_run").chance_pct;
}

}  // namespace

TEST_CASE("end of run: its chance by type and by what the pistol counts as") {
  const tf::Date in_use = {1940, 1, 1}, withdrawn = {1941, 1, 1}, late = {1943, 10, 1};
  for (const TorpedoType type : {TorpedoType::T1, TorpedoType::T2, TorpedoType::T3, TorpedoType::Fat1,
                                 TorpedoType::Fat2, TorpedoType::Lut1, TorpedoType::Lut2}) {
    CAPTURE(tf::type_name(type));
    CHECK(end_of_run_chance(type, in_use, true) == "10.00");
    CHECK(end_of_run_chance(type, in_use, false) == "2.00");
    CHECK(end_of_run_chance(type, withdrawn, true) == "2.00");
  }
  CHECK(end_of_run_chance(TorpedoType::T7, late, true) == "10.00");
  CHECK(end_of_run_chance(TorpedoType::T7, late, false) == "2.00");
  for (const bool set_to_magnetic : {true, false}) {
    CHECK(end_of_run_chance(TorpedoType::T4, late, set_to_magnetic) == "2.00");
    CHECK(end_of_run_chance(TorpedoType::T5, late, set_to_magnetic) == "50.00");
    CHECK(end_of_run_chance(TorpedoType::T11, late, set_to_magnetic) == "50.00");
  }
}

TEST_CASE("end of run: many torpedoes explode there as often as the chance says") {
  int exploded = 0;
  for (int shot = 1; shot <= 1000; ++shot) {
    const Torpedo t = ran_out(rolled_plan(shot_of(TorpedoType::T5), shot));
    exploded += t.exploded;
    REQUIRE(ok(t.end(3000)));
    REQUIRE(result_of(t.plan, t.run).name == (t.exploded ? "end_of_run" : "none"));
  }
  CHECK(exploded > 450);
  CHECK(exploded < 550);
}

TEST_CASE("end of run: it explodes in the last metres, before the range is up") {
  for (const float speed_kn : {30.0f, 44.0f}) {
    Torpedo t(forced_plan("end_of_run", 1));
    t.t.speed_kn = speed_kn;
    t.go_to_range();
    REQUIRE(t.exploded);
    CHECK(t.t.run_m > 4990);
    CHECK(t.t.run_m < 5000);
    CHECK(ok(t.end(3000)));
    const tf::TraceRow r = row_of(t.rows, "roll", "end_of_run");
    CHECK(r.rolled == "forced");
    CHECK(r.happened == "yes");
  }
}

TEST_CASE("end of run: none for a torpedo that stopped early, sank, or failed on contact") {
  Torpedo dead(forced_plan("dead_torpedo+end_of_run", 1));
  CHECK_FALSE(dead.go_to_range().exploded);
  CHECK(result_of(dead.plan, dead.run).name == "dead_torpedo");

  for (const float range_m : {1000.0f, 5000.0f}) {
    Torpedo stops(forced_plan("stops_early+end_of_run", 1, TorpedoType::T7));
    stops.t.range_m = range_m;
    CHECK_FALSE(stops.go_to_range().exploded);
    CHECK(line_of(stops.rows, "end_of_run").empty());
    CHECK(ok(stops.end(3000)));
    CHECK(result_of(stops.plan, stops.run).name == "stops_early");
  }

  Torpedo cut(forced_plan("end_of_run", 1));  // whatever gave it a shorter range than its own
  cut.go(400).t.range_m = 2000;
  cut.run.check.expected.range_m = 2000;
  CHECK_FALSE(cut.go_to_range().exploded);
  CHECK(ok(cut.end(3000)));

  for (const bool hard : {true, false}) {
    Torpedo t(forced_plan("dud+end_of_run", 1));
    t.go(400).hit(hard);
    t.t.touched = false;
    CHECK_FALSE(t.go_to_range().exploded);
    CHECK(result_of(t.plan, t.run).name == "dud");
  }
}

TEST_CASE("end of run: a circling or deep torpedo has one as well") {
  Torpedo t(forced_plan("circular_run+end_of_run", 1));
  CHECK(t.go_to_range().exploded);
  CHECK(ok(t.end(3000)));
  CHECK(result_of(t.plan, t.run).name == "circular_run+end_of_run");
}

TEST_CASE("end of run: the player's rate, the pistol group and 'Dud torpedoes' apply") {
  tf::Settings s = tf::kDefaultSettings;
  tf::ShotInputs in = magnetic(TorpedoType::T2, {1940, 1, 1});
  s.multiplier = 3;
  CHECK(row_of(ran_out(rolled_plan(in, 1, s)).rows, "roll", "end_of_run").chance_pct == "30.00");
  s.pistol = 0;
  CHECK(line_of(ran_out(rolled_plan(in, 1, s)).rows, "end_of_run").empty());
  s = tf::kDefaultSettings;
  in.dud_torpedoes_on = false;
  CHECK(line_of(ran_out(rolled_plan(in, 1, s)).rows, "end_of_run").empty());
}

TEST_CASE("end of run: a shot forced without it gets none, and the pistol group doesn't matter") {
  CHECK_FALSE(ran_out(forced_plan("none", 1, TorpedoType::T5)).exploded);
  tf::Settings s = tf::kDefaultSettings;
  s.pistol = 0;
  tf::Forced forced;
  REQUIRE(tf::add_fault_named("end_of_run", forced));
  CHECK(ran_out(tf::order_shot(s, 1, 1, shot_of(TorpedoType::T2), &forced)).exploded);
}

TEST_CASE("end of run: the roll's row says what the pistol counted as") {
  const Torpedo t = ran_out(rolled_plan(magnetic(TorpedoType::T2, {1940, 1, 1})));
  CHECK(row_of(t.rows, "roll", "end_of_run").detail.find(" m of run, counts as magnetic") !=
        std::string::npos);
  const Torpedo homing = ran_out(rolled_plan(shot_of(TorpedoType::T5)));
  CHECK(row_of(homing.rows, "roll", "end_of_run").detail.find("counts as") == std::string::npos);
}

// -- a ship's wake

namespace {

// A T V beside one ship. The ship moves; the torpedo stays where it is put, seen from the
// ship, so that a test can hold it in or out of the wake.
struct Wake {
  float speed_kn = 10, length_m = 100, heading_deg = 0;
  float frame_s = 0.05f;  // the game moves ships once a frame, and torpedoes in short steps
  bool uneven = false;    // not every frame takes as long
  bool own_boat = false, armed = true;
  float origin_jump_m = 0;  // the game moves its zero point this far now and then
  float behind_m = 75, aside_m = 0;  // from the stern

  tf::Plan plan = forced_plan("wake_explosion", 1, TorpedoType::T5);
  tf::RunState run;
  std::vector<tf::TraceRow> rows;
  double t_s = 0, went_m = 0, origin_m = 2300000, next_frame_s = 0;
  int frame = 0;
  bool exploded = false;

  Wake& go(double seconds) {
    constexpr float kStep = 0.05f;
    const float heading = heading_deg / 57.29578f;
    const tf::Point ahead = {std::sin(heading), std::cos(heading)};
    for (const double end = t_s + seconds; t_s < end && !exploded; t_s += kStep) {
      if (t_s > next_frame_s - 1e-6) {
        // Seen in the game: a long step, then a short one.
        const double took_s = uneven && frame % 2 ? 0.38 * frame_s : frame_s;
        next_frame_s += took_s;
        went_m += speed_kn * 0.515 * took_s;
        if (++frame % 5 == 0) origin_m += origin_jump_m;
      }
      tf::TorpedoState now = at(static_cast<float>(12.6 * t_s), 24.5f, 4);
      now.range_m = 5700;
      now.set_depth_m = 4;
      now.armed = armed;
      now.origin_x_m = now.origin_z_m = origin_m;
      const float x = static_cast<float>(2300500 + ahead.x * went_m - origin_m);
      const float z = static_cast<float>(2300500 + ahead.z * went_m - origin_m);
      const float back = length_m / 2 + behind_m;
      now.at = {x - back * ahead.x + aside_m * ahead.z, z - back * ahead.z - aside_m * ahead.x};
      now.ships.push_back({{x, z}, ahead, length_m, &origin_m, own_boat});
      const tf::StepResult r = tf::step(1, plan, run, now, kStep);
      rows.insert(rows.end(), r.rows.begin(), r.rows.end());
      exploded = written(r, tf::Field::ExplodeNow) == 1;
    }
    return *this;
  }
};
bool explodes(Wake wake) { return wake.go(40).exploded; }

}  // namespace

TEST_CASE("wake: a strip 150 m long and 30 m wide that begins at the stern") {
  const struct {
    float behind_m, aside_m;
    bool inside;
  } places[] = {{1, 0, true},    {149, 0, true},   {75, 14, true},    {75, -14, true},
                {149, 14, true}, {1, -14, true},   {-1, 0, false},    {151, 0, false},
                {75, 16, false}, {75, -16, false}, {-175, 0, false}, {-60, 0, false}};
  for (const auto& p : places)
    for (const float heading : {0.0f, 90.0f, 215.0f})
      for (const float length : {60.0f, 150.0f}) {
        CAPTURE(p.behind_m);
        CAPTURE(p.aside_m);
        CAPTURE(heading);
        Wake w;
        w.behind_m = p.behind_m;
        w.aside_m = p.aside_m;
        w.heading_deg = heading;
        w.length_m = length;
        CHECK(explodes(w) == p.inside);
      }
}

TEST_CASE("wake: only behind a ship making 4 knots or more, also under time compression") {
  for (const float frame_s : {0.05f, 0.4f, 1.7f, 4.0f}) {
    CAPTURE(frame_s);
    for (const float speed_kn : {0.0f, 1.0f, 3.9f, 4.1f, 35.0f}) {
      CAPTURE(speed_kn);
      Wake w;
      w.frame_s = frame_s;
      w.speed_kn = speed_kn;
      CHECK(explodes(w) == (speed_kn > 4));
    }
  }
}

TEST_CASE("wake: the speed is right within 10% when the game's frames vary in length") {
  for (const float frame_s : {0.2f, 0.5f, 1.0f})
    for (const float speed_kn : {3.6f, 4.45f}) {
      CAPTURE(frame_s);
      CAPTURE(speed_kn);
      Wake w;
      w.uneven = true;
      w.frame_s = frame_s;
      w.speed_kn = speed_kn;
      CHECK(w.go(120).exploded == (speed_kn > 4));
    }
}

TEST_CASE("wake: the game moving its zero point is no speed") {
  for (const float frame_s : {0.05f, 0.4f, 1.7f})
    for (const float speed_kn : {3.9f, 4.1f}) {
      CAPTURE(frame_s);
      Wake w;
      w.frame_s = frame_s;
      w.speed_kn = speed_kn;
      w.origin_jump_m = 50;
      CHECK(explodes(w) == (speed_kn > 4));
    }
}

TEST_CASE("wake: a ship that has stopped has none any more") {
  Wake w;
  w.behind_m = 200;
  REQUIRE_FALSE(w.go(20).exploded);
  w.speed_kn = 0;
  w.go(60);
  w.behind_m = 75;
  CHECK_FALSE(w.go(20).exploded);
}

TEST_CASE("wake: not before the torpedo is armed, and never the own boat's") {
  Wake w;
  w.armed = false;
  CHECK_FALSE(w.go(40).exploded);
  CHECK(line_of(w.rows, "wake_explosion").empty());
  w.armed = true;
  CHECK(w.go(1).exploded);
  Wake own;
  own.own_boat = true;
  CHECK_FALSE(own.go(40).exploded);
}

TEST_CASE("wake: 20% on entering the first one, and no second roll") {
  int exploded = 0;
  for (int shot = 1; shot <= 1000; ++shot) {
    Wake w;
    w.plan = rolled_plan(shot_of(TorpedoType::T5), shot);
    w.plan.launch = LaunchFault::None;
    w.go(15);
    if (!w.exploded) {
      w.behind_m = 300;
      w.go(1);
      w.behind_m = 75;
      w.go(1);
    }
    exploded += w.exploded;
    int rolls = 0;
    for (const tf::TraceRow& r : w.rows) rolls += r.name == "wake_explosion";
    REQUIRE(rolls == 1);
    REQUIRE(row_of(w.rows, "roll", "wake_explosion").chance_pct == "20.00");
    REQUIRE(result_of(w.plan, w.run).name == (w.exploded ? "wake_explosion" : "none"));
  }
  CHECK(exploded > 160);
  CHECK(exploded < 240);
}

TEST_CASE("wake: only a T V or a T XI, and the pistol group and 'Dud torpedoes' apply") {
  for (const TorpedoType type :
       {TorpedoType::T1, TorpedoType::Fat1, TorpedoType::T2, TorpedoType::T3, TorpedoType::Fat2,
        TorpedoType::T4, TorpedoType::T5, TorpedoType::Lut1, TorpedoType::Lut2, TorpedoType::T11,
        TorpedoType::T7}) {
    CAPTURE(tf::type_name(type));
    const bool can = type == TorpedoType::T5 || type == TorpedoType::T11;
    Wake w;
    w.plan = forced_plan("wake_explosion", 1, type);
    CHECK(w.go(15).exploded == can);
    CHECK(w.plan.not_possible.size() == (can ? 0 : 1));
  }
  tf::Settings s = tf::kDefaultSettings;
  s.multiplier = 3;
  Wake more;
  more.plan = rolled_plan(shot_of(TorpedoType::T11), 1, s);
  more.plan.launch = LaunchFault::None;
  CHECK(row_of(more.go(15).rows, "roll", "wake_explosion").chance_pct == "60.00");
  s.pistol = 0;
  Wake off;
  off.plan = rolled_plan(shot_of(TorpedoType::T5), 1, s);
  CHECK(line_of(off.go(15).rows, "wake_explosion").empty());
  tf::ShotInputs in = shot_of(TorpedoType::T5);
  in.dud_torpedoes_on = false;
  off = Wake();
  off.plan = rolled_plan(in);
  CHECK(line_of(off.go(15).rows, "wake_explosion").empty());
}

TEST_CASE("wake: the trace says behind what, and the self-check agrees") {
  Wake w;
  w.go(20);
  REQUIRE(w.exploded);
  const tf::TraceRow r = row_of(w.rows, "roll", "wake_explosion");
  CHECK(r.rolled == "forced");
  CHECK(r.happened == "yes");
  CHECK(r.detail.find("75 m behind a ship making 10.0 kn, at ") == 0);
  tf::Ending end;
  end.nearest_ship_m = 75;
  const tf::TraceRow result = tf::end_rows(1, w.plan, w.run, end).back();
  CHECK(result.name == "wake_explosion");
  CHECK(ok(result.detail));
}

TEST_CASE("wake: the game's side is asked for ships only while they matter") {
  Wake w;
  CHECK(tf::needs_ships(w.plan, w.run));
  w.go(20);
  CHECK_FALSE(tf::needs_ships(w.plan, w.run));
  CHECK_FALSE(tf::needs_ships(forced_plan("none", 1, TorpedoType::T2), tf::RunState()));
}

TEST_CASE("turns back and veers off: one turn at 100 to 1500 m, to either side, then straight on") {
  const struct {
    const char* fault;
    double from_deg, to_deg;
  } expected[] = {{"turns_back", 120, 200}, {"veers_off", 10, 60}};
  for (const auto& e : expected) {
    CAPTURE(e.fault);
    Spread start, angle, side;
    for (int shot = 1; shot <= 200; ++shot) {
      CAPTURE(shot);
      Torpedo t(forced_plan(e.fault, shot));
      t.dt_s = 0.25f;
      t.t.course_deg = 90;  // fired at an angle: the wrong turn comes on top
      t.t.range_m = 2500;
      const std::string end = t.go_to_range().end(3000);
      REQUIRE(t.writes.size() == 1);
      REQUIRE(t.writes[0].write.field == tf::Field::CourseDeg);
      const float turn = t.writes[0].write.value - 90;
      start.add(t.writes[0].at.run_m);
      angle.add(std::fabs(turn));
      side.add(turn);
      CHECK(t.t.yaw_deg == doctest::Approx(90 + turn));
      CHECK(ok(end));
    }
    CHECK(start.covers(100, 1504));
    CHECK(angle.covers(e.from_deg, e.to_deg));
    CHECK(side.both_sides_alike());
    Torpedo straight(forced_plan(e.fault, 1));
    straight.obeys = false;
    CHECK(mismatch(straight.go_to_range().end(3000), "off its planned course"));
  }
}

TEST_CASE("course faults: the trace says what the torpedo does, and from where") {
  const auto row_of = [](const char* fault, int shot) {
    tf::Plan plan = forced_plan(fault, shot);
    tf::RunState run;
    tf::step(shot, plan, run, at(0, 30, 4), 0.05f);
    const std::vector<tf::TraceRow> rows = tf::step(shot, plan, run, at(1600, 30, 4), 0.05f).rows;
    REQUIRE(rows.size() == 1);
    CHECK(std::string(rows[0].kind) == "did");
    CHECK(fault == rows[0].name);
    return rows[0].detail;
  };
  bool port = false, starboard = false;
  for (int shot = 1; shot <= 20; ++shot) {
    const std::string circle = row_of("circular_run", shot), veer = row_of("veers_off", shot);
    CHECK(circle.find(" m, from 1600 m of run") != std::string::npos);
    port = port || circle.find("to port, radius 1") == 0;
    starboard = starboard || circle.find("to starboard, radius 1") == 0;
    CHECK(veer.find(" degrees to ") != std::string::npos);
    CHECK(veer.find(", at 1600 m of run") != std::string::npos);
  }
  CHECK(port);
  CHECK(starboard);
}

TEST_CASE("self-check: a pattern or homing torpedo is held to its course once a fault steers it") {
  Torpedo by_itself(forced_plan("none", 1, TorpedoType::T5));
  by_itself.go(500).t.course_deg += 90;  // it has heard a ship
  CHECK(ok(by_itself.go_to_range().end(3000)));
  for (const char* fault : {"turns_back", "circular_run"}) {
    CAPTURE(fault);
    Torpedo t(forced_plan(fault, 1, TorpedoType::Fat2));
    t.go(1550);
    Torpedo as_planned = t;
    CHECK(ok(as_planned.go_to_range().end(3000)));
    t.t.course_deg = t.t.yaw_deg + 90;  // the pattern goes on
    CHECK(mismatch(t.go_to_range().end(3000), "off its planned"));
  }
}

// -- FAT and LUT -------------------------------------------------------------

namespace {

// Fired straight ahead. After 800 m a FAT runs to and fro along its first course, each leg
// further to port. A LUT's legs lie 30 degrees to port of that course, each further ahead.
Torpedo pattern_torpedo(const tf::Plan& plan, float first_run_m = 800) {
  const bool lut = plan.type == TorpedoType::Lut1 || plan.type == TorpedoType::Lut2;
  Torpedo t(plan);
  t.dt_s = 0.1f;
  t.t.range_m = 6000;
  tf::Pattern p;
  p.first_run_m = first_run_m;
  p.leg_m = 800;
  p.radius_m = 105;
  p.heading_deg = lut ? -60.0f : 90.0f;
  p.turn_deg = lut ? -90.0f : 90.0f;
  t.t.pattern = p;
  return t;
}

}  // namespace

TEST_CASE("self-check: a FAT or LUT is held to its pattern, from its launch on") {
  for (const TorpedoType type : {TorpedoType::Fat2, TorpedoType::Lut2}) {
    CAPTURE(tf::type_name(type));
    const Torpedo fresh = pattern_torpedo(forced_plan("none", 1, type));
    Torpedo as_planned = fresh;
    CHECK(ok(as_planned.go_to_range().end(3000)));
    CHECK(as_planned.t.pattern->phase != tf::Pattern::Phase::FirstRun);

    Torpedo first_run = fresh;
    first_run.go(400).t.course_deg += 10;
    CHECK(mismatch(first_run.go(790).end(3000), "off its planned course"));
    Torpedo wrong_way = fresh;
    wrong_way.go(1).t.pattern->heading_deg *= -1;
    CHECK(ok(wrong_way.go(790).end(3)));
    CHECK(mismatch(wrong_way.go_to_range().end(3000), "off its planned course"));
    Torpedo never = fresh;
    never.go(1).t.pattern->first_run_m = 9000;
    CHECK(mismatch(never.go_to_range().end(3000), "off its planned course"));
    Torpedo early = fresh;
    early.go(1).t.pattern->first_run_m = 300;
    CHECK(mismatch(early.go_to_range().end(3000), "off its planned course"));
  }
}

TEST_CASE("program failure: 1% of FAT and LUT torpedoes from February 1942, and no others") {
  const struct {
    TorpedoType type;
    double pct;
  } expected[] = {{TorpedoType::Fat1, 1}, {TorpedoType::Fat2, 1}, {TorpedoType::Lut1, 1},
                  {TorpedoType::Lut2, 1}, {TorpedoType::T1, -1},  {TorpedoType::T2, -1},
                  {TorpedoType::T3, -1},  {TorpedoType::T4, -1},  {TorpedoType::T5, -1},
                  {TorpedoType::T7, -1},  {TorpedoType::T11, -1}};
  for (const auto& e : expected) {
    CAPTURE(tf::type_name(e.type));
    tf::ShotInputs in = shot_of(e.type);
    in.date = {1942, 2, 1};
    CHECK(chance_of(order(tf::kDefaultSettings, 1, 1, in), LaunchFault::ProgramFailure) == e.pct);
    tf::Settings s = tf::kDefaultSettings;
    s.pattern = 0;
    CHECK(chance_of(order(s, 1, 1, in), LaunchFault::ProgramFailure) == std::min(e.pct, 0.0));
    for (const tf::Date date : {tf::Date{1940, 5, 31}, tf::Date{1942, 1, 31}}) {
      in.date = date;
      CHECK(chance_of(order(tf::kDefaultSettings, 1, 1, in), LaunchFault::ProgramFailure) ==
            std::min(e.pct, 0.0));
    }
    CHECK((forced_plan("program_failure", 1, e.type).launch == LaunchFault::ProgramFailure) ==
          (e.pct > 0));
  }
  const tf::ParsedText p = tf::parse_text_file("[Rates]\nprogram_failure_late=11\n");
  CHECK(p.notes.empty());
  CHECK(chance_of(tf::order_shot(tf::kDefaultSettings, 1, 1, shot_of(TorpedoType::Lut1), nullptr,
                                 p.options.rates),
                  LaunchFault::ProgramFailure) == 11);
}

TEST_CASE("program failure: a third circle, a third mirror the pattern, a third run straight on") {
  int circle = 0, mirror = 0, straight = 0;
  Spread radius, side;
  for (int shot = 1; shot <= 600; ++shot) {
    CAPTURE(shot);
    const TorpedoType type = shot % 2 ? TorpedoType::Fat2 : TorpedoType::Lut2;
    tf::Plan plan = forced_plan("program_failure", shot, type);
    Torpedo t = pattern_torpedo(plan);
    t.dt_s = 0.25f;
    t.go(850);
    REQUIRE(t.run.fault_begun);
    const std::string end = t.go_to_range().end(3000);
    REQUIRE(ok(end));
    CHECK(end.find("program failure") == std::string::npos);
    if (!t.written_to(tf::Field::PatternTurnDeg).empty()) {
      ++mirror;
      CHECK(t.run.game_steers);
      continue;
    }
    CHECK_FALSE(t.run.game_steers);
    const auto turn = t.written_to(tf::Field::TurnRadiusM);
    if (turn.empty()) {
      ++straight;
      CHECK(t.t.yaw_deg == 0);
      continue;
    }
    ++circle;
    CHECK(turn[0].at.run_m >= 800);
    CHECK(turn[0].at.run_m < 804);
    radius.add(turn[0].write.value);
    side.add(t.t.yaw_deg);
    CHECK(std::fabs(t.t.yaw_deg) > 360 * 4);
  }
  for (const int n : {circle, mirror, straight}) {
    CHECK(n > 165);
    CHECK(n < 235);
  }
  CHECK(radius.covers(95, 170));
  CHECK(side.both_sides_alike());
}

TEST_CASE("program failure, mirrored: its track is the mirror image of the right one") {
  for (const TorpedoType type : {TorpedoType::Fat1, TorpedoType::Lut1}) {
    CAPTURE(tf::type_name(type));
    Torpedo right = pattern_torpedo(forced_plan("none", 1, type));
    Torpedo mirrored = pattern_torpedo(forced_plan("program_failure:mirror", 1, type));
    right.plan.drift = mirrored.plan.drift = {};
    float furthest = 0;
    while (right.t.run_m < 6000) {
      right.go(right.t.run_m + 100);
      mirrored.go(mirrored.t.run_m + 100);
      CHECK(mirrored.t.yaw_deg == doctest::Approx(-right.t.yaw_deg).epsilon(0.001));
      CHECK(std::fabs(mirrored.t.at.x + right.t.at.x) < 1);
      CHECK(std::fabs(mirrored.t.at.z - right.t.at.z) < 1);
      furthest = std::max(furthest, std::fabs(right.t.at.x));
    }
    CHECK(furthest > 600);
    CHECK(ok(mirrored.end(3)));
  }
}

TEST_CASE("program failure, mirrored: about its course, when it was fired at an angle") {
  Torpedo t = pattern_torpedo(forced_plan("program_failure:mirror", 1, TorpedoType::Fat2));
  t.t.course_deg = 40;
  t.t.pattern->heading_deg = 40 + 90;
  t.go(805);
  CHECK(t.t.pattern->heading_deg == doctest::Approx(40 - 90));
  CHECK(t.t.course_deg == doctest::Approx(40));
  t.go(1230);  // half a leg later it turns to starboard
  CHECK(t.t.course_deg == doctest::Approx(40 - 180));
  CHECK(ok(t.go_to_range().end(3000)));
}

TEST_CASE("self-check: a program failure that doesn't come is a mismatch") {
  for (const char* fault :
       {"program_failure:circle", "program_failure:mirror", "program_failure:straight"})
    for (const TorpedoType type : {TorpedoType::Fat2, TorpedoType::Lut2}) {
      CAPTURE(fault);
      Torpedo t = pattern_torpedo(forced_plan(fault, 1, type));
      t.obeys = false;
      t.run.game_steers = true;
      while (t.t.run_m < 5000) {
        t.go(t.t.run_m + 1);
        t.run.game_steers = true;  // the game's pattern goes on
      }
      CHECK(mismatch(t.end(3000), "off its planned"));
    }
}

TEST_CASE("program failure: the trace says what the torpedo does, and from where") {
  const auto story = [](const char* fault, TorpedoType type) {
    Torpedo t = pattern_torpedo(forced_plan(fault, 1, type));
    return row_of(t.go(810).rows, "did", "program_failure").detail;
  };
  CHECK(story("program_failure:circle", TorpedoType::Fat2).find("circles to ") == 0);
  CHECK(story("program_failure:mirror", TorpedoType::Fat2).find(
            "pattern mirrored, first turn to starboard instead of port, from 80") == 0);
  CHECK(story("program_failure:mirror", TorpedoType::Lut2).find(
            "pattern mirrored, first turn to starboard instead of port, from 80") == 0);
  // The game's standard LUT pattern lies along its course, and a drift of a degree or two
  // either way doesn't matter.
  for (int shot = 1; shot <= 10; ++shot) {
    CAPTURE(shot);
    Torpedo t = pattern_torpedo(forced_plan("program_failure:mirror", shot, TorpedoType::Lut1));
    t.t.pattern->heading_deg = 0;
    t.t.pattern->turn_deg = 90;
    CHECK(row_of(t.go(810).rows, "did", "program_failure").detail.find(
              "pattern mirrored, first turn to port instead of starboard, from 80") == 0);
    CHECK(t.t.course_deg > 80);
  }
  CHECK(story("program_failure:straight", TorpedoType::Lut2).find(
            "never begins its pattern, runs straight on from 80") == 0);
}

TEST_CASE("program failure: a pattern that would begin beyond the range can't go wrong") {
  Torpedo t = pattern_torpedo(forced_plan("program_failure", 1, TorpedoType::Fat2), 9000);
  CHECK(ok(t.go_to_range().end(3000)));
  CHECK(t.t.yaw_deg == 0);
  CHECK(row_of(t.rows, "did", "program_failure").detail ==
        "no pattern to go wrong: it would begin after 9000 m, and the range is 6000 m");
}

TEST_CASE("pattern drift: its size for a FAT and a LUT, and none for the others") {
  Spread fat_deeper, deeper, heading, wider;
  for (int shot = 1; shot <= 400; ++shot) {
    const tf::PatternDrift fat =
        order(tf::kDefaultSettings, 3, shot, shot_of(TorpedoType::Fat1)).drift;
    fat_deeper.add(fat.deeper_m);
    REQUIRE(fat.heading_deg == 0);
    REQUIRE(fat.port_wider == 0);
    const tf::PatternDrift lut =
        order(tf::kDefaultSettings, 3, shot, shot_of(TorpedoType::Lut2)).drift;
    deeper.add(lut.deeper_m);
    heading.add(lut.heading_deg);
    wider.add(lut.port_wider);
  }
  // A few of them are surface runners, or hunt: those don't go deeper.
  CHECK(fat_deeper.low == 0);
  CHECK(fat_deeper.high == doctest::Approx(1.5).epsilon(0.02));
  CHECK(deeper.high == doctest::Approx(1.5).epsilon(0.02));
  CHECK(heading.covers(-2.75, 2.75));
  CHECK(heading.both_sides_alike());
  CHECK(wider.covers(0, 0.15));
  Spread none;
  for (int shot = 1; shot <= 400; ++shot)
    none.add(forced_plan("none", shot, TorpedoType::Fat2).drift.deeper_m);
  CHECK(none.covers(0.3, 1.5));
  for (const TorpedoType type : {TorpedoType::T1, TorpedoType::T2, TorpedoType::T3,
                                 TorpedoType::T4, TorpedoType::T5, TorpedoType::T7,
                                 TorpedoType::T11}) {
    const tf::Plan plan = order(tf::kDefaultSettings, 1, 1, shot_of(type));
    CHECK(plan.standing.size() == 1);  // the depth error
    CHECK(plan.drift.deeper_m == 0);
  }
}

TEST_CASE("pattern drift follows the pattern group and a rate below 1") {
  const tf::Forced nothing;
  const auto plan_at = [&](const tf::Settings& s) {
    return tf::order_shot(s, 1, 5, shot_of(TorpedoType::Lut1), &nothing);
  };
  tf::Settings s = tf::kDefaultSettings;
  const tf::PatternDrift full = plan_at(s).drift;
  s.multiplier = 3;
  CHECK(plan_at(s).drift.deeper_m == full.deeper_m);
  s.multiplier = 0.1f;
  CHECK(plan_at(s).drift.deeper_m == doctest::Approx(full.deeper_m / 10));
  CHECK(plan_at(s).drift.heading_deg == doctest::Approx(full.heading_deg / 10));
  CHECK(plan_at(s).drift.port_wider == doctest::Approx(full.port_wider / 10));
  s = tf::kDefaultSettings;
  s.pattern = 0;
  const tf::Plan off = plan_at(s);
  CHECK(off.drift.deeper_m == 0);
  CHECK(off.drift.heading_deg == 0);
  CHECK(off.drift.port_wider == 0);
  const auto rows = tf::order_rows(5, 1, shot_of(TorpedoType::Lut1), off);
  CHECK(row_of(rows, "standing", "pattern_drift").chance_pct == "off");
  CHECK(row_of(rows, "standing", "depth_error").chance_pct == "");
}

TEST_CASE("pattern drift: deeper in the turns only, and back up after each") {
  for (const TorpedoType type : {TorpedoType::Fat2, TorpedoType::Lut2})
    for (int shot = 1; shot <= 10; ++shot) {
      CAPTURE(tf::type_name(type));
      CAPTURE(shot);
      Torpedo t = pattern_torpedo(forced_plan("none", shot, type));
      const float set = 4 + t.plan.depth_error_m, deeper = t.plan.drift.deeper_m;
      REQUIRE(deeper >= 0.3f);
      int turning = 0;
      while (t.t.run_m < 5900) {
        const bool before = t.t.yaw_deg != t.t.course_deg;
        t.go(t.t.run_m + 1);
        if ((t.t.yaw_deg != t.t.course_deg) != before || t.t.run_m < 12) continue;
        turning += before;
        CHECK(t.t.set_depth_m == doctest::Approx(before ? set + deeper : set));
      }
      CHECK(turning > 800);
      CHECK(ok(t.end(3)));
    }
}

TEST_CASE("pattern drift: a LUT's pattern is off by an angle, and its port loops are wider") {
  for (int shot = 1; shot <= 10; ++shot) {
    CAPTURE(shot);
    Torpedo t = pattern_torpedo(forced_plan("none", shot, TorpedoType::Lut1));
    const tf::PatternDrift drift = t.plan.drift;
    int port = 0, starboard = 0;
    while (t.t.run_m < 5900) {
      const bool begun = t.t.pattern->in_turn();
      t.go(t.t.run_m + 1);
      if (!begun || !t.t.pattern->in_turn()) continue;
      const float turn = t.t.course_deg - t.t.yaw_deg;
      if (std::fabs(turn) < 5 || std::fabs(turn) > 170) continue;
      ++(turn > 0 ? port : starboard);
      CHECK(t.turn_radius_m ==
            doctest::Approx(turn > 0 ? 105 * (1 + drift.port_wider) : 105.0f));
    }
    CHECK(port > 200);
    CHECK(starboard > 200);
    CHECK(t.t.pattern->heading_deg == doctest::Approx(-60 + drift.heading_deg));
    CHECK(ok(t.end(3)));
  }
}

TEST_CASE("pattern drift comes with a mirrored pattern, not with one that never begins") {
  Torpedo mirrored = pattern_torpedo(forced_plan("program_failure:mirror", 1, TorpedoType::Lut2));
  const tf::PatternDrift drift = mirrored.plan.drift;
  CHECK(ok(mirrored.go(5000).end(3)));
  CHECK(mirrored.t.pattern->heading_deg == doctest::Approx(60 - drift.heading_deg));
  CHECK(mirrored.written_to(tf::Field::SetDepthM).size() >= 4);
  for (const char* fault : {"program_failure:straight", "program_failure:circle"}) {
    Torpedo t = pattern_torpedo(forced_plan(fault, 1, TorpedoType::Lut2));
    CHECK(ok(t.go(5000).end(3)));
    CHECK(t.written_to(tf::Field::SetDepthM).empty());
  }
}

TEST_CASE("a course fault ends the pattern, in a turn as well, and the torpedo comes back up") {
  int in_turn = 0;
  for (int shot = 1; shot <= 40; ++shot)
    for (const char* fault : {"circular_run", "turns_back", "veers_off"}) {
      CAPTURE(shot);
      CAPTURE(fault);
      Torpedo t = pattern_torpedo(forced_plan(fault, shot, TorpedoType::Fat2), 100);
      while (t.run.game_steers) t.go(t.t.run_m + 1);
      in_turn += t.t.pattern->in_turn() && t.t.yaw_deg != t.t.course_deg &&
                 !t.written_to(tf::Field::SetDepthM).empty();
      const float course = t.t.course_deg;
      t.go(5900);
      CHECK(t.t.course_deg == course);
      CHECK(t.t.set_depth_m == doctest::Approx(4 + t.plan.depth_error_m));
      CHECK(ok(t.end(3)));
    }
  CHECK(in_turn > 5);
}

TEST_CASE("surface runners and hunting torpedoes don't go deeper in the turns") {
  for (const char* fault : {"surface_runner:flat", "surface_runner:leap", "erratic_run:hunt"})
    for (int shot = 1; shot <= 5; ++shot) {
      CAPTURE(fault);
      CAPTURE(shot);
      Torpedo t = pattern_torpedo(forced_plan(fault, shot, TorpedoType::Fat2));
      CHECK(t.plan.drift.deeper_m == 0);
      CHECK(ok(t.go(5900).end(3)));
      CHECK(t.t.pattern->phase != tf::Pattern::Phase::FirstRun);
    }
}

TEST_CASE("pattern drift: the trace gives its size at the order, and says when it shows") {
  const auto standing = [](const char* fault, TorpedoType type) {
    const tf::Plan plan = forced_plan(fault, 1, type);
    return row_of(tf::order_rows(1, 1, shot_of(type), plan), "standing", "pattern_drift").detail;
  };
  const tf::PatternDrift lut = forced_plan("none", 1, TorpedoType::Lut2).drift;
  CHECK(standing("none", TorpedoType::Lut2) ==
        tf::text("%.1f m deeper in turns (range 0.3 to 1.5), pattern off by %+.1f degrees (range "
                 "-2.75 to +2.75), port loops %.0f%% wider (range 0 to 15)",
                 lut.deeper_m, lut.heading_deg, lut.port_wider * 100));
  CHECK(standing("none", TorpedoType::Fat2) ==
        tf::text("%.1f m deeper in turns (range 0.3 to 1.5)", lut.deeper_m));
  CHECK(standing("surface_runner", TorpedoType::Fat2).find("ignored by a surface runner") !=
        std::string::npos);
  CHECK(standing("erratic_run:hunt", TorpedoType::Fat2).find("ignored by a hunting torpedo") !=
        std::string::npos);
  Torpedo t = pattern_torpedo(forced_plan("none", 1, TorpedoType::Lut2));
  t.go(5900);
  int said = 0;
  for (const tf::TraceRow& r : t.rows) said += r.name == "pattern_drift";
  CHECK(said == 1);  // not in every turn again
  CHECK(row_of(t.rows, "did", "pattern_drift").detail.find("first turn, from 80") == 0);
}

TEST_CASE("an erratic FAT or LUT only hunts, and keeps to its pattern") {
  for (const TorpedoType type : {TorpedoType::Fat1, TorpedoType::Lut2})
    for (int shot = 1; shot <= 12; ++shot) {
      CAPTURE(shot);
      Torpedo t = pattern_torpedo(forced_plan("erratic_run", shot, type));
      CHECK(ok(t.go(5900).end(3)));
      CHECK(t.run.game_steers);
      CHECK(t.written_to(tf::Field::CourseDeg).empty());
      CHECK_FALSE(t.written_to(tf::Field::SetDepthM).empty());
      const auto rows = tf::order_rows(shot, 1, shot_of(type), t.plan);
      CHECK(row_of(rows, "launch", "erratic_run").detail == "form: hunt");
    }
}

TEST_CASE("an erratic FAT or LUT that is forced to snake hunts instead, with a note") {
  for (const char* form : {"snake", "both"}) {
    const std::string fault = std::string("erratic_run:") + form;
    const tf::Plan plan = forced_plan(fault, 1, TorpedoType::Fat2);
    CHECK(plan.launch == LaunchFault::ErraticRun);
    CHECK(plan.not_possible == std::vector<std::string>{fault});
    CHECK(row_of(tf::order_rows(1, 1, shot_of(TorpedoType::Fat2), plan), "launch", "erratic_run")
              .detail == "form: hunt");
    CHECK(forced_plan(fault, 1, TorpedoType::T2).not_possible.empty());
  }
}

// -- homing failures ---------------------------------------------------------

TEST_CASE("homing failure: 1.2% of homing torpedoes, and no others") {
  const struct {
    TorpedoType type;
    double pct;
  } expected[] = {{TorpedoType::T4, 1.2}, {TorpedoType::T5, 1.2},  {TorpedoType::T11, 1.2},
                  {TorpedoType::T1, -1}, {TorpedoType::T2, -1},   {TorpedoType::T3, -1},
                  {TorpedoType::T7, -1}, {TorpedoType::Fat1, -1}, {TorpedoType::Fat2, -1},
                  {TorpedoType::Lut1, -1}, {TorpedoType::Lut2, -1}};
  for (const auto& e : expected) {
    CAPTURE(tf::type_name(e.type));
    const tf::Plan plan = order(tf::kDefaultSettings, 1, 1, shot_of(e.type));
    CHECK(chance_of(plan, LaunchFault::HomingFailure) == e.pct);
  }
  tf::Settings s = tf::kDefaultSettings;
  s.course = 0;
  CHECK(chance_of(order(s, 1, 1, shot_of(TorpedoType::T5)), LaunchFault::HomingFailure) == 0);
}

TEST_CASE("homing torpedoes: every fault from their own columns, 7.6% together, 9.6% for a T V") {
  for (const TorpedoType type : {TorpedoType::T4, TorpedoType::T5, TorpedoType::T11}) {
    CAPTURE(tf::type_name(type));
    // Winter, far north, rough and shallow: none of that counts for them.
    tf::ShotInputs in = shot_of(type);
    in.date = {1944, 1, 15};
    in.latitude_deg = 70;
    in.wind_ms = 15;
    in.set_depth_m = 2;
    const tf::Plan plan = order(tf::kDefaultSettings, 1, 1, in);
    CHECK(chance_of(plan, LaunchFault::SurfaceRunner) == doctest::Approx(0.3));
    CHECK(chance_of(plan, LaunchFault::DeadTorpedo) == doctest::Approx(0.9));
    CHECK(chance_of(plan, LaunchFault::LaunchFailure) == doctest::Approx(5.2));
    double all = 0;
    for (const tf::LaunchChance& c : plan.chances) all += c.pct;
    CHECK(all == doctest::Approx(type == TorpedoType::T4 ? 7.6 : 9.6));
  }
}

TEST_CASE("homing failure: half run at the wrong depth; a sixth each circle, veer or come back") {
  int depth = 0, circles = 0, veers = 0, own_boat = 0;
  for (int shot = 1; shot <= 600; ++shot) {
    const tf::Plan plan = forced_plan("homing_failure", shot, TorpedoType::T5);
    const auto is = [&](const char* form) {
      return plan.form == forced_plan(std::string("homing_failure:") + form, shot,
                                      TorpedoType::T5).form;
    };
    depth += is("depth");
    circles += is("circle");
    veers += is("veer");
    own_boat += is("own_boat");
  }
  CHECK(depth + circles + veers + own_boat == 600);
  CHECK(depth > 260);
  CHECK(depth < 340);
  for (const int n : {circles, veers, own_boat}) {
    CHECK(n > 70);
    CHECK(n < 130);
  }
}

TEST_CASE("homing failure, depth: 2 to 4 m off, up or down, and the torpedo still homes") {
  Spread off, side;
  for (int shot = 1; shot <= 200; ++shot) {
    CAPTURE(shot);
    const tf::Plan plan = forced_plan("homing_failure:depth", shot, TorpedoType::T5);
    Torpedo t(plan, 12);
    t.game_homes_to_deg = 70.0f;
    t.dt_s = 0.25f;
    const std::string end = t.go_to_range().end(3000);
    const double by = t.t.set_depth_m - 12 - plan.depth_error_m;
    off.add(std::fabs(by));
    side.add(by);
    CHECK(t.t.yaw_deg == doctest::Approx(70));
    CHECK(ok(end));
  }
  CHECK(off.covers(2, 4));
  CHECK(side.both_sides_alike());
  Torpedo stays(forced_plan("homing_failure:depth", 1, TorpedoType::T5), 12);
  stays.stuck_at_m = 12;
  CHECK(mismatch(stays.go_to_range().end(3000), "was planned"));
}

TEST_CASE("homing failure, depth: always down if up would rise above 1 m") {
  int up = 0;
  for (int shot = 1; shot <= 200; ++shot) {
    CAPTURE(shot);
    tf::Plan plan = forced_plan("homing_failure:depth", shot, TorpedoType::T4);
    plan.depth_error_m = 0;
    Torpedo t(plan, 2.5f);  // no room for the least, 2 m
    t.go(10);
    CHECK(t.t.set_depth_m >= 4.5f);
    CHECK(t.t.set_depth_m <= 6.5f);
    Torpedo with_some_room(plan, 4);
    with_some_room.go(10);
    CHECK(with_some_room.t.set_depth_m >= 1);
    CHECK(std::fabs(with_some_room.t.set_depth_m - 4) >= 2);
    up += with_some_room.t.set_depth_m < 4;
  }
  CHECK(up > 30);  // a quarter: half go up, and half of those by 3 m at most
  CHECK(up < 70);
}

TEST_CASE("homing failure: the forms that steer replace the game's homing from 400 m on") {
  for (const char* form : {"circle", "veer", "own_boat"}) {
    CAPTURE(form);
    Torpedo t(forced_plan(std::string("homing_failure:") + form, 3, TorpedoType::T5));
    t.game_homes_to_deg = 70.0f;
    t.go(400);
    CHECK(t.written_to(tf::Field::CourseDeg).empty());
    CHECK(t.run.game_steers);
    t.go(402);
    REQUIRE(t.written_to(tf::Field::CourseDeg).size() == 1);
    CHECK(t.written_to(tf::Field::CourseDeg)[0].at.run_m < 401);
    CHECK_FALSE(t.run.game_steers);
    CHECK(t.t.course_deg != 70);
    CHECK_FALSE(t.go(3000).run.game_steers);
    // Also once it has hit something without exploding.
    CHECK_FALSE(t.hit(false).run.game_steers);
  }
}

TEST_CASE("homing failure, circle: to either side, radius 95 to 170 m, to the end of its range") {
  Spread radius, side;
  for (int shot = 1; shot <= 200; ++shot) {
    CAPTURE(shot);
    Torpedo t(forced_plan("homing_failure:circle", shot, TorpedoType::T5));
    t.game_homes_to_deg = 70.0f;
    t.dt_s = 0.25f;
    const std::string end = t.go_to_range().end(3000);
    REQUIRE(t.written_to(tf::Field::TurnRadiusM).size() == 1);
    radius.add(t.turn_radius_m);
    side.add(t.t.yaw_deg);
    CHECK(std::fabs(t.t.yaw_deg) > 1400);
    CHECK(ok(end));
  }
  CHECK(radius.covers(95, 170));
  CHECK(side.both_sides_alike());
  Torpedo straight(forced_plan("homing_failure:circle", 1, TorpedoType::T5));
  straight.obeys = false;
  CHECK(mismatch(straight.go_to_range().end(3000), "off its planned circle"));
}

TEST_CASE("homing failure, veer: 10 to 60 degrees to either side, then straight on") {
  Spread angle, side;
  for (int shot = 1; shot <= 200; ++shot) {
    CAPTURE(shot);
    Torpedo t(forced_plan("homing_failure:veer", shot, TorpedoType::T4));
    t.game_homes_to_deg = 150.0f;
    t.dt_s = 0.25f;
    t.t.course_deg = 20;
    const std::string end = t.go_to_range().end(3000);
    angle.add(std::fabs(t.t.yaw_deg - 20));
    side.add(t.t.yaw_deg - 20);
    CHECK(ok(end));
  }
  CHECK(angle.covers(10, 60));
  CHECK(side.both_sides_alike());
}

namespace {

float distance_m(tf::Point a, tf::Point b) { return std::hypot(a.x - b.x, a.z - b.z); }

}  // namespace

TEST_CASE("homing failure, own boat: it comes back, follows a moving boat, and keeps its depth") {
  for (const float fired_to_deg : {0.0f, 90.0f, -130.0f}) {
    CAPTURE(fired_to_deg);
    const tf::Plan plan = forced_plan("homing_failure:own_boat", 1, TorpedoType::T5);
    Torpedo t(plan, 6);
    t.game_homes_to_deg = 70.0f;
    t.t.course_deg = fired_to_deg;
    float nearest = 1e9f;
    for (float to = 5; to <= 3000 && nearest > 10; to += 5) {
      t.go(to);
      t.boat = tf::Point{to * 0.25f, to * -0.1f};
      if (to > 400) nearest = std::min(nearest, distance_m(t.t.at, *t.boat));
    }
    CHECK(nearest <= 10);
    CHECK(t.t.set_depth_m == doctest::Approx(6 + plan.depth_error_m));
    // Aimed afresh every 2 s.
    const auto aims = t.written_to(tf::Field::CourseDeg);
    REQUIRE(aims.size() > 5);
    for (std::size_t i = 1; i < aims.size(); ++i)
      CHECK(aims[i].t_s - aims[i - 1].t_s == doctest::Approx(2).epsilon(0.03));
    CHECK(ok(t.end(5)));
  }
}

TEST_CASE("homing failure, own boat: one that passes over it comes round again, the short way") {
  Torpedo t(forced_plan("homing_failure:own_boat", 1, TorpedoType::T5));
  int passes = 0;
  bool near = false;
  for (float to = 405; to <= 4500; to += 5) {
    t.go(to);
    const bool now_near = distance_m(t.t.at, {0, 0}) < 20;
    passes += now_near && !near;
    near = now_near;
  }
  CHECK(passes >= 3);
  for (const auto& w : t.written_to(tf::Field::CourseDeg))
    CHECK(std::fabs(w.write.value - w.at.yaw_deg) <= 180.01f);
  CHECK(ok(t.go_to_range().end(3000)));
}

TEST_CASE("homing failure, own boat: with the boat gone it runs straight on") {
  Torpedo t(forced_plan("homing_failure:own_boat", 1, TorpedoType::T5));
  t.game_homes_to_deg = 70.0f;
  t.go(900);
  t.boat.reset();
  t.go(1300);
  const float yaw = t.t.yaw_deg;
  CHECK(t.go(3000).t.yaw_deg == yaw);
  CHECK(ok(t.go_to_range().end(3000)));
}

TEST_CASE("self-check: a homing torpedo that doesn't come back as planned is a mismatch") {
  Torpedo t(forced_plan("homing_failure:own_boat", 1, TorpedoType::T5));
  t.obeys = false;
  CHECK(mismatch(t.go_to_range().end(3000), "off its planned course"));
}

TEST_CASE("homing failure: the trace says what the torpedo does, and from where") {
  const auto detail = [](const char* form) {
    Torpedo t(forced_plan(std::string("homing_failure:") + form, 1, TorpedoType::T5), 8);
    t.go(1000);
    return row_of(t.rows, "did", "homing_failure").detail;
  };
  CHECK(detail("circle").find(" m, from 400 m of run") != std::string::npos);
  CHECK(detail("circle").find("to ") == 0);
  CHECK(detail("veer").find(", at 400 m of run") != std::string::npos);
  CHECK(detail("own_boat") == "homes on the own boat, from 400 m of run");
  CHECK(detail("depth").find(": steers to ") != std::string::npos);
}

TEST_CASE("erratic run: a third hunt, a third snake, a third do both, and a tester can pick") {
  int hunts = 0, snakes = 0, both = 0;
  for (int shot = 1; shot <= 300; ++shot) {
    Torpedo t(forced_plan("erratic_run", shot));
    t.go(500);
    const bool depth = !t.written_to(tf::Field::SetDepthM).empty();
    const bool course = !t.written_to(tf::Field::CourseDeg).empty();
    REQUIRE((depth || course));
    ++(depth && course ? both : depth ? hunts : snakes);
  }
  for (const int n : {hunts, snakes, both}) {
    CHECK(n > 75);
    CHECK(n < 125);
  }
  for (const char* form : {"hunt", "snake", "both"}) {
    const std::string name = form;
    Torpedo t(forced_plan("erratic_run:" + name, 1));
    t.go(500);
    CHECK(t.written_to(tf::Field::SetDepthM).empty() == (name == "snake"));
    CHECK(t.written_to(tf::Field::CourseDeg).empty() == (name == "hunt"));
  }
}

TEST_CASE("erratic run: it begins at 50 m, or once the first turn is finished") {
  Torpedo straight(forced_plan("erratic_run", 1));
  straight.go(200);
  CHECK(straight.writes.at(0).at.run_m >= 50);
  CHECK(straight.writes.at(0).at.run_m < 51);
  Torpedo turning(forced_plan("erratic_run", 1));
  turning.t.course_deg = 90;
  turning.go(400);
  CHECK(turning.writes.at(0).at.yaw_deg == doctest::Approx(90).epsilon(0.01));
  CHECK(turning.writes.at(0).at.run_m > 100);
}

TEST_CASE("erratic run, hunting: 1 to 2.5 m either side of its depth, the depth error included") {
  Spread swing;
  for (int shot = 1; shot <= 100; ++shot) {
    CAPTURE(shot);
    const tf::Plan plan = forced_plan("erratic_run:hunt", shot);
    const float centre = 8 + plan.depth_error_m;
    Torpedo t(plan, 8);
    t.go(600);
    Spread depth;
    while (t.t.run_m < 2500) {
      t.go(t.t.run_m + 5);
      depth.add(t.t.depth_m);
    }
    CHECK((depth.low + depth.high) / 2 == doctest::Approx(centre).epsilon(0.02));
    swing.add((depth.high - depth.low) / 2);
    CHECK(ok(t.end(3)));
  }
  CHECK(swing.low == doctest::Approx(1).epsilon(0.1));
  CHECK(swing.high == doctest::Approx(2.5).epsilon(0.05));
}

TEST_CASE("self-check: an erratic run that hunts about its set depth, without its depth error") {
  tf::ShotInputs in = shot_of(TorpedoType::T2);
  in.date = {1940, 1, 1};  // up to 2.7 m too deep
  tf::Forced hunt;
  REQUIRE(tf::add_fault_named("erratic_run:hunt", hunt));
  int large = 0;
  for (int shot = 1; shot <= 40; ++shot) {
    tf::Plan plan = tf::order_shot(tf::kDefaultSettings, 1, shot, in, &hunt);
    if (plan.depth_error_m < 2.2f) continue;
    ++large;
    CAPTURE(shot);
    Torpedo t(plan, 8);
    t.go(1000);
    CHECK(t.run.check.expected.depth_m == t.run.hunt.centre_m);
    CHECK(t.run.steers_to_m == t.run.hunt.centre_m);
    CHECK(t.run.hunt.centre_m == doctest::Approx(8 + plan.depth_error_m));
    // As far up as a swing about 8 m would take it.
    t.t.depth_m = 8 - t.run.hunt.swing_m;
    CHECK(mismatch(t.go(1010).end(3000), "was planned"));
  }
  CHECK(large > 0);
}

TEST_CASE("self-check: h.sie's 25 m still shows when the torpedo hunts or circles") {
  for (const char* fault : {"erratic_run:hunt", "erratic_run:both", "circular_run:at_once"}) {
    CAPTURE(fault);
    CHECK(mismatch(Torpedo(forced_plan(fault, 1), 25).go(2000).end(3000), "was planned"));
  }
}

TEST_CASE("erratic run, hunting: a shallow one stays half a metre under the surface") {
  int held_down = 0;
  for (int shot = 1; shot <= 100; ++shot) {
    CAPTURE(shot);
    const tf::Plan plan = forced_plan("erratic_run:hunt", shot);
    Torpedo t(plan, 1);
    t.go(600);
    Spread depth;
    while (t.t.run_m < 2500) {
      t.go(t.t.run_m + 5);
      depth.add(t.t.depth_m);
    }
    // The depth error doesn't lift it above 1 m, but can take it deep enough to swing freely.
    const float highest = 1 + std::max(0.0f, plan.depth_error_m) - t.run.hunt.swing_m;
    held_down += highest < 0.5f;
    CHECK(depth.low == doctest::Approx(std::max(0.5f, highest)).epsilon(0.2));
    CHECK(depth.high - depth.low > 1.9);
    CHECK(ok(t.end(3)));
  }
  CHECK(held_down > 50);
}

TEST_CASE("erratic run, snaking: 5 to 15 degrees either side, 8 to 20 s a leg, the first one half") {
  Spread angle, leg_s, side;
  for (int shot = 1; shot <= 150; ++shot) {
    CAPTURE(shot);
    Torpedo t(forced_plan("erratic_run:snake", shot));
    t.t.course_deg = t.t.yaw_deg = 70;
    t.go(1200);
    const auto legs = t.written_to(tf::Field::CourseDeg);
    REQUIRE(legs.size() >= 4);
    const double first = legs[0].write.value - 70;
    side.add(first);
    angle.add(std::fabs(first));
    const double leg = legs[2].t_s - legs[1].t_s;
    leg_s.add(leg);
    CHECK(legs[1].t_s - legs[0].t_s == doctest::Approx(leg / 2).epsilon(0.02));
    CHECK(legs[3].t_s - legs[2].t_s == doctest::Approx(leg).epsilon(0.02));
    for (std::size_t i = 1; i < legs.size(); ++i)
      CHECK(legs[i].write.value - 70 == doctest::Approx(i % 2 ? -first : first).epsilon(0.001));
    CHECK(ok(t.end(3)));
  }
  CHECK(angle.covers(5, 15));
  CHECK(leg_s.covers(7.9, 20.1));
  CHECK(side.both_sides_alike());
}

TEST_CASE("self-check: an erratic run that doesn't hunt or snake is a mismatch") {
  for (int shot = 1; shot <= 10; ++shot) {
    CAPTURE(shot);
    for (const char* form : {"erratic_run:hunt", "erratic_run:snake", "erratic_run:both"}) {
      CAPTURE(form);
      CHECK(ok(Torpedo(forced_plan(form, shot)).go_to_range().end(3000)));
      Torpedo stubborn(forced_plan(form, shot));
      stubborn.obeys = false;
      CHECK(mismatch(stubborn.go_to_range().end(3000), "planned"));
    }
    Torpedo deep(forced_plan("erratic_run:hunt", shot));
    // Set 4 m, with an error of 1.5 m and swinging 2.5 m at the most.
    deep.go(700).t.depth_m = 11;
    CHECK(mismatch(deep.go(710).end(3000), "was planned"));
  }
  Torpedo climbing(forced_plan("erratic_run:hunt", 1));
  climbing.t.depth_m = 60;
  CHECK(ok(climbing.go_to_range().end(3000)));
}

TEST_CASE("erratic run: the trace says how it swings") {
  const auto detail_of = [](const char* fault) {
    tf::Plan plan = forced_plan(fault, 1);
    plan.depth_error_m = 0;
    tf::RunState run;
    tf::TorpedoState t = at(0, 30, 6);
    t.set_depth_m = 6;
    tf::step(1, plan, run, t, 0.05f);
    t.run_m = 60;
    return tf::step(1, plan, run, t, 0.05f).rows.at(0).detail;
  };
  const std::string hunt = detail_of("erratic_run:hunt"), snake = detail_of("erratic_run:snake"),
                    both = detail_of("erratic_run:both");
  CHECK(hunt.find(" m either side of 6.0 m, from 60 m of run") != std::string::npos);
  CHECK(snake.find(" degrees either side, ") != std::string::npos);
  CHECK(snake.find(" s a leg, from 60 m of run") != std::string::npos);
  CHECK(both.find(" m either side of 6.0 m, and ") != std::string::npos);
}

// -- depth: surface runners: what they do ------------------------------------

namespace {

tf::Plan surface_runner(const char* form, int shot = 1) {
  tf::Forced f;
  REQUIRE(tf::add_fault_named(std::string("surface_runner:") + form, f));
  return tf::order_shot(tf::kDefaultSettings, 1, shot, shot_of(TorpedoType::T2), &f);
}
int count(const std::vector<tf::TraceRow>& rows, const std::string& what) {
  int n = 0;
  for (const tf::TraceRow& r : rows) n += r.detail.find(what) != std::string::npos;
  return n;
}

}  // namespace

TEST_CASE("surface runners: half run flat, half leap") {
  int leapers = 0, all = 0;
  tf::Settings s = tf::kDefaultSettings;
  s.multiplier = 5;
  const int leap = surface_runner("leap").form;
  tf::ShotInputs in = shot_of(TorpedoType::T2);
  in.date = {1940, 5, 31};  // when they are most common
  for (int shot = 1; shot <= 20000; ++shot) {
    const tf::Plan plan = order(s, 1, shot, in);
    if (plan.launch != LaunchFault::SurfaceRunner) continue;
    ++all;
    leapers += plan.form == leap;
  }
  CHECK(all > 3000);
  CHECK(100.0 * leapers / all == doctest::Approx(50).epsilon(0.05));
}

TEST_CASE("a flat surface runner steers to the surface and stays there, without its depth error") {
  const tf::Plan plan = surface_runner("flat");
  CHECK(plan.depth_error_m == 0);
  CHECK(row_of(tf::order_rows(1, 1, shot_of(TorpedoType::T2), plan), "standing", "depth_error")
            .detail.find("ignored by a surface runner") != std::string::npos);
  Torpedo t(plan);
  t.go(1);
  CHECK(t.t.set_depth_m == 0);
  CHECK(t.dive_limit_deg == 3);  // the game's own
  t.go(3000);
  CHECK(t.t.set_depth_m == 0);
  CHECK(t.dive_limit_deg == 3);
  CHECK(ok(t.go_to_range().end(3000)));
}

TEST_CASE("a leaper leaves the water 1 to 3 times, then dives to 10-15 m and stays there") {
  int with[4] = {};
  float least = 100, most = 0;
  for (int shot = 1; shot <= 100; ++shot) {
    CAPTURE(shot);
    Torpedo t(surface_runner("leap", shot));
    t.t.range_m = 1200;
    t.go(1);
    REQUIRE(t.dive_limit_deg == 12);
    int leaps = 0;
    bool out = false;
    while (t.t.run_m < 1100) {
      t.go(t.t.run_m + 0.1f);
      if (t.t.depth_m < -0.2f && !out) ++leaps;
      // Between two leaps it goes down to 5 m.
      if (t.t.depth_m > 5) out = false;
      if (t.t.depth_m < -0.2f) out = true;
    }
    REQUIRE(leaps >= 1);
    REQUIRE(leaps <= 3);
    ++with[leaps];
    CHECK(count(t.rows, "leaves the water") == leaps);
    CHECK(t.dive_limit_deg == 12);
    CHECK(t.t.depth_m == doctest::Approx(t.t.set_depth_m).epsilon(0.02));
    least = std::min(least, t.t.set_depth_m);
    most = std::max(most, t.t.set_depth_m);
    CHECK(ok(t.go_to_range().end(3000)));
  }
  for (const int leaps : {1, 2, 3}) CHECK(with[leaps] > 20);
  CHECK(least >= 10);
  CHECK(least < 10.4f);
  CHECK(most <= 15);
  CHECK(most > 14.6f);
}

TEST_CASE("a tube that a wave leaves above the water is no leap") {
  Torpedo t(surface_runner("leap"));
  t.t.depth_m = -0.5f;
  t.go(40);  // too soon to have been down and up again
  CHECK(count(t.rows, "leaves the water") == 0);
  t.go(1000);
  CHECK(count(t.rows, "leaves the water") >= 1);
  CHECK(ok(t.go_to_range().end(3000)));
}

TEST_CASE("both kinds of surface runner ignore the depth error, large or small") {
  for (const char* form : {"flat", "leap"}) {
    CAPTURE(form);
    for (int shot = 1; shot <= 50; ++shot) {
      const tf::Plan plan = surface_runner(form, shot);
      Torpedo with(plan);
      tf::Settings no_error = tf::kDefaultSettings;
      no_error.depth = 0;
      tf::Forced f;
      REQUIRE(tf::add_fault_named(std::string("surface_runner:") + form, f));
      Torpedo without(tf::order_shot(no_error, 1, shot, shot_of(TorpedoType::T2), &f));
      with.go(1500);
      without.go(1500);
      CHECK(with.t.set_depth_m == without.t.set_depth_m);
      CHECK(with.t.depth_m == without.t.depth_m);
      CHECK(count(with.rows, "steers to") == 0);
    }
  }
}

TEST_CASE("only a leaper gets another dive limit") {
  tf::Plan flat = surface_runner("flat"), leap = surface_runner("leap"), deep, dead;
  deep.launch = LaunchFault::TooDeep;
  dead.launch = LaunchFault::DeadTorpedo;
  for (const tf::Plan* p : {&flat, &deep, &dead}) {
    tf::RunState run;
    CHECK(written(tf::step(1, *p, run, at(0, 30, 1), 0.05f), tf::Field::DiveLimitDeg) == -1);
  }
  tf::RunState run;
  CHECK(written(tf::step(1, leap, run, at(0, 30, 1), 0.05f), tf::Field::DiveLimitDeg) == 12);
}

TEST_CASE("self-check: a surface runner that doesn't come up, leap or dive again is not ok") {
  for (const char* form : {"flat", "leap"}) {
    CAPTURE(form);
    Torpedo deep(surface_runner(form));
    deep.t.depth_m = deep.stuck_at_m = 25;  // as in h.sie's fake failure
    CHECK(mismatch(deep.go_to_range().end(3000), "0.0 m was planned"));
  }
  Torpedo never(surface_runner("leap"));
  never.stuck_at_m = 1;
  CHECK(mismatch(never.go_to_range().end(3000), "leap"));
  // It can hit a ship before that.
  Torpedo hits(surface_runner("leap"));
  CHECK(ok(hits.go(20).end(8)));
  Torpedo stays_up(surface_runner("leap"));
  while (!count(stays_up.rows, "for good")) stays_up.go(stays_up.t.run_m + 0.1f);
  stays_up.stuck_at_m = 2;
  CHECK(mismatch(stays_up.go_to_range().end(3000), "was planned"));
}

TEST_CASE("self-check: a leaper that rises 2 m more after its last leap has begun is ok") {
  Torpedo t(surface_runner("leap"));
  while (!count(t.rows, "for good")) t.go(t.t.run_m + 0.1f);
  t.go(t.t.run_m + 1);
  t.t.depth_m = -2.2f;  // it was still climbing steeply
  CHECK(ok(t.go_to_range().end(3000)));
}

TEST_CASE("self-check: a surface runner in rough sea is ok down to about 4 m") {
  Torpedo t(surface_runner("flat"));
  t.go(500);
  t.stuck_at_m = 4;
  CHECK(ok(t.go_to_range().end(3000)));
}

TEST_CASE("self-check: a deeper torpedo with its depth error is ok; one that keeps its depth is not") {
  tf::Forced f;
  f.launch = LaunchFault::TooDeep;
  tf::ShotInputs in = shot_of(TorpedoType::T2);
  in.date = {1940, 1, 1};  // an error of 0 or more
  const tf::Plan plan = tf::order_shot(tf::kDefaultSettings, 1, 1, in, &f);
  CHECK(ok(Torpedo(plan).go_to_range().end(3000)));
  Torpedo stays(plan);
  stays.stuck_at_m = 4;
  CHECK(mismatch(stays.go_to_range().end(3000), "was planned"));
  // h.sie's 25 m still shows with a depth error on top.
  CHECK(mismatch(Torpedo(plan, 25).go(600).end(3000), "was planned"));
}

// -- the forms of a launch fault ---------------------------------------------

TEST_CASE("a fault's forms get their shares of the roll, and have names") {
  const tf::Forms forms = {{{"half", 3}, {"sixth", 1}, {"third", 2}}};
  CHECK(tf::form_at(forms, 0) == 0);
  CHECK(tf::form_at(forms, 49.9) == 0);
  CHECK(tf::form_at(forms, 50.1) == 1);
  CHECK(tf::form_at(forms, 66.6) == 1);
  CHECK(tf::form_at(forms, 66.7) == 2);
  CHECK(tf::form_at(forms, 99.99) == 2);
  CHECK(tf::form_named(forms, "third") == 2);
  CHECK(tf::form_named(forms, "fourth") == -1);
  CHECK(tf::form_named(forms, "") == -1);
  CHECK(tf::form_at(tf::Forms(), 50) == -1);  // a fault with one way only
}

TEST_CASE("':' picks a form; one the fault doesn't have is refused and noted") {
  const tf::ParsedText p = tf::parse_text_file(
      "[Trace]\nFaultTrace=1\nForceFaults=dead_torpedo:leap+dud, dud:x, dead_torpedo:, none\n");
  CHECK(p.notes.size() == 3);
  for (int shot = 1; shot <= 3; ++shot) {
    CHECK(p.options.forced(shot)->launch == LaunchFault::None);
    CHECK_FALSE(p.options.forced(shot)->dud);
  }
}

// -- the shot table ----------------------------------------------------------

TEST_CASE("every order starts a fresh entry, also for a torpedo that has one") {
  const int torpedo = 0;
  tf::ShotTable table;
  tf::Shot& old = table.start(&torpedo, true);
  old.plan.launch = LaunchFault::DeadTorpedo;
  old.run.launched = true;
  const tf::Shot& fresh = table.start(&torpedo, true);
  CHECK(table.size() == 1);
  CHECK(fresh.number == 2);
  CHECK(fresh.plan.launch == LaunchFault::None);
  CHECK_FALSE(fresh.run.launched);
}

TEST_CASE("an entry is gone once dropped, and the others stay") {
  const int torpedoes[3] = {};
  tf::ShotTable table;
  for (const int& t : torpedoes) table.start(&t, true);
  table.drop(&torpedoes[1]);
  CHECK(table.find(&torpedoes[1]) == nullptr);
  REQUIRE(table.find(&torpedoes[0]) != nullptr);
  REQUIRE(table.find(&torpedoes[2]) != nullptr);
  CHECK(table.find(&torpedoes[0])->number == 1);
  CHECK(table.find(&torpedoes[2])->number == 3);
  table.drop(&torpedoes[1]);  // not there: nothing happens
  CHECK(table.size() == 2);
}

TEST_CASE("the shots of a salvo share its number, and each has its own") {
  const int t[4] = {};
  tf::ShotTable table;
  table.start(&t[0], true);
  table.start(&t[1], true);
  table.start(&t[2], false);
  table.start(&t[3], true);
  CHECK(table.find(&t[0])->salvo == 1);
  CHECK(table.find(&t[1])->salvo == 2);
  CHECK(table.find(&t[2])->salvo == 2);
  CHECK(table.find(&t[3])->salvo == 3);
  for (int i = 0; i < 4; ++i) CHECK(table.find(&t[i])->number == i + 1);
}

TEST_CASE("a salvo keeps its number when its first shots don't leave the tube") {
  tf::Salvos salvos;
  const bool salvo = true, single = false;
  CHECK(salvos.begins(salvo, 0, 1, 1000));
  salvos.refused();
  CHECK_FALSE(salvos.begins(salvo, 0, 2, 1000));  // the game still counts 0 fired
  salvos.refused();
  CHECK_FALSE(salvos.begins(salvo, 0, 4, 1000));
  CHECK_FALSE(salvos.begins(salvo, 1, 5, 1000));
  // One after it in the same second, whose first tube comes later.
  CHECK(salvos.begins(salvo, 0, 6, 1000));
  salvos.refused();
  // The tubes go in order, so an earlier one, or one a second later, is a new salvo.
  CHECK(salvos.begins(salvo, 0, 6, 1000));
  salvos.refused();
  CHECK(salvos.begins(salvo, 0, 7, 1001));
  salvos.refused();
  CHECK(salvos.begins(single, 0, 8, 1001));
  salvos.refused();
  CHECK(salvos.begins(salvo, 0, 9, 1001));
}

// -- a premature sets off its salvo -------------------------------------------

namespace {

// Torpedoes running side by side on a northerly course. A salvo's shots are ordered one
// after another; the game steps the torpedoes in that order.
struct SideBySide {
  struct Setup {
    const char* fault = "none";
    float x = 0;
    bool new_salvo = false;  // the first shot always starts one
    bool armed = true;
    bool launched = true;
    float speed_kn = 30;
  };
  tf::ShotTable table;
  std::vector<Setup> setups;
  std::vector<char> ids;  // stand for the torpedoes
  std::vector<int> explosions;
  std::vector<bool> gone;
  std::vector<std::vector<tf::TraceRow>> rows;
  std::vector<tf::Point> at;

  explicit SideBySide(const std::vector<Setup>& s, bool forced = true, std::uint32_t seed = 21,
                      const tf::Settings& settings = tf::kDefaultSettings,
                      const tf::Rates& rates = tf::Rates())
      : setups(s), ids(s.size()), explosions(s.size()), gone(s.size()), rows(s.size()), at(s.size()) {
    for (std::size_t i = 0; i < s.size(); ++i) {
      tf::Shot& shot = table.start(&ids[i], i == 0 || s[i].new_salvo);
      const tf::Forced f = *tf::parse_text_file(std::string("[Trace]\nFaultTrace=1\nForceFaults=") +
                                                s[i].fault).options.forced(1);
      shot.plan = tf::order_shot(settings, seed, shot.number,
                                 magnetic(TorpedoType::T2, {1940, 1, 1}), &f, rates);
      if (!forced) shot.plan.forced = false;  // the chain then rolls
      shot.plan.depth_error_m = 0;            // these keep the depth they are set to
    }
  }
  tf::Shot& shot(std::size_t i) { return *table.find(&ids[i]); }

  // One step for every torpedo that is under way. One that explodes is gone at once.
  void step(float run_m) {
    for (std::size_t i = 0; i < setups.size(); ++i) {
      if (gone[i] || !setups[i].launched) continue;
      tf::TorpedoState now;
      now.run_m = run_m;
      now.speed_kn = setups[i].speed_kn;
      now.depth_m = now.set_depth_m = 4;
      now.range_m = 5000;
      now.arming_m = 250;
      now.magnetic = true;
      now.armed = setups[i].armed && run_m > now.arming_m;
      now.at = at[i] = {setups[i].x, run_m};
      tf::Shot& s = shot(i);
      tf::StepResult r = tf::step(s.number, s.plan, s.run, now, 0.05f);
      for (const tf::TraceRow& row : tf::start_chain(s, table, [this](const void* t) {
             // The game's zero point has moved since the torpedoes' last steps.
             const tf::Point p = at[static_cast<const char*>(t) - ids.data()];
             return std::optional<tf::Point>({p.x + 5000, p.z - 3000});
           }))
        r.rows.push_back(row);
      rows[i].insert(rows[i].end(), r.rows.begin(), r.rows.end());
      if (written(r, tf::Field::ExplodeNow) != 1) continue;
      ++explosions[i];
      gone[i] = true;
      if (!keep_entries) table.drop(&ids[i]);
    }
  }
  bool keep_entries = false;
  // Launches them all; that shot's premature then comes at this run.
  SideBySide& premature_at(std::size_t i, float run_m) {
    if (!shot(i).run.launched) step(0);
    shot(i).run.check.expected.explodes_at_m = run_m;
    return *this;
  }
  // To beyond where any premature explodes.
  SideBySide& go() {
    if (!shot(0).run.launched) step(0);
    for (float run_m = 5; run_m < 3100; run_m += 5) step(run_m);
    return *this;
  }
};
using Exploded = std::vector<int>;
const char* const kFirst = "premature+chain_explosion";

}  // namespace

TEST_CASE("chain: a premature sets off both neighbours on one side, once each") {
  CHECK((SideBySide({{kFirst, 0}, {"none", 40}, {"none", 80}}).go().explosions == Exploded{1, 1, 1}));
  // Also when it is the last of the salvo, whose neighbours have had their step.
  CHECK((SideBySide({{"none", -80}, {"none", -40}, {kFirst, 0}}).go().explosions ==
         Exploded{1, 1, 1}));
}

TEST_CASE("chain: a neighbour explodes in its own next step, not in the premature's") {
  SideBySide s({{"none", 40}, {kFirst, 0}});
  float run_m = 0;
  while (!s.gone[1] && run_m < 3100) s.step(run_m += 5);
  CHECK((s.explosions == Exploded{0, 1}));
  s.step(run_m += 5);
  CHECK((s.explosions == Exploded{1, 1}));
}

TEST_CASE("chain: only within 100 m") {
  CHECK((SideBySide({{kFirst, 0}, {"none", 99}, {"none", -101}}).go().explosions ==
         Exploded{1, 1, 0}));
}

TEST_CASE("chain: not one that is unarmed, still in its tube, stopped, or of another salvo") {
  const SideBySide::Setup first = {kFirst, 0};
  SideBySide::Setup unarmed = {"none", 20}, in_tube = unarmed, stopped = unarmed, other = unarmed;
  unarmed.armed = false;
  in_tube.launched = false;
  stopped.speed_kn = 0;
  other.new_salvo = true;
  CHECK((SideBySide({first, unarmed, in_tube, stopped, {"none", 30}, other}).go().explosions ==
         Exploded{1, 0, 0, 0, 1, 0}));
}

TEST_CASE("chain: a torpedo that a chain set off starts none itself") {
  // The third is out of the first one's reach, but not of the second's.
  for (const char* second : {"none+chain_explosion", kFirst}) {
    SideBySide s({{kFirst, 0}, {second, 80}, {"none", 160}});
    s.premature_at(0, 300);
    if (second == kFirst) s.premature_at(1, 600);
    CHECK((s.go().explosions == Exploded{1, 1, 0}));
  }
}

TEST_CASE("chain: only a salvo's first premature starts one") {
  // The second is too far off to be set off, and explodes later on its own.
  SideBySide s({{kFirst, 0}, {kFirst, 300}, {"none", 340}});
  s.premature_at(0, 300).premature_at(1, 600).go();
  CHECK((s.explosions == Exploded{1, 1, 0}));
}

TEST_CASE("chain: a premature without chain_explosion forced sets off nothing, nor does another fault") {
  CHECK((SideBySide({{"premature", 0}, {"none", 20}}).go().explosions == Exploded{1, 0}));
  CHECK((SideBySide({{"dud+chain_explosion", 0}, {"none", 20}}).go().explosions == Exploded{0, 0}));
}

TEST_CASE("chain: a neighbour that loses its pistol before its next step doesn't explode") {
  SideBySide s({{"none", 40}, {kFirst, 0}});
  float run_m = 0;
  while (!s.gone[1] && run_m < 3100) s.step(run_m += 5);
  s.setups[0].armed = false;
  s.step(run_m += 5);
  CHECK((s.explosions == Exploded{0, 1}));
  CHECK(ok(tf::end_rows(1, s.shot(0).plan, s.shot(0).run, {}).back().detail));
}

TEST_CASE("chain: half the neighbours, each on its own roll, by rate, group and text file") {
  const auto pct = [](const tf::Settings& settings, const tf::Rates& rates) {
    int set_off = 0, both = 0;
    const int salvos = 1000;
    for (int seed = 1; seed <= salvos; ++seed) {
      SideBySide s({{"premature", 0}, {"none", 40}, {"none", -40}}, false,
                   static_cast<std::uint32_t>(seed), settings, rates);
      s.premature_at(0, 300);
      for (const float run_m : {299.0f, 301.0f, 302.0f}) s.step(run_m);
      REQUIRE(s.explosions[0] == 1);
      set_off += s.explosions[1] + s.explosions[2];
      both += s.explosions[1] && s.explosions[2];
    }
    return std::pair<double, double>(100.0 * set_off / (2 * salvos), 100.0 * both / salvos);
  };
  tf::Settings settings = tf::kDefaultSettings;
  tf::Rates rates;
  CHECK(pct(settings, rates).first == doctest::Approx(50).epsilon(0.08));
  CHECK(pct(settings, rates).second == doctest::Approx(25).epsilon(0.16));
  settings.multiplier = 0.5f;
  CHECK(pct(settings, rates).first == doctest::Approx(25).epsilon(0.16));
  settings.multiplier = 3;
  CHECK(pct(settings, rates).first == 100);
  settings.pistol = 0;
  CHECK(pct(settings, rates).first == 0);
  const tf::ParsedText p = tf::parse_text_file("[Rates]\nchain_explosion=0\n");
  CHECK(p.notes.empty());
  CHECK(pct(tf::kDefaultSettings, p.options.rates).first == 0);
}

TEST_CASE("chain: the trace gives each neighbour's distance and roll, and who set it off") {
  SideBySide::Setup unarmed = {"none", 60}, in_tube = unarmed;
  unarmed.armed = false;
  in_tube.launched = false;
  SideBySide s({{kFirst, 0}, {"none", 40}, {"none", 130}, unarmed, in_tube});
  s.keep_entries = true;
  s.go();
  std::vector<std::string> said;
  for (const tf::TraceRow& r : s.rows[0])
    if (r.name == std::string("chain_explosion"))
      said.push_back(std::string(r.kind) + "|" + r.chance_pct + "|" + r.rolled + "|" + r.happened +
                     "|" + r.detail);
  CHECK((said == std::vector<std::string>{"did||||shot 2, 40 m away: in reach",
                                          "did||||shot 3, 130 m away: too far",
                                          "did||||shot 4, 60 m away: not armed",
                                          "did||||shot 5: still in its tube"}));
  CHECK(line_of(s.rows[1], "chain_explosion")
            .find("\troll\tchain_explosion\t50.00\tforced\tyes\tshot 1 exploded 40 m away\n") !=
        std::string::npos);
  const tf::TraceRow result = tf::end_rows(2, s.shot(1).plan, s.shot(1).run, {}).back();
  CHECK(result.name == "chain_explosion");
  CHECK(ok(result.detail));
}

TEST_CASE("chain: a neighbour with a premature of its own to come counts as set off") {
  SideBySide s({{kFirst, 0}, {"premature", 40}});
  s.keep_entries = true;
  s.premature_at(0, 300).premature_at(1, 600);
  for (const float run_m : {299.0f, 301.0f}) s.step(run_m);
  const tf::TraceRow result = tf::end_rows(2, s.shot(1).plan, s.shot(1).run, {}).back();
  CHECK((s.explosions == Exploded{1, 1}));
  CHECK(result.name == "chain_explosion");
  CHECK(ok(result.detail));
}

// -- the block after a failure to launch -------------------------------------

namespace {

tf::ShotInputs ordered_at(tf::Date date, int hour, int minute, int second) {
  tf::ShotInputs in;
  in.date = date;
  in.time_of_day_s = hour * 3600 + minute * 60 + second;
  return in;
}

}  // namespace

TEST_CASE("a failure to launch blocks its torpedo for 2 to 5 minutes; no other shot blocks") {
  Spread seconds;
  for (int shot = 1; shot <= 2000; ++shot) seconds.add(forced_plan("launch_failure", shot).blocked_s);
  CHECK(seconds.covers(120, 300));
  CHECK(forced_plan("none", 1).blocked_s == 0);
  CHECK(forced_plan("dead_torpedo", 1).blocked_s == 0);
}

TEST_CASE("the block holds for its time and for its torpedo only") {
  const int torpedo[2] = {};
  tf::TubeBlocks blocks;
  CHECK(blocks.left_s(&torpedo[0], 5000) == 0);
  blocks.start(&torpedo[0], 5000, 180);
  CHECK(blocks.left_s(&torpedo[0], 5000) == 180);
  CHECK(blocks.left_s(&torpedo[0], 5179) == 1);
  CHECK(blocks.left_s(&torpedo[1], 5000) == 0);
  CHECK(blocks.left_s(&torpedo[0], 5180) == 0);
  blocks.start(&torpedo[0], 6000, 120);  // and it can fail again
  CHECK(blocks.left_s(&torpedo[0], 6100) == 20);
  CHECK(blocks.left_s(&torpedo[0], 6120) == 0);
}

TEST_CASE("several torpedoes can be blocked at once, each for its own time") {
  const int torpedo[2] = {};
  tf::TubeBlocks blocks;
  blocks.start(&torpedo[0], 1000, 120);
  blocks.start(&torpedo[1], 1060, 300);
  CHECK(blocks.left_s(&torpedo[0], 1100) == 20);
  CHECK(blocks.left_s(&torpedo[1], 1100) == 260);
  CHECK(blocks.left_s(&torpedo[0], 1200) == 0);
  CHECK(blocks.left_s(&torpedo[1], 1200) == 160);
}

TEST_CASE("a torpedo's block goes with it, and one from another game doesn't count") {
  const int torpedo = 0;
  tf::TubeBlocks blocks;
  blocks.start(&torpedo, 1000, 300);
  blocks.drop(&torpedo);  // the next torpedo can have the same address
  CHECK(blocks.left_s(&torpedo, 1001) == 0);
  blocks.start(&torpedo, 1000, 300);
  CHECK(blocks.left_s(&torpedo, 999) == 0);  // the clock went back: a save was loaded
}

TEST_CASE("the block follows the game's date and clock, across midnight, months and years") {
  const struct {
    tf::ShotInputs from, to;
    std::int64_t seconds;
  } spans[] = {
      {ordered_at({1942, 6, 15}, 13, 0, 0), ordered_at({1942, 6, 15}, 13, 2, 5), 125},
      {ordered_at({1942, 6, 15}, 23, 59, 0), ordered_at({1942, 6, 16}, 0, 1, 0), 120},
      {ordered_at({1942, 4, 30}, 23, 59, 59), ordered_at({1942, 5, 1}, 0, 0, 0), 1},
      {ordered_at({1939, 12, 31}, 23, 58, 0), ordered_at({1940, 1, 1}, 0, 1, 0), 180},
      {ordered_at({1940, 2, 28}, 23, 59, 0), ordered_at({1940, 3, 1}, 0, 0, 0), 86460},
      {ordered_at({1943, 2, 28}, 23, 59, 0), ordered_at({1943, 3, 1}, 0, 0, 0), 60},
  };
  for (const auto& s : spans) {
    CAPTURE(s.from.date.day);
    CHECK(tf::game_seconds(s.to) - tf::game_seconds(s.from) == s.seconds);
  }
  const int torpedo = 0;
  tf::TubeBlocks blocks;
  blocks.start(&torpedo, tf::game_seconds(ordered_at({1942, 6, 15}, 23, 58, 30)), 200);
  CHECK(blocks.left_s(&torpedo, tf::game_seconds(ordered_at({1942, 6, 16}, 0, 0, 0))) == 110);
  CHECK(blocks.left_s(&torpedo, tf::game_seconds(ordered_at({1942, 6, 16}, 0, 1, 50))) == 0);
}

TEST_CASE("after the block the torpedo gets a fresh roll") {
  // Shot 1 fails to launch; the next order is shot 2, with rolls of its own.
  tf::Settings s = tf::kDefaultSettings;
  const tf::ShotInputs in = shot_of(TorpedoType::T5);
  int failed = 0, again = 0;
  for (std::uint32_t seed = 1; seed <= 20000; ++seed) {
    if (order(s, seed, 1, in).launch != LaunchFault::LaunchFailure) continue;
    ++failed;
    again += order(s, seed, 2, in).launch == LaunchFault::LaunchFailure;
  }
  CHECK(100.0 * again / failed == doctest::Approx(5.2).epsilon(0.3));
}

// -- loaded games ------------------------------------------------------------

TEST_CASE("a torpedo nobody ordered came from a save if it is the player's or was never launched") {
  using tf::Owner;
  constexpr int kSingle = 0;
  CHECK(tf::is_loaded(kSingle, Owner::Player, 263));
  CHECK(tf::is_loaded(kSingle, Owner::Player, 0));
  CHECK(tf::is_loaded(kSingle, Owner::None, 0));  // saved between order and launch
  CHECK_FALSE(tf::is_loaded(kSingle, Owner::None, 0.5f));
}

TEST_CASE("another boat's torpedo is left alone, and so is every one outside single player") {
  using tf::Owner;
  for (const float run_m : {0.0f, 263.0f}) CHECK_FALSE(tf::is_loaded(0, Owner::Other, run_m));
  for (const int mode : {1, 2, 3, -1}) {
    CHECK_FALSE(tf::is_loaded(mode, Owner::Player, 263));
    CHECK_FALSE(tf::is_loaded(mode, Owner::None, 0));
  }
}

TEST_CASE("a loaded torpedo loses the game's own failures and nothing else, with a note") {
  tf::TorpedoState now = at(262.6f, 30, 4);
  const tf::StepResult r = tf::meet_loaded(TorpedoType::T2, now);
  REQUIRE(r.writes.size() == 2);
  CHECK(r.writes[0].field == tf::Field::FailsBelowDeg);
  CHECK(r.writes[0].value == 0);
  CHECK(r.writes[1].field == tf::Field::StockWaveSensitivity);
  CHECK(r.writes[1].value == 0);
  REQUIRE(r.rows.size() == 1);
  CHECK(tf::table_line(r.rows[0]) ==
        "0\t0.00\tnote\tloaded_torpedo\t\t\t\tT II from a save, run 262.6 m, depth 4.0 m, 30.0 kn: "
        "the game's own failures are off, no new roll\n");
  CHECK(tf::report_note(r.rows[0]) ==
        "--- loaded_torpedo: T II from a save, run 262.6 m, depth 4.0 m, 30.0 kn: the game's own "
        "failures are off, no new roll\n\n");
}

TEST_CASE("a loaded torpedo is new once, takes no shot number, and is forgotten when it is gone") {
  const int torpedoes[2] = {};
  tf::ShotTable table;
  CHECK(table.new_loaded(&torpedoes[0]));
  CHECK_FALSE(table.new_loaded(&torpedoes[0]));
  CHECK(table.new_loaded(&torpedoes[1]));
  CHECK(table.find(&torpedoes[0]) == nullptr);
  table.drop(&torpedoes[0]);
  CHECK(table.new_loaded(&torpedoes[0]));  // another torpedo at the same address
  CHECK_FALSE(table.new_loaded(&torpedoes[1]));
  // One that is ordered is a shot like any other, whatever was at its address.
  CHECK(table.start(&torpedoes[1], true).number == 1);
  table.drop(&torpedoes[1]);
  CHECK(table.new_loaded(&torpedoes[1]));
}

TEST_CASE("a loaded homing torpedo gets no fault, and the game goes on steering it") {
  const int torpedoes[2] = {};
  tf::ShotTable table;
  // An ordered one whose steering a fault has taken over doesn't affect it.
  table.start(&torpedoes[0], true).run.game_steers = false;
  CHECK_FALSE(table.game_steers(&torpedoes[0]));
  REQUIRE(table.new_loaded(&torpedoes[1]));
  for (const TorpedoType type : {TorpedoType::T4, TorpedoType::T5, TorpedoType::T11}) {
    // Past 400 m, where a homing failure would begin.
    const tf::StepResult r = tf::meet_loaded(type, at(1000, 24, 4));
    REQUIRE(r.writes.size() == 2);
    CHECK(r.writes[0].field == tf::Field::FailsBelowDeg);
    CHECK(r.writes[1].field == tf::Field::StockWaveSensitivity);
    CHECK(table.game_steers(&torpedoes[1]));
  }
  CHECK(table.find(&torpedoes[1]) == nullptr);
  // The same address without its entry is the game's again.
  table.drop(&torpedoes[0]);
  CHECK(table.game_steers(&torpedoes[0]));
}

// -- the text file -----------------------------------------------------------

TEST_CASE("no text file: no trace, a random seed, nothing forced") {
  const tf::ParsedText p = tf::parse_text_file("");
  CHECK_FALSE(p.options.trace);
  CHECK(p.options.seed == 0);
  CHECK(p.options.forced(1) == nullptr);
  CHECK(p.notes.empty());
}

TEST_CASE("the trace section's three keys") {
  const tf::ParsedText p = tf::parse_text_file(
      "\xEF\xBB\xBF; for testers\r\n[Trace]\r\nFaultTrace = 1\r\nSeed=4294967295 ; fixed\r\n"
      "ForceFaults=dead_torpedo, none\r\n");
  CHECK(p.notes.empty());
  CHECK(p.options.trace);
  CHECK(p.options.seed == 4294967295u);
  REQUIRE(p.options.forced(1) != nullptr);
  CHECK(p.options.forced(1)->launch == LaunchFault::DeadTorpedo);
  CHECK(p.options.forced(2)->launch == LaunchFault::None);
  CHECK(p.options.forced(9)->launch == LaunchFault::None);  // the last one repeats
}

TEST_CASE("faults are forced only while the trace is on") {
  const tf::ParsedText p = tf::parse_text_file("[trace]\nForceFaults=dead_torpedo\n");
  CHECK(p.options.forced(1) == nullptr);
  CHECK(p.notes.size() == 1);
}

TEST_CASE("bad values and unknown keys keep the built-in value and are noted") {
  const char* const lines[] = {"FaultTrace=2", "FaultTrace=yes", "FaultTrace=", "Seed=-1",
                               "Seed=1.5",     "Seed=1,5",       "Seed=4294967296", "Sede=1",
                               "nonsense"};
  for (const char* line : lines) {
    CAPTURE(line);
    const tf::ParsedText p = tf::parse_text_file(std::string("[Trace]\n") + line);
    CHECK_FALSE(p.options.trace);
    CHECK(p.options.seed == 0);
    CHECK(p.notes.size() == 1);
  }
  CHECK(tf::parse_text_file("Seed=1\n").options.seed == 0);  // outside its section
}

TEST_CASE("an unknown forced fault gives that shot none, and is noted") {
  const tf::ParsedText p =
      tf::parse_text_file("[Trace]\nFaultTrace=1\nForceFaults=dudd,dead_torpedo\n");
  CHECK(p.notes.size() == 1);
  CHECK(p.options.forced(1)->launch == LaunchFault::None);
  CHECK(p.options.forced(2)->launch == LaunchFault::DeadTorpedo);
}

TEST_CASE("'+' joins a launch fault with a dud; two launch faults can't be joined") {
  const tf::ParsedText p = tf::parse_text_file(
      "[Trace]\nFaultTrace=1\n"
      "ForceFaults=dud, dead_torpedo + dud, dead_torpedo+dead_torpedo, dud+nonsense\n");
  CHECK(p.notes.size() == 2);
  CHECK(p.options.forced(1)->launch == LaunchFault::None);
  CHECK(p.options.forced(1)->dud);
  CHECK(p.options.forced(2)->launch == LaunchFault::DeadTorpedo);
  CHECK(p.options.forced(2)->dud);
  for (const int bad : {3, 4}) {
    CHECK(p.options.forced(bad)->launch == LaunchFault::None);
    CHECK_FALSE(p.options.forced(bad)->dud);
  }
}

// -- the rates section -------------------------------------------------------

namespace {

// The chance of a dead torpedo, with this one line in [Rates].
double dead_pct_with(const std::string& line, TorpedoType type, tf::Date date) {
  const tf::ParsedText p = tf::parse_text_file("[Rates]\n" + line + "\n");
  CHECK(p.notes.empty());
  tf::ShotInputs in = shot_of(type);
  in.date = date;
  return dead_chance(tf::order_shot(tf::kDefaultSettings, 1, 1, in, nullptr, p.options.rates));
}

const tf::Date kEarly = {1940, 5, 31}, kMiddle = {1940, 6, 1}, kLate = {1942, 2, 1};

}  // namespace

TEST_CASE("each dead torpedo key changes its own chance and no other") {
  const struct {
    const char* key;
    double early_t1, middle_t3, late_t2, t7, t5, t11, t4;
  } expected[] = {
      {"dead_torpedo_early", 12.5, 2, 0.75, 0.75, 0.9, 0.9, 0.9},
      {"dead_torpedo_middle", 3, 12.5, 0.75, 0.75, 0.9, 0.9, 0.9},
      {"dead_torpedo_late", 3, 2, 12.5, 12.5, 0.9, 0.9, 0.9},
      {"dead_torpedo_homing", 3, 2, 0.75, 0.75, 12.5, 12.5, 0.9},
      {"Dead_Torpedo_T4", 3, 2, 0.75, 0.75, 0.9, 0.9, 12.5},
  };
  for (const auto& e : expected) {
    CAPTURE(e.key);
    const std::string line = std::string(e.key) + " = 12.5";
    CHECK(dead_pct_with(line, TorpedoType::T1, kEarly) == e.early_t1);
    CHECK(dead_pct_with(line, TorpedoType::T3, kMiddle) == e.middle_t3);
    CHECK(dead_pct_with(line, TorpedoType::T2, kLate) == e.late_t2);
    CHECK(dead_pct_with(line, TorpedoType::T7, kEarly) == e.t7);  // always the late rate
    CHECK(dead_pct_with(line, TorpedoType::T5, kLate) == e.t5);
    CHECK(dead_pct_with(line, TorpedoType::T11, kLate) == e.t11);
    CHECK(dead_pct_with(line, TorpedoType::T4, kLate) == e.t4);
  }
}

TEST_CASE("the keys of the course faults and the erratic run") {
  const tf::ParsedText p = tf::parse_text_file(
      "[Rates]\ncircular_run_early=11\ncircular_run_late=12\nturns_back_early=13\n"
      "turns_back_late=14\nveers_off_early=15\nveers_off_late=16\nerratic_run_early_g7a=17\n"
      "erratic_run_early_g7e=18\nerratic_run_late=19\n"
      "circular_run_middle=20\nturns_back_middle=21\nveers_off_middle=22\nerratic_run_middle=23\n"
      "stops_early_t7=0\n");  // or the T VII's chances would pass 100% and shrink
  CHECK(p.notes.empty());
  const struct {
    TorpedoType type;
    tf::Date date;
    double circular, turns_back, veers_off, erratic;
  } expected[] = {{TorpedoType::T1, kEarly, 11, 13, 15, 17},
                  {TorpedoType::T2, kEarly, 11, 13, 15, 18},
                  {TorpedoType::T1, kMiddle, 20, 21, 22, 23},
                  {TorpedoType::T1, kLate, 12, 14, 16, 19},
                  {TorpedoType::T7, kEarly, 12, 14, 16, 19}};
  for (const auto& e : expected) {
    CAPTURE(tf::type_name(e.type));
    tf::ShotInputs in = shot_of(e.type);
    in.date = e.date;
    const tf::Plan plan =
        tf::order_shot(tf::kDefaultSettings, 1, 1, in, nullptr, p.options.rates);
    CHECK(chance_of(plan, LaunchFault::CircularRun) == e.circular);
    CHECK(chance_of(plan, LaunchFault::TurnsBack) == e.turns_back);
    CHECK(chance_of(plan, LaunchFault::VeersOff) == e.veers_off);
    CHECK(chance_of(plan, LaunchFault::ErraticRun) == e.erratic);
  }
}

TEST_CASE("the keys of the homing failure") {
  const tf::ParsedText p =
      tf::parse_text_file("[Rates]\nhoming_failure_homing=11\nhoming_failure_t4=12\n");
  CHECK(p.notes.empty());
  for (const auto& [type, pct] : {std::pair{TorpedoType::T4, 12.0}, {TorpedoType::T5, 11.0},
                                  {TorpedoType::T11, 11.0}, {TorpedoType::T2, -1.0}}) {
    CAPTURE(tf::type_name(type));
    CHECK(chance_of(tf::order_shot(tf::kDefaultSettings, 1, 1, shot_of(type), nullptr,
                                   p.options.rates),
                    LaunchFault::HomingFailure) == pct);
  }
}

TEST_CASE("the keys of a failure to launch and of stopping early") {
  const tf::ParsedText p = tf::parse_text_file(
      "[Rates]\nlaunch_failure_early=11\nlaunch_failure_late=12\nlaunch_failure_homing=13\n"
      "launch_failure_t4=14\nstops_early_t7=15\nlaunch_failure_middle=16\n");
  CHECK(p.notes.empty());
  const struct {
    TorpedoType type;
    tf::Date date;
    double launch_failure, stops_early;
  } expected[] = {{TorpedoType::T1, kEarly, 11, -1}, {TorpedoType::T2, kLate, 12, -1},
                  {TorpedoType::T2, kMiddle, 16, -1},
                  {TorpedoType::T7, kEarly, 12, 15}, {TorpedoType::T5, kLate, 13, -1},
                  {TorpedoType::T11, kLate, 13, -1}, {TorpedoType::T4, kLate, 14, -1}};
  for (const auto& e : expected) {
    CAPTURE(tf::type_name(e.type));
    tf::ShotInputs in = shot_of(e.type);
    in.date = e.date;
    const tf::Plan plan =
        tf::order_shot(tf::kDefaultSettings, 1, 1, in, nullptr, p.options.rates);
    CHECK(chance_of(plan, LaunchFault::LaunchFailure) == e.launch_failure);
    CHECK(chance_of(plan, LaunchFault::StopsEarly) == e.stops_early);
  }
}

TEST_CASE("the surface runner and too deep keys each change their own chance") {
  const std::string keys[] = {"surface_runner_early",  "surface_runner_middle",
                              "surface_runner_late",   "surface_runner_homing",
                              "surface_runner_t4",     "too_deep_middle",
                              "too_deep_late"};
  const struct {
    const char* key;
    LaunchFault fault;
    TorpedoType type;
    tf::Date date;
    float latitude_deg;
  } shots[] = {
      {"surface_runner_early", LaunchFault::SurfaceRunner, TorpedoType::T1, {1939, 10, 1}, 60},
      {"surface_runner_middle", LaunchFault::SurfaceRunner, TorpedoType::T2, {1941, 7, 1}, 60},
      {"surface_runner_late", LaunchFault::SurfaceRunner, TorpedoType::T2, {1942, 7, 1}, 60},
      {"surface_runner_late", LaunchFault::SurfaceRunner, TorpedoType::T7, {1940, 1, 1}, 60},
      {"surface_runner_homing", LaunchFault::SurfaceRunner, TorpedoType::T5, {1944, 1, 1}, 60},
      {"surface_runner_homing", LaunchFault::SurfaceRunner, TorpedoType::T11, {1944, 1, 1}, 60},
      {"surface_runner_t4", LaunchFault::SurfaceRunner, TorpedoType::T4, {1943, 1, 1}, 60},
      {"too_deep_middle", LaunchFault::TooDeep, TorpedoType::T2, {1942, 1, 31}, 60},
      {"too_deep_late", LaunchFault::TooDeep, TorpedoType::T2, {1942, 2, 1}, 60},
  };
  for (const std::string& key : keys) {
    const tf::ParsedText p = tf::parse_text_file("[Rates]\n" + key + "=2.5\n");
    CHECK(p.notes.empty());
    for (const auto& s : shots) {
      CAPTURE(key);
      CAPTURE(s.key);
      tf::ShotInputs in = shot_of(s.type);
      in.date = s.date;
      in.latitude_deg = s.latitude_deg;
      in.set_depth_m = 5;
      const double pct = chance_of(
          tf::order_shot(tf::kDefaultSettings, 1, 1, in, nullptr, p.options.rates), s.fault);
      CHECK((pct == 2.5) == (key == s.key));
    }
  }
}

TEST_CASE("the dud keys, one per band; the rates need no trace") {
  const tf::ParsedText p = tf::parse_text_file(
      "[Rates]\ndud_early_below_10=90\ndud_early_10_21=80\ndud_early_21_50=70\n"
      "dud_early_above_50=60\ndud_late_below_6=50\ndud_late_6_10=40\ndud_late_above_10=30\n"
      "dud_middle_below_6=45\ndud_middle_6_10=35\ndud_middle_above_10=25\n");
  CHECK(p.notes.empty());
  CHECK_FALSE(p.options.trace);
  tf::ShotInputs in = shot_of(TorpedoType::T2);
  const auto bands = [&](tf::Date date) {
    in.date = date;
    std::vector<double> pct;
    for (const tf::DudChance& c :
         tf::order_shot(tf::kDefaultSettings, 1, 1, in, nullptr, p.options.rates).dud_chances)
      pct.push_back(c.pct);
    return pct;
  };
  CHECK(bands(kEarly) == std::vector<double>{90, 80, 70, 60});
  CHECK(bands(kMiddle) == std::vector<double>{45, 35, 25});
  CHECK(bands(kLate) == std::vector<double>{50, 40, 30});
}

TEST_CASE("the keys of the magnetic pistol") {
  const tf::ParsedText p = tf::parse_text_file(
      "[Rates]\npremature_early=11\npremature_late_g7a=12\npremature_late_g7e=13\n"
      "premature_late_g7e_rough=14\npremature_homing=15\nno_keel_explosion_early=16\n"
      "no_keel_explosion_late=17\n");
  CHECK(p.notes.empty());
  const struct {
    TorpedoType type;
    tf::Date date;
    float wind_ms;
    double premature, keel;
  } expected[] = {{TorpedoType::T1, {1940, 1, 1}, 0, 11, 16},
                  {TorpedoType::T2, {1940, 1, 1}, 15, 11, 16},
                  {TorpedoType::T1, {1943, 9, 1}, 15, 12, 17},
                  {TorpedoType::T3, {1943, 1, 1}, 0, 13, 17},
                  {TorpedoType::T3, {1943, 1, 1}, 15, 14, 17},
                  {TorpedoType::T5, {1943, 10, 1}, 0, 15, 0}};
  for (const auto& e : expected) {
    CAPTURE(tf::type_name(e.type));
    CAPTURE(e.premature);
    const tf::Plan plan =
        tf::order_shot(tf::kDefaultSettings, 1, 1, magnetic(e.type, e.date, 30, e.wind_ms),
                       nullptr, p.options.rates);
    CHECK(chance_of(plan, LaunchFault::Premature) == e.premature);
    CHECK(plan.keel_pct.value_or(0) == e.keel);
  }
}

TEST_CASE("the end of run keys each change their own chance") {
  const tf::ParsedText p = tf::parse_text_file(
      "[Rates]\nend_of_run_homing=11\nend_of_run_magnetic=12\nend_of_run_impact=13\n");
  CHECK(p.notes.empty());
  const auto pct = [&](TorpedoType type, bool set_to_magnetic) {
    const Torpedo t = ran_out(tf::order_shot(tf::kDefaultSettings, 1, 1,
                                             magnetic(type, {1940, 1, 1}), nullptr,
                                             p.options.rates), set_to_magnetic);
    return row_of(t.rows, "roll", "end_of_run").chance_pct;
  };
  CHECK(pct(TorpedoType::T5, true) == "11.00");
  CHECK(pct(TorpedoType::T2, true) == "12.00");
  CHECK(pct(TorpedoType::T2, false) == "13.00");
}

TEST_CASE("the wake explosion's key") {
  const tf::ParsedText p = tf::parse_text_file("[Rates]\nwake_explosion=35\n");
  CHECK(p.notes.empty());
  Wake w;
  w.plan = tf::order_shot(tf::kDefaultSettings, 1, 1, shot_of(TorpedoType::T5), nullptr,
                          p.options.rates);
  w.plan.launch = LaunchFault::None;
  CHECK(row_of(w.go(15).rows, "roll", "wake_explosion").chance_pct == "35.00");
}

TEST_CASE("a dud chance can't rise with the angle: it is held to the one before") {
  const tf::ParsedText p = tf::parse_text_file("[Rates]\ndud_late_6_10=10\ndud_late_above_10=80\n");
  const tf::Plan plan = tf::order_shot(tf::kDefaultSettings, 1, 1, shot_of(TorpedoType::T2),
                                       nullptr, p.options.rates);
  REQUIRE(plan.dud_chances.size() == 3);
  CHECK(plan.dud_chances[2].pct == 10);
  REQUIRE(p.notes.size() == 1);
  CHECK(p.notes[0].find("dud_late_above_10") != std::string::npos);
  const tf::ParsedText middle = tf::parse_text_file("[Rates]\ndud_middle_above_10=80\n");
  REQUIRE(middle.notes.size() == 1);
  CHECK(middle.notes[0].find("dud_middle_above_10") != std::string::npos);
}

TEST_CASE("a bad rate or an unknown key keeps the built-in value and is noted") {
  for (const char* line : {"dead_torpedo_late=101", "dead_torpedo_late=-1", "dead_torpedo_late=5,5",
                           "dead_torpedo_late=5%", "dead_torpedo_late=", "dead_torpedo_late=nan",
                           "dead_torpedo_late=1e999", "dead_torpedo=5"}) {
    CAPTURE(line);
    const tf::ParsedText p = tf::parse_text_file(std::string("[Rates]\n") + line);
    CHECK(p.notes.size() == 1);
    CHECK(tf::changed_rates(p.options.rates).empty());
  }
  CHECK(tf::changed_rates(tf::parse_text_file("[Trace]\ndead_torpedo_late=5\n").options.rates)
            .empty());  // in the wrong section
}

TEST_CASE("numbers use a point on a comma-decimal Windows") {
  const std::string before = std::setlocale(LC_ALL, nullptr);
  REQUIRE(std::setlocale(LC_ALL, "de-DE") != nullptr);
  const tf::ParsedText p = tf::parse_text_file("[Rates]\ndead_torpedo_late=12.5\n");
  const tf::ParsedText comma = tf::parse_text_file("[Rates]\ndead_torpedo_late=12,5\n");
  const std::string written = tf::changed_rates(p.options.rates);
  std::setlocale(LC_ALL, before.c_str());
  CHECK(p.notes.empty());
  CHECK(written == "dead_torpedo_late=12.5");
  CHECK(comma.notes.size() == 1);
}

TEST_CASE("every rate's key can be given, and the changed ones are listed") {
  std::string all = "[Rates]\n", expected;
  for (const tf::RateKey& k : tf::kRateKeys) {
    all += std::string(k.key) + "=42.25\n";
    expected += (expected.empty() ? "" : " ") + std::string(k.key) + "=42.25";
  }
  const tf::ParsedText p = tf::parse_text_file(all);
  CHECK(p.notes.empty());
  CHECK(tf::changed_rates(p.options.rates) == expected);
}

// -- the table ---------------------------------------------------------------

TEST_CASE("the table has the spec's columns, and each row fills them") {
  CHECK(tf::table_header() == "shot\tt_s\tkind\tname\tchance_pct\trolled\thappened\tdetail\n");
  tf::ShotInputs in = shot_of(TorpedoType::T2);
  in.tube = 3;
  in.set_depth_m = 4.5f;
  in.speed_kn = 30;
  in.magnetic = true;
  in.wind_ms = 12;
  in.latitude_deg = 58.3f;
  const tf::Plan plan = order(tf::kDefaultSettings, 1, 2, in);
  const std::vector<tf::TraceRow> rows = tf::order_rows(2, 1, in, plan);
  CHECK(tf::table_line(rows[0]) ==
        "2\t0.00\tinput\torder\t\t\t\ttype=T II tube=3 salvo=1 set_m=4.5 date=1942-06-15 "
        "dud_torpedoes=on pistol=magnetic speed_kn=30 wind_ms=12.0 lat=58.3\n");
  CHECK(line_of(rows, "dead_torpedo") == "2\t0.00\tlaunch\tdead_torpedo\t0.75\t" +
                                       tf::text("%.2f", plan.rolled) + "\t" +
                                       (plan.launch == LaunchFault::DeadTorpedo ? "yes" : "no") + "\t\n");
}

TEST_CASE("a forced fault reads 'forced', and with the game's option off there is only a note") {
  tf::ShotInputs in = shot_of(TorpedoType::T2);
  const tf::Forced dead = {LaunchFault::DeadTorpedo, false};
  const tf::Plan forced = tf::order_shot(tf::kDefaultSettings, 1, 1, in, &dead);
  CHECK(line_of(tf::order_rows(1, 1, in, forced), "dead_torpedo") ==
        "1\t0.00\tlaunch\tdead_torpedo\t0.75\tforced\tyes\t\n");
  in.dud_torpedoes_on = false;
  const std::vector<tf::TraceRow> off =
      tf::order_rows(1, 1, in, tf::order_shot(tf::kDefaultSettings, 1, 1, in, &dead));
  REQUIRE(off.size() == 2);
  CHECK(std::string(off[1].kind) == "note");
}

TEST_CASE("the result says how the torpedo ended") {
  tf::Plan dead;
  dead.launch = LaunchFault::DeadTorpedo;
  tf::RunState run;
  CHECK(result_of(dead, run).detail == "never launched [check: ok]");
  tf::step(1, dead, run, at(0, 30, 1), 0.05f);
  tf::step(1, dead, run, at(0.3f, 0, 1), 0.05f);  // stopped, but still coasting
  tf::step(1, dead, run, at(17, 0, 300), 0.05f);
  const tf::TraceRow r = result_of(dead, run);
  CHECK(std::string(r.kind) == "result");
  CHECK(r.name == "dead_torpedo");
  CHECK(r.detail == "sank: run 17.0 m, depth 300.0 m, 0.0 kn [check: ok]");
}

TEST_CASE("a tab or line break in a field can't break the table") {
  tf::TraceRow r;
  r.kind = "note";
  r.detail = "a\tb\nc";
  CHECK(tf::table_line(r) == "0\t0.00\tnote\t\t\t\t\ta b c\n");
}

// -- the report --------------------------------------------------------------

namespace {

// The shot in the PRD's sample, as far as its faults exist: a dead torpedo.
tf::Shot sample_shot() {
  tf::Shot s;
  s.number = 4;
  s.salvo = 3;
  s.in = shot_of(TorpedoType::T1);
  s.in.tube = 3;
  s.in.set_depth_m = 3.5f;
  s.in.speed_kn = 44;
  s.in.date = {1939, 12, 9};
  s.in.wind_ms = 12;
  s.in.latitude_deg = 58.3f;
  s.plan = order(tf::kDefaultSettings, 1, 4, s.in);
  // Only this fault, so that the block doesn't change with the ones added later.
  s.plan.chances = {{LaunchFault::DeadTorpedo, 3}};
  s.plan.standing.clear();
  s.plan.depth_error_m = 0;
  s.plan.rolled = 1.12;
  s.plan.launch = LaunchFault::DeadTorpedo;
  s.plan.dud_rolled = 28.9;
  s.plan.fails_below_deg = 50;
  s.plan.keel_rolled = 6.5;
  s.plan.no_keel_explosion = true;
  return s;
}

void finish(tf::Shot& s, const std::vector<tf::TraceRow>& rows) {
  s.events.insert(s.events.end(), rows.begin(), rows.end());
}

}  // namespace

TEST_CASE("the report's block for a shot") {
  tf::Shot s = sample_shot();
  s.plan.chances = {{LaunchFault::DeadTorpedo, 3, false, "raised for the test"},
                    {LaunchFault::CircularRun, 1.5}};
  s.plan.standing.push_back({"depth_error", false, "+2.1 m (range 0 to +2.7)"});
  s.plan.standing.push_back({"pattern_drift", true, ""});
  s.ordered = tf::order_rows(s.number, s.salvo, s.in, s.plan);
  tf::TorpedoState t = at(0, 44, 1);
  t.set_depth_m = 3.5f;
  finish(s, tf::step(4, s.plan, s.run, t, 14.0f).rows);
  t = at(0.4f, 0, 1);
  finish(s, tf::step(4, s.plan, s.run, t, 57.3f).rows);
  finish(s, tf::end_rows(4, s.plan, s.run, tf::Ending()));
  CHECK(tf::report_block(s, tf::kDefaultSettings) ==
        "=== SHOT 4  T I, tube 3, salvo 3, 1939-12-09 ====================\n"
        "  Inputs    impact pistol, set 3.5 m, 44 kn, wind 12.0 m/s, 58.3 N, multiplier 1.0\n"
        "            dead_torpedo: raised for the test\n"
        "  Standing  depth_error +2.1 m (range 0 to +2.7)\n"
        "            pattern_drift off\n"
        "  Launch    rolled 1.12, faults cover 0 to 4.50 -> dead_torpedo\n"
        "            dead_torpedo       3.00%    0.00 -  3.00   <<<\n"
        "            circular_run       1.50%    3.00 -  4.50\n"
        "  Rolls     dud: rolled 28.90 -> fails if it hits below 50 degrees "
        "(below 10: 100.00%, 21: 75.00%, 50: 33.00%, 90: 10.00%)\n"
        "            no_keel_explosion: rolled 6.50 -> won't explode under a ship (10.00%)\n"
        "     0.0 s  launched: run 0.0 m, depth 1.0 m, 44.0 kn\n"
        "     0.0 s  dead_torpedo: range set to 0 m\n"
        "    14.0 s  stopped: run 0.4 m, depth 1.0 m, 0.0 kn\n"
        "  RESULT    dead torpedo: sank: run 0.4 m, depth 1.0 m, 0.0 kn [check: ok]\n"
        "\n");
}

TEST_CASE("the report: a switched-off group reads off, and a type's impossible faults are left out") {
  tf::Settings s = tf::kDefaultSettings;
  s.propulsion = s.pistol = 0;
  tf::Shot shot;
  shot.in = shot_of(TorpedoType::T1);
  shot.plan = order(s, 1, 1, shot.in);
  shot.ordered = tf::order_rows(1, 1, shot.in, shot.plan);
  std::string block = tf::report_block(shot, s);
  CHECK(block.find("dead_torpedo         off\n") != std::string::npos);
  CHECK(block.find("dud: off, never fails\n") != std::string::npos);
  CHECK(block.find("no_keel_explosion: off, works\n") != std::string::npos);
  CHECK(line_of(shot.ordered, "dead_torpedo").find("launch\tdead_torpedo\toff\t") != std::string::npos);
  CHECK(line_of(shot.ordered, "dud").find("roll\tdud\toff\t") != std::string::npos);

  shot.in = shot_of(TorpedoType::T5);
  shot.plan = order(s, 1, 1, shot.in);
  shot.ordered = tf::order_rows(1, 1, shot.in, shot.plan);
  CHECK(tf::report_block(shot, s).find("dud") == std::string::npos);
}

TEST_CASE("the report: a roll made on the way shows its chance and outcome") {
  tf::Shot s = sample_shot();
  tf::TraceRow r;
  r.t_s = 71.3;
  r.kind = "roll";
  r.name = "wake_explosion";
  r.chance_pct = "20.00";
  r.rolled = "8.90";
  r.happened = "yes";
  r.detail = "in a ship's wake";
  s.events = {r};
  CHECK(tf::report_block(s, tf::kDefaultSettings)
            .find("    71.3 s  wake_explosion: chance 20.00%, rolled 8.90 -> YES   "
                  "(in a ship's wake)\n") != std::string::npos);
}

TEST_CASE("report and table give the same result, a mismatch included") {
  tf::Shot s = sample_shot();
  s.plan.launch = LaunchFault::None;
  s.run.launched = true;
  s.run.last = armed(467);
  tf::Ending early;
  early.nearest_ship_m = 300;
  finish(s, tf::end_rows(4, s.plan, s.run, early));
  const std::string detail = s.events.back().detail;
  CHECK(detail == "exploded: run 467.0 m, depth 4.0 m, 30.0 kn "
                  "[check: MISMATCH: exploded early with no ship near, which wasn't planned]");
  CHECK(tf::table_line(s.events.back()) == "4\t0.00\tresult\tnone\t\t\t\t" + detail + "\n");
  CHECK(tf::report_block(s, tf::kDefaultSettings).find("  RESULT    no fault: " + detail + "\n") !=
        std::string::npos);
}

TEST_CASE("a shot the game refuses ends there") {
  CHECK(tf::table_line(tf::refused_row(2, 9)) ==
        "2\t0.00\tresult\tnone\t\t\t\trefused by the game, answer 9 [check: ok]\n");
}

TEST_CASE("a failure to launch: the shot ends there, and an order during the block is only a note") {
  CHECK(tf::table_line(tf::launch_failure_row(2, 183.4f)) ==
        "2\t0.00\tresult\tlaunch_failure\t\t\t\trefused, and this torpedo can't be fired for 183 s "
        "of game time [check: ok]\n");
  CHECK(tf::table_line(tf::blocked_row(3, 95)) ==
        "0\t0.00\tnote\tblocked\t\t\t\ttube 3: order refused, this torpedo can't be fired for "
        "another 95 s of game time\n");
}

TEST_CASE("an order outside single player gets one note, which says why") {
  CHECK(tf::table_line(tf::other_mode_row(1)) ==
        "0\t0.00\tnote\tgame_mode\t\t\t\torder left alone: multiplayer\n");
  CHECK(tf::other_mode_row(2).detail == "order left alone: replay");
  CHECK(tf::other_mode_row(3).detail == "order left alone: loading a save");
  CHECK(tf::other_mode_row(-1).detail == "order left alone: unknown game mode, -1");
  CHECK(tf::report_note(tf::other_mode_row(1)) ==
        "--- game_mode: order left alone: multiplayer\n\n");
}

TEST_CASE("both files begin with the version, every setting, the text file's and the seed") {
  tf::Session s;
  s.version = "1.16";
  s.started = "1942-06-15 13:00:00";
  s.settings = tf::kDefaultSettings;
  s.seed = 539;
  CHECK(tf::report_header(s) ==
        "Fault Trace, 1942-06-15 13:00:00\n"
        "  version       APE 1.16\n"
        "  settings      multiplier=1.00 course=1 depth=1 pistol=1 pattern=1 propulsion=1\n"
        "  rates         built in\n"
        "  force_faults  no\n"
        "  seed          539\n"
        "\n");
  s.options = tf::parse_text_file("[Trace]\nFaultTrace=1\nForceFaults=dud, none\n[Rates]\n"
                                  "dead_torpedo_late=5.5\n").options;
  const std::vector<tf::TraceRow> rows = tf::session_rows(s);
  REQUIRE(rows.size() == 5);
  CHECK(tf::table_line(rows[2]) == "0\t0.00\tnote\trates\t\t\t\tdead_torpedo_late=5.5\n");
  CHECK(rows[3].detail == "dud, none");
}
