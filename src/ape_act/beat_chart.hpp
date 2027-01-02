#ifndef APE_APE_ACT_BEAT_CHART_HPP
#define APE_APE_ACT_BEAT_CHART_HPP

// The beat chart: a printed sheet at the hydrophone station, from which the
// player reads a ship's speed by the propeller beats he counts. It is pulled down
// from the top edge, at the left, by its tab, like the OKA charts.
//
// It is the game's own notepad there, with another picture on it, a larger size
// and its texts and buttons moved off the screen. So the game shows it while the
// station is manned and hides it otherwise, and the menu ini stays as it is.
// Nothing on it follows the wheel, so unlike the notepad it gives no ship away.

#include "core/log.hpp"

namespace ape {
namespace beat_chart {

// Checks the propeller recording and the game's code, puts the picture into the
// game folder and turns one call of the game. Null, or why there is no chart; then
// nothing of the game was changed.
const char* start(Logger& log);

// Turns the call back. For a start of real hydrophones that failed after ours.
void stop();

}  // namespace beat_chart
}  // namespace ape

#endif  // APE_APE_ACT_BEAT_CHART_HPP
