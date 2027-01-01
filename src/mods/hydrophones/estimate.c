#include "estimate.h"
#include <math.h>

// The figures. All ours, to be changed here only.
static const float share = 0.05f, share_per_km = 0.01f;  // largest error: 5% of the distance, plus 1% more for every kilometre
static const float farthest = 34000;                     // no answer is above the longest range of any set
static const struct { float to, step; } rounding[] = {{1000, 50}, {2000, 100}, {4000, 200}, {9000, 500}, {12000, 1000}, {INFINITY, 2000}};
static const float fixed_part = 2 / 3.f;                 // of the error; the rest drifts
static const double drift_time = 600;                    // seconds from one value of the drift to the next

static unsigned mix(unsigned h) {  // spreads every bit over the whole number
    h ^= h >> 16; h *= 0x85ebca6b;
    h ^= h >> 13; h *= 0xc2b2ae35;
    return h ^ h >> 16;
}
static unsigned add_text(unsigned h, const char *s) {
    for (int i = 0; s && s[i] && i < 64; i++) h = (h ^ (unsigned char)s[i]) * 16777619;
    return (h ^ 255) * 16777619;  // the end counts too, so that "a", "bc" is not "ab", "c"
}
static float number(unsigned h) { return (float)(mix(h) / 4294967295.0 * 2 - 1); }

unsigned ship_identity(unsigned id, const char *type, const char *name) { return mix(add_text(add_text(mix(id + 1), type), name)); }

float fixed_error(unsigned identity) { return number(identity ^ 0x5bd1e995); }

float ship_error(unsigned identity, double seconds) {
    if (!(fabs(seconds) < 1e12)) seconds = 0;
    double place = seconds / drift_time, from = floor(place), f = place - from;
    unsigned k = (unsigned)(long long)from;
    float a = number(identity + k * 0x9e3779b9), b = number(identity + (k + 1) * 0x9e3779b9);
    float drift = a + (b - a) * (float)(f * f * (3 - 2 * f));
    return fixed_part * fixed_error(identity) + (1 - fixed_part) * drift;
}

float largest_error(float distance) { return distance > 0 ? distance * (share + share_per_km * distance / 1000) : 0; }

float range_estimate(float distance, float error) {
    if (!(distance > 0)) return 0;  // not a number, too
    distance = fminf(distance, farthest);  // the figures hold up to here
    error = error >= -1 ? fminf(error, 1) : error < -1 ? -1 : 0;
    float r = distance + error * largest_error(distance);
    int i = 0;
    while (r > rounding[i].to) i++;
    return fminf(floorf(r / rounding[i].step + 0.5f) * rounding[i].step, farthest);
}
