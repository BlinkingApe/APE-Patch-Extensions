#ifndef APE_MODS_TORPEDO_FAULTS_RATES_HPP
#define APE_MODS_TORPEDO_FAULTS_RATES_HPP

// Every chance in the PRD's tables, in percent before the player's multiplier, and
// the key that changes it in the text file's [Rates] section.
//
// "est." marks a chance with no direct historical source.
//
// A new chance is a member with its built-in value and a line in kRateKeys. A key is
// the fault's name and, where the fault has several chances, a suffix:
//   _early, _middle,   up to 31 May 1940; from 1 June 1940; from 1 February 1942. The
//   _late              T VII always counts as late
//   _homing, _t4, _t7  T V and T XI; T IV; T VII
//   _g7a, _g7e         after the period, where these two differ

#include <cstddef>
#include <iterator>
#include <string>

namespace ape {
namespace torpedo_faults {

struct Rates {
  double circular_run_early = 1.5;  // est.
  double circular_run_middle = 1;  // est.
  double circular_run_late = 0.5;  // est.
  double turns_back_early = 0.75;  // est.
  double turns_back_middle = 0.5;  // est.
  double turns_back_late = 0.25;  // est.
  double veers_off_early = 0.75;  // est.
  double veers_off_middle = 0.5;  // est.
  double veers_off_late = 0.25;  // est.
  double homing_failure_homing = 1.2;  // est.
  double homing_failure_t4 = 1.2;  // est.
  double erratic_run_early_g7a = 7;  // est.
  double erratic_run_early_g7e = 3;  // est.
  double erratic_run_middle = 1;  // est.
  double erratic_run_late = 0.5;  // est.

  // Half as much again from December to March north of 55 N.
  double surface_runner_early = 4;  // est.
  double surface_runner_middle = 2;  // est.
  double surface_runner_late = 1;  // est.
  double surface_runner_homing = 0.3;
  double surface_runner_t4 = 0.3;

  double too_deep_middle = 4;  // est.; none before
  double too_deep_late = 0.5;  // est.

  // T I to LUT II only when set to magnetic, and none while that is withdrawn, as it is
  // for the whole of the middle period.
  double premature_early = 14;  // est.
  double premature_late_g7a = 2;  // est.
  double premature_late_g7e = 1;
  double premature_late_g7e_rough = 6;  // instead, in rough weather until 31 July 1943
  double premature_homing = 2;

  double program_failure_late = 1;  // est.; none before

  double dead_torpedo_early = 3;  // est.
  double dead_torpedo_middle = 2;  // est.
  double dead_torpedo_late = 0.75;  // est.
  double dead_torpedo_homing = 0.9;
  double dead_torpedo_t4 = 0.9;

  double launch_failure_early = 1;  // est.
  double launch_failure_middle = 1;  // est.
  double launch_failure_late = 0.5;  // est.
  double launch_failure_homing = 5.2;
  double launch_failure_t4 = 5.2;

  double stops_early_t7 = 5;  // est.

  // By the impact angle in degrees; 90 is a square hit. A chance of 100 stays 100 when
  // the player lowers the rate: at that angle the pistol can't work.
  double dud_early_below_10 = 100;
  double dud_early_10_21 = 75;  // est.
  double dud_early_21_50 = 33;  // est.
  double dud_early_above_50 = 10;  // est.
  double dud_middle_below_6 = 100;
  double dud_middle_6_10 = 50;  // est.
  double dud_middle_above_10 = 0.5;
  double dud_late_below_6 = 100;
  double dud_late_6_10 = 50;  // est.
  double dud_late_above_10 = 0.5;

  double no_keel_explosion_early = 10;  // est.
  double no_keel_explosion_late = 1;  // est.

  double chain_explosion = 50;  // est.; for each torpedo near a premature

  double wake_explosion = 20;

  double end_of_run_homing = 50;
  double end_of_run_magnetic = 10;  // est.
  double end_of_run_impact = 2;  // est.; also the T IV and a withdrawn magnetic pistol
};

struct RateKey {
  const char* key;
  double Rates::*pct;
};

constexpr RateKey kRateKeys[] = {
    {"circular_run_early", &Rates::circular_run_early},
    {"circular_run_middle", &Rates::circular_run_middle},
    {"circular_run_late", &Rates::circular_run_late},
    {"turns_back_early", &Rates::turns_back_early},
    {"turns_back_middle", &Rates::turns_back_middle},
    {"turns_back_late", &Rates::turns_back_late},
    {"veers_off_early", &Rates::veers_off_early},
    {"veers_off_middle", &Rates::veers_off_middle},
    {"veers_off_late", &Rates::veers_off_late},
    {"homing_failure_homing", &Rates::homing_failure_homing},
    {"homing_failure_t4", &Rates::homing_failure_t4},
    {"erratic_run_early_g7a", &Rates::erratic_run_early_g7a},
    {"erratic_run_early_g7e", &Rates::erratic_run_early_g7e},
    {"erratic_run_middle", &Rates::erratic_run_middle},
    {"erratic_run_late", &Rates::erratic_run_late},
    {"surface_runner_early", &Rates::surface_runner_early},
    {"surface_runner_middle", &Rates::surface_runner_middle},
    {"surface_runner_late", &Rates::surface_runner_late},
    {"surface_runner_homing", &Rates::surface_runner_homing},
    {"surface_runner_t4", &Rates::surface_runner_t4},
    {"too_deep_middle", &Rates::too_deep_middle},
    {"too_deep_late", &Rates::too_deep_late},
    {"premature_early", &Rates::premature_early},
    {"premature_late_g7a", &Rates::premature_late_g7a},
    {"premature_late_g7e", &Rates::premature_late_g7e},
    {"premature_late_g7e_rough", &Rates::premature_late_g7e_rough},
    {"premature_homing", &Rates::premature_homing},
    {"program_failure_late", &Rates::program_failure_late},
    {"dead_torpedo_early", &Rates::dead_torpedo_early},
    {"dead_torpedo_middle", &Rates::dead_torpedo_middle},
    {"dead_torpedo_late", &Rates::dead_torpedo_late},
    {"dead_torpedo_homing", &Rates::dead_torpedo_homing},
    {"dead_torpedo_t4", &Rates::dead_torpedo_t4},
    {"launch_failure_early", &Rates::launch_failure_early},
    {"launch_failure_middle", &Rates::launch_failure_middle},
    {"launch_failure_late", &Rates::launch_failure_late},
    {"launch_failure_homing", &Rates::launch_failure_homing},
    {"launch_failure_t4", &Rates::launch_failure_t4},
    {"stops_early_t7", &Rates::stops_early_t7},
    {"dud_early_below_10", &Rates::dud_early_below_10},
    {"dud_early_10_21", &Rates::dud_early_10_21},
    {"dud_early_21_50", &Rates::dud_early_21_50},
    {"dud_early_above_50", &Rates::dud_early_above_50},
    {"dud_middle_below_6", &Rates::dud_middle_below_6},
    {"dud_middle_6_10", &Rates::dud_middle_6_10},
    {"dud_middle_above_10", &Rates::dud_middle_above_10},
    {"dud_late_below_6", &Rates::dud_late_below_6},
    {"dud_late_6_10", &Rates::dud_late_6_10},
    {"dud_late_above_10", &Rates::dud_late_above_10},
    {"no_keel_explosion_early", &Rates::no_keel_explosion_early},
    {"no_keel_explosion_late", &Rates::no_keel_explosion_late},
    {"chain_explosion", &Rates::chain_explosion},
    {"wake_explosion", &Rates::wake_explosion},
    {"end_of_run_homing", &Rates::end_of_run_homing},
    {"end_of_run_magnetic", &Rates::end_of_run_magnetic},
    {"end_of_run_impact", &Rates::end_of_run_impact},
};
static_assert(std::size(kRateKeys) * sizeof(double) == sizeof(Rates),
              "every chance in Rates needs its key here");

// The chances that aren't the built-in ones, as "key=percent key=percent"; empty if
// there are none.
std::string changed_rates(const Rates& rates);

}  // namespace torpedo_faults
}  // namespace ape

#endif  // APE_MODS_TORPEDO_FAULTS_RATES_HPP
