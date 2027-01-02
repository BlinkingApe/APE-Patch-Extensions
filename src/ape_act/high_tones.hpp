#ifndef APE_APE_ACT_HIGH_TONES_HPP
#define APE_APE_ACT_HIGH_TONES_HPP

// Real High Tones: turned right, the volume knob at the hydrophone station adds the
// high tones of a real ship to the propellers' sounds. The knob is a switch then: it
// stands left whenever the player comes to the station, one notch turns it right,
// one back turns it left, and both sides are as loud as the full volume was.
//
// The game keeps each recording once in memory, for all ships. The tones are added
// there and taken out again, so no file changes. They have the recordings' own beat
// and length (tools/make_high_tones.py), so the beat chart's figures hold.

#include "core/log.hpp"

namespace ape {
namespace high_tones {

// Checks the game's propeller recordings and code and turns one call of the game.
// Null, or why there are no high tones; then nothing of the game was changed and the
// knob is the game's.
const char* start(Logger& log);

}  // namespace high_tones
}  // namespace ape

#endif  // APE_APE_ACT_HIGH_TONES_HPP
