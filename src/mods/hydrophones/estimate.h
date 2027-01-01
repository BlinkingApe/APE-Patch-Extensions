// The answer to "Estimate range to contact": good close by, rough far away. A pure calculation that knows nothing of the game.
#pragma once

// A ship's error is one number from -1 to +1, times the largest error at its distance. Two thirds of it never change, one third drifts
// over some ten minutes. It is worked out anew each time from what stays the same for a ship, so nothing has to be stored: asking
// again, leaving the station or loading a saved game gives the same number.
unsigned ship_identity(unsigned id, const char *type, const char *name);  // the names may be 0
float ship_error(unsigned identity, double seconds);                      // -1 to +1; `seconds`: the game's own calendar
float fixed_error(unsigned identity);                                     // the part that never changes, -1 to +1, before it is weighted

float largest_error(float distance);                   // metres
float range_estimate(float distance, float error);     // metres, rounded: what the crew says and the torpedo solution gets
