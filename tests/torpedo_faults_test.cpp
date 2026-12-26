// Torpedo faults' rules, under vendored doctest (.scratch/torpedo-faults/PRD.md,
// seam 1). The main() lives in depth_stress_test.cpp.

#include "doctest.h"

#include <clocale>
#include <cstdint>
#include <limits>
#include <string>
#include <vector>

#include "mods/torpedo_faults/launch_faults/launch_fault.hpp"
#include "mods/torpedo_faults/rates.hpp"
#include "mods/torpedo_faults/report.hpp"
#include "mods/torpedo_faults/rules.hpp"
#include "mods/torpedo_faults/settings.hpp"
#include "mods/torpedo_faults/shot_table.hpp"
#include "mods/torpedo_faults/text_file.hpp"
#include "mods/torpedo_faults/trace.hpp"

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
      {TorpedoType::T1, 3},      {TorpedoType::Fat1, 3},  {TorpedoType::Lut1, 3},
      {TorpedoType::T2, 3},      {TorpedoType::T3, 3},    {TorpedoType::Fat2, 3},
      {TorpedoType::Lut2, 3},    {TorpedoType::T7, 3},    {TorpedoType::T4, 0.9},
      {TorpedoType::T5, 0.9},    {TorpedoType::T11, 0.9},
  };
  for (const auto& e : expected) {
    CAPTURE(static_cast<int>(e.type));
    const tf::Plan plan = order(tf::kDefaultSettings, 1, 1, shot_of(e.type));
    REQUIRE(plan.chances.size() == 1);
    CHECK(plan.chances[0].fault == LaunchFault::DeadTorpedo);
    CHECK(plan.chances[0].pct == doctest::Approx(e.pct));
  }
  for (const auto& e : {expected[0], expected[9]}) {
    CAPTURE(static_cast<int>(e.type));
    CHECK(dead_pct(tf::kDefaultSettings, shot_of(e.type)) == doctest::Approx(e.pct).epsilon(0.06));
  }
}

TEST_CASE("the player's rate and the propulsion group apply to a dead torpedo") {
  tf::Settings s = tf::kDefaultSettings;
  s.multiplier = 3.0f;
  CHECK(order(s, 1, 1, shot_of(TorpedoType::T2)).chances[0].pct == doctest::Approx(9));
  s.multiplier = 100.0f;
  CHECK(order(s, 1, 1, shot_of(TorpedoType::T2)).chances[0].pct == 100);
  s.propulsion = 0;
  CHECK(order(s, 1, 1, shot_of(TorpedoType::T2)).chances[0].pct == 0);
  CHECK(dead_pct(s, shot_of(TorpedoType::T2)) == 0);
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
  const auto dead = [&in](const tf::Settings& s) { return order(s, 1, 1, in).chances[0].pct; };
  const auto dud = [&in](const tf::Settings& s) { return order(s, 1, 1, in).dud_chances[1].pct; };
  tf::Settings s = tf::kDefaultSettings;
  s.course = s.depth = s.pattern = 0;
  CHECK(dead(s) == doctest::Approx(3));
  CHECK(dud(s) == doctest::Approx(50));
  s.propulsion = 0;
  CHECK(dead(s) == 0);
  CHECK(dud(s) == doctest::Approx(50));
  s = tf::kDefaultSettings;
  s.pistol = 0;
  CHECK(dead(s) == doctest::Approx(3));
  CHECK(dud(s) == 0);
}

TEST_CASE("the lowest rate gives a tenth of each chance") {
  tf::Settings s = tf::kDefaultSettings;
  s.multiplier = 0.1f;
  const tf::Plan plan = order(s, 1, 1, shot_of(TorpedoType::T2));
  CHECK(plan.chances[0].pct == doctest::Approx(0.3));
  CHECK(plan.dud_chances[0].pct == doctest::Approx(10));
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

// -- duds --------------------------------------------------------------------

TEST_CASE("duds: the chance on both sides of every angle and date limit") {
  const struct {
    bool late;
    double angle, pct;
  } expected[] = {
      {false, 1, 100},   {false, 9.9, 100}, {false, 10.1, 75}, {false, 20.9, 75},
      {false, 21.1, 33}, {false, 49.9, 33}, {false, 50.1, 5},  {false, 90, 5},
      {true, 1, 100},    {true, 5.9, 100},  {true, 6.1, 50},   {true, 9.9, 50},
      {true, 10.1, 0.5}, {true, 50.1, 0.5}, {true, 90, 0.5},
  };
  tf::ShotInputs in = shot_of(TorpedoType::T1);
  in.date = {1940, 5, 31};
  const std::vector<float> early = dud_limits(tf::kDefaultSettings, in);
  in.date = {1940, 6, 1};
  const std::vector<float> late = dud_limits(tf::kDefaultSettings, in);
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
  CHECK(dud_pct(triple, 90) == doctest::Approx(15).epsilon(0.03));
  s.multiplier = 0.1f;
  CHECK(dud_pct(dud_limits(s, in), 1) == doctest::Approx(10).epsilon(0.03));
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
  CHECK(tf::table_line(tf::order_rows(1, 1, in, plan).back()) ==
        "1\t0.00\troll\tdud\t\t40.00\t\tfails if it hits below 21 degrees "
        "(below 10: 100.00%, 21: 75.00%, 50: 33.00%, 90: 5.00%)\n");
  const tf::Forced dud = {LaunchFault::DeadTorpedo, true};
  const tf::TraceRow forced =
      tf::order_rows(1, 1, in, tf::order_shot(tf::kDefaultSettings, 1, 1, in, &dud)).back();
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

  explicit Torpedo(const tf::Plan& p, float set_depth_m = 4) : plan(p) {
    t.depth_m = 1;
    t.speed_kn = 30;
    t.set_depth_m = set_depth_m;
    t.range_m = 5000;
    t.magnetic = true;
    plan.set_depth_m = 4;
  }

  void one_step() {
    t.armed = t.speed_kn > 0 && t.run_m > arming_m;
    for (const tf::Write& w : tf::step(1, plan, run, t, 0.05f).writes)
      if (w.field == tf::Field::RangeM) t.range_m = w.value;
  }
  // Runs until its run is `to_m` metres.
  Torpedo& go(float to_m) {
    while (t.run_m < to_m) {
      one_step();
      move();
    }
    return *this;
  }
  // The same, but the motor stops at its range.
  Torpedo& go_to_range() {
    one_step();
    go(t.range_m + 0.5f);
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
  void move() {
    const float step_m = 0.77f, to_go = t.set_depth_m - t.depth_m;
    t.run_m += step_m;
    t.depth_m += step_m * 0.0523f * (to_go > 10 ? 1 : to_go < -10 ? -1 : to_go / 10);
    const float turn = t.course_deg - t.yaw_deg;
    if (t.run_m > 10) t.yaw_deg += turn > 0.46f ? 0.46f : turn < -0.46f ? -0.46f : turn;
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
  Torpedo pattern(kNoFault);  // FAT, LUT and homing torpedoes steer by themselves
  pattern.plan.runs_straight = false;
  pattern.go(400).t.course_deg = 90;
  CHECK(ok(pattern.go_to_range().end(3000)));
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

// The chance of the only Launch Fault there is, with this one line in [Rates].
double dead_pct_with(const std::string& line, TorpedoType type, tf::Date date) {
  const tf::ParsedText p = tf::parse_text_file("[Rates]\n" + line + "\n");
  CHECK(p.notes.empty());
  tf::ShotInputs in = shot_of(type);
  in.date = date;
  return tf::order_shot(tf::kDefaultSettings, 1, 1, in, nullptr, p.options.rates).chances[0].pct;
}

const tf::Date kEarly = {1940, 5, 31}, kLate = {1940, 6, 1};

}  // namespace

TEST_CASE("each dead torpedo key changes its own chance and no other") {
  const struct {
    const char* key;
    double early_t1, late_t2, t7, t5, t11, t4;
  } expected[] = {
      {"dead_torpedo_early", 12.5, 3, 3, 0.9, 0.9, 0.9},
      {"dead_torpedo_late", 3, 12.5, 12.5, 0.9, 0.9, 0.9},
      {"dead_torpedo_homing", 3, 3, 3, 12.5, 12.5, 0.9},
      {"Dead_Torpedo_T4", 3, 3, 3, 0.9, 0.9, 12.5},
  };
  for (const auto& e : expected) {
    CAPTURE(e.key);
    const std::string line = std::string(e.key) + " = 12.5";
    CHECK(dead_pct_with(line, TorpedoType::T1, kEarly) == e.early_t1);
    CHECK(dead_pct_with(line, TorpedoType::T2, kLate) == e.late_t2);
    CHECK(dead_pct_with(line, TorpedoType::T7, kEarly) == e.t7);  // always the late rate
    CHECK(dead_pct_with(line, TorpedoType::T5, kLate) == e.t5);
    CHECK(dead_pct_with(line, TorpedoType::T11, kLate) == e.t11);
    CHECK(dead_pct_with(line, TorpedoType::T4, kLate) == e.t4);
  }
}

TEST_CASE("the dud keys, one per band; the rates need no trace") {
  const tf::ParsedText p = tf::parse_text_file(
      "[Rates]\ndud_early_below_10=90\ndud_early_10_21=80\ndud_early_21_50=70\n"
      "dud_early_above_50=60\ndud_late_below_6=50\ndud_late_6_10=40\ndud_late_above_10=30\n");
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
  CHECK(bands(kLate) == std::vector<double>{50, 40, 30});
}

TEST_CASE("a dud chance can't rise with the angle: it is held to the one before") {
  const tf::ParsedText p = tf::parse_text_file("[Rates]\ndud_late_6_10=10\ndud_late_above_10=80\n");
  const tf::Plan plan = tf::order_shot(tf::kDefaultSettings, 1, 1, shot_of(TorpedoType::T2),
                                       nullptr, p.options.rates);
  REQUIRE(plan.dud_chances.size() == 3);
  CHECK(plan.dud_chances[2].pct == 10);
  REQUIRE(p.notes.size() == 1);
  CHECK(p.notes[0].find("dud_late_above_10") != std::string::npos);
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
  REQUIRE(rows.size() == 3);
  CHECK(tf::table_line(rows[0]) ==
        "2\t0.00\tinput\torder\t\t\t\ttype=T II tube=3 salvo=1 set_m=4.5 date=1942-06-15 "
        "dud_torpedoes=on pistol=magnetic speed_kn=30 wind_ms=12.0 lat=58.3\n");
  CHECK(tf::table_line(rows[1]) == "2\t0.00\tlaunch\tdead_torpedo\t3.00\t" +
                                       tf::text("%.2f", plan.rolled) + "\t" +
                                       (plan.launch == LaunchFault::None ? "no" : "yes") + "\t\n");
}

TEST_CASE("a forced fault reads 'forced', and with the game's option off there is only a note") {
  tf::ShotInputs in = shot_of(TorpedoType::T2);
  const tf::Forced dead = {LaunchFault::DeadTorpedo, false};
  const tf::Plan forced = tf::order_shot(tf::kDefaultSettings, 1, 1, in, &dead);
  CHECK(tf::table_line(tf::order_rows(1, 1, in, forced)[1]) ==
        "1\t0.00\tlaunch\tdead_torpedo\t3.00\tforced\tyes\t\n");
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
  s.plan.rolled = 1.12;
  s.plan.launch = LaunchFault::DeadTorpedo;
  s.plan.dud_rolled = 8.9;
  s.plan.fails_below_deg = 50;
  return s;
}

void finish(tf::Shot& s, const std::vector<tf::TraceRow>& rows) {
  s.events.insert(s.events.end(), rows.begin(), rows.end());
}

}  // namespace

TEST_CASE("the report's block for a shot") {
  tf::Shot s = sample_shot();
  s.plan.chances[0].why = "raised for the test";
  s.plan.chances.push_back({LaunchFault::DeadTorpedo, 1.5});
  s.plan.chances[1].fault = LaunchFault::None;  // another fault's line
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
        "            none               1.50%    3.00 -  4.50\n"
        "  Rolls     dud: rolled 8.90 -> fails if it hits below 50 degrees "
        "(below 10: 100.00%, 21: 75.00%, 50: 33.00%, 90: 5.00%)\n"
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
  CHECK(tf::table_line(shot.ordered[1]).find("launch\tdead_torpedo\toff\t") != std::string::npos);
  CHECK(tf::table_line(shot.ordered[2]).find("roll\tdud\toff\t") != std::string::npos);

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
