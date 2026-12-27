#ifndef APE_MODS_TORPEDO_FAULTS_MOVEMENTS_HPP
#define APE_MODS_TORPEDO_FAULTS_MOVEMENTS_HPP

// The wrong movements that several faults share. Private to the rules.
//
// Each writes to the torpedo and tells the self-check what to expect. The caller
// decides when, and writes the trace row.
//
// Whatever sets a course here also stops the game's own steering, a pattern or homing,
// for the rest of the run: that would set the course again. From then on the self-check
// watches the course of these torpedoes, too. A change of depth leaves it running.

#include <string>

#include "mods/torpedo_faults/launch_faults/launch_fault.hpp"

namespace ape {
namespace torpedo_faults {

// 1 = port, -1 = starboard, as often as each other.
int rolled_side(const Plan& plan, const char* purpose);
const char* side_name(int side);  // "port"

// Circles from here to the end of its range.
void circle(Moment& m, int side, float radius_m);
// The same, with this fault's own rolls for the side and the radius. Returns them for the
// trace: "to port, radius 120 m".
std::string rolled_circle(Moment& m, const char* fault);
// Aims at that point, going the short way round. Aim again to follow it, or to come back
// after passing it.
void aim_at(Moment& m, Point target);
// Turns by this much from the course it is steering, port being positive, and runs on.
void turn_by(Moment& m, float degrees);

// Swings this far either side of the depth it is set to, its depth error included, or of
// a deeper one if it would come within half a metre of the surface. Begin once; then go on every step.
void begin_hunting(Moment& m, float swing_m);
void go_on_hunting(Moment& m);
// Swings this far either side of the course it is steering, first to `side`.
void begin_snaking(Moment& m, int side, float swing_deg, float leg_s);
void go_on_snaking(Moment& m);

}  // namespace torpedo_faults
}  // namespace ape

#endif  // APE_MODS_TORPEDO_FAULTS_MOVEMENTS_HPP
