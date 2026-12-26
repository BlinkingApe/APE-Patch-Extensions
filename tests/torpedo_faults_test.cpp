// Torpedo faults' rules, under vendored doctest (.scratch/torpedo-faults/PRD.md,
// seam 1). The main() lives in depth_stress_test.cpp.

#include "doctest.h"

#include <cstdint>
#include <string>
#include <vector>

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
  return in;
}

tf::Plan order(const tf::Settings& s, std::uint32_t seed, int shot, const tf::ShotInputs& in) {
  return tf::order_shot(s, seed, shot, in, nullptr);
}

// The share of many shots that get a dead torpedo, in percent.
double dead_pct(const tf::Settings& s, const tf::ShotInputs& in) {
  int dead = 0;
  const int shots = 200000;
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

tf::TorpedoState at(float run_m, float speed_kn, float depth_m) {
  tf::TorpedoState s;
  s.run_m = run_m;
  s.speed_kn = speed_kn;
  s.depth_m = depth_m;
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

TEST_CASE("'Dud torpedoes' off: no fault, not even a forced one") {
  tf::Settings s = tf::kDefaultSettings;
  s.multiplier = 100.0f;
  tf::ShotInputs in = shot_of(TorpedoType::T2);
  in.dud_torpedoes_on = false;
  const LaunchFault forced = LaunchFault::DeadTorpedo;
  CHECK(order(s, 1, 1, in).launch == LaunchFault::None);
  CHECK(tf::order_shot(s, 1, 1, in, &forced).launch == LaunchFault::None);
}

TEST_CASE("a forced fault ignores its chance and its group") {
  tf::Settings s = tf::kDefaultSettings;
  s.propulsion = 0;
  const LaunchFault dead = LaunchFault::DeadTorpedo;
  CHECK(tf::order_shot(s, 1, 1, shot_of(TorpedoType::T5), &dead).launch == dead);
  s.propulsion = 1;
  s.multiplier = 100.0f;
  const LaunchFault none = LaunchFault::None;
  CHECK(tf::order_shot(s, 1, 1, shot_of(TorpedoType::T5), &none).launch == none);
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
  const LaunchFault dead = LaunchFault::DeadTorpedo;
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
    CHECK(written(first, tf::Field::StockDudChances) == 0);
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
  CHECK(*p.options.forced(1) == LaunchFault::DeadTorpedo);
  CHECK(*p.options.forced(2) == LaunchFault::None);
  CHECK(*p.options.forced(9) == LaunchFault::None);  // the last one repeats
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
      tf::parse_text_file("[Trace]\nFaultTrace=1\nForceFaults=dud,dead_torpedo\n");
  CHECK(p.notes.size() == 1);
  CHECK(*p.options.forced(1) == LaunchFault::None);
  CHECK(*p.options.forced(2) == LaunchFault::DeadTorpedo);
}

// -- the table ---------------------------------------------------------------

TEST_CASE("the table has the spec's columns, and each row fills them") {
  CHECK(tf::table_header() == "shot\tt_s\tkind\tname\tchance_pct\trolled\thappened\tdetail\n");
  tf::ShotInputs in = shot_of(TorpedoType::T2);
  in.tube = 3;
  in.set_depth_m = 4.5f;
  const tf::Plan plan = order(tf::kDefaultSettings, 1, 2, in);
  const std::vector<tf::TraceRow> rows = tf::order_rows(2, 1, in, plan);
  REQUIRE(rows.size() == 2);
  CHECK(tf::table_line(rows[0]) ==
        "2\t0.00\tinput\torder\t\t\t\ttype=T II tube=3 salvo=1 set_m=4.5 dud_torpedoes=on\n");
  CHECK(tf::table_line(rows[1]) == "2\t0.00\tlaunch\tdead_torpedo\t3.00\t" +
                                       tf::text("%.2f", plan.rolled) + "\t" +
                                       (plan.launch == LaunchFault::None ? "no" : "yes") + "\t\n");
}

TEST_CASE("a forced fault reads 'forced', and with the game's option off there is only a note") {
  tf::ShotInputs in = shot_of(TorpedoType::T2);
  const LaunchFault dead = LaunchFault::DeadTorpedo;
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
  CHECK(tf::result_row(1, dead, run).detail == "never launched");
  tf::step(1, dead, run, at(0, 30, 1), 0.05f);
  tf::step(1, dead, run, at(17, 0, 300), 0.05f);
  const tf::TraceRow r = tf::result_row(1, dead, run);
  CHECK(std::string(r.kind) == "result");
  CHECK(r.name == "dead_torpedo");
  CHECK(r.detail == "gone after stopping: run 17.0 m, depth 300.0 m, 0.0 kn");
}

TEST_CASE("a tab or line break in a field can't break the table") {
  tf::TraceRow r;
  r.kind = "note";
  r.detail = "a\tb\nc";
  CHECK(tf::table_line(r) == "0\t0.00\tnote\t\t\t\t\ta b c\n");
}
