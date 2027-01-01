// The figures and formulas that come from Uboot Hydrophones by Guilherme Machado. They stand here and nowhere else, so that whoever
// builds on this code can tell them from the rest of the hearing model.
#pragma once
#include <math.h>

// The GHG's figures are the KDB's too. A test may set them, to see that the KDB follows.
#ifndef RANGE_GHG
#define RANGE_GHG 20000.0f      // metres
#endif
#define RANGE_BALKON 34000.0f
#define QUIET_KN 3.0f           // full range up to this own speed ...
#define HALVING_KN 3.0f         // ... and half the range this much faster

// At the wheel, in dB.
#ifndef WIDTH_GHG
#define WIDTH_GHG 6.0f          // degrees off the bearing at which the maximum itself is 6 dB quieter
#endif
#define WIDTH_BALKON 4.0f
#define OFF_BEARING_DB 6.0f     // times the square of the widths off the bearing
#define AT_LIMIT_DB 20.0f       // from close by to the limit of range
#define FADE_SHARE 0.1f         // the last part of the range, where a ship fades to nothing
#define HALF_A_SHIP_M 50.0f     // a ship is some 100 m long, so close by it is heard over a wider angle
#ifndef DEAF_GHG
#define DEAF_GHG 20.0f          // degrees each side of the bow and of the stern
#endif
#define DEAF_BALKON 30.0f       // each side of the stern
#define EDGE_DEG 5.0f           // a deaf sector ends over so many degrees at the wheel
#define TOGETHER_DEG 8.0f       // so far apart in bearing, a ship counts half for another one's range

// What own speed leaves of the range, above QUIET_KN.
static inline float loss_by_speed(float speed_kn) {
    float x = (speed_kn - QUIET_KN) / HALVING_KN;
    return 1 / (1 + x * x);
}

// Ships together: range goes by the root of their number. How much another ship counts by its bearing, and by the ratio of the distances.
static inline float range_of_ships(float number) { return sqrtf(number); }
static inline float counts_by_bearing(float off) { off /= TOGETHER_DEG; return expf(-0.6931472f * off * off); }
static inline float counts_by_distance(float nearer) { return nearer * nearer; }

// The angle that half a ship covers; the maximum, by the widths off the bearing; and the fall with distance, as a share of the range.
static inline float half_a_ship(float distance) { return atan2f(HALF_A_SHIP_M, distance) * 57.29578f; }
static inline float maximum_db(float widths) { return -OFF_BEARING_DB * widths * widths; }
static inline float fall_db(float of_range) { return AT_LIMIT_DB * of_range; }
static inline float fade_share(float of_range) { return (1 - of_range) / FADE_SHARE; }
