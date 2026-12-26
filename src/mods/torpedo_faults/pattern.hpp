#ifndef APE_MODS_TORPEDO_FAULTS_PATTERN_HPP
#define APE_MODS_TORPEDO_FAULTS_PATTERN_HPP

namespace ape {
namespace torpedo_faults {

// The pattern of a FAT or LUT, as the game runs it. After its first run the torpedo turns
// to its first leg, which is only half as long as the others. Then it goes to and fro:
// each leg lies `turn_deg` to one side of the pattern's heading, the next one to the other
// side. So with 90 degrees the pattern as a whole moves along its heading.
struct Pattern {
  enum class Phase { FirstRun, FirstTurn, Turn, Leg };
  Phase phase = Phase::FirstRun;
  float first_run_m = 0;
  float leg_m = 0;
  float radius_m = 0;     // of its turns
  float heading_deg = 0;  // port is positive, as in every course
  float turn_deg = 0;     // its next turn ends this far to starboard of the heading

  // Whether the torpedo is under way to its next leg.
  bool in_turn() const { return phase == Phase::FirstTurn || phase == Phase::Turn; }
};

}  // namespace torpedo_faults
}  // namespace ape

#endif  // APE_MODS_TORPEDO_FAULTS_PATTERN_HPP
