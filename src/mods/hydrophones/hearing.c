#include "hearing.h"
#include <math.h>
#include <string.h>
#include "borrowed.h"

// The other figures and formulas are in borrowed.h. At the wheel, 1 on the game's scale of loudness is 0.94 dB (sound.act).
#define DB_PER_LOUDNESS 0.94f
#define NOT_TOGETHER_DEG 32.0f  // so far apart in bearing, ships don't count for each other at all: it would be less than 0.00002
#define ALL_ROUND 0.1f          // this share of a ship's sound power is heard wherever the wheel points: 10 dB below the maximum
#define SEA_LESS_DB 8.0f        // the sea noise is this much quieter while the player listens, or it would cover that share
#define WHEEL_DEG_PER_S 56.0f   // how fast the wheel turns, with every set: the GHG's own speed in OAE
#define MOST_POWER 3.5f         // all ships together, 1 = one sound at full loudness. A ship close by makes 2

// The KDB is the GHG, and better in these three points. Distances, not shares of the range. Nothing here may make it worse.
#define KDB_WIDTH 3.0f          // a sharper maximum ...
#define KDB_SHARP_M 3000.0f     // ... up to here ...
#define KDB_AS_GHG_M 5000.0f    // ... and the GHG's from here on
#define KDB_AHEAD_M 3000.0f     // a ship nearer than this is heard in the deaf sector at the bow
#define KDB_AHEAD_FADE_M 500.0f // at the wheel it comes in over the last part of that
#define KDB_OVERHEAD_DEG 45.0f  // a ship higher above the horizontal is heard in either deaf sector; at the wheel it comes in over EDGE_DEG

// How far a ship is heard by its speed. The four figures are estimates.
#define NORMAL_MERCHANT_KN 10.0f  // the base range is for a ship at this speed. Higher: heard less far
#define NORMAL_WARSHIP_KN 15.0f
#define STEEPNESS 2.0f          // higher: slow ships fall off faster
#define MOST_FACTOR 1.5f        // a fast ship is heard at most this many times as far

#define RANGE_MOST 34000.0f     // the game creates ships at this distance
#define MOST_EFFECT 100.0f      // NSAP's own effects reach about 3.5
#define SMOOTHING_S 4.0f        // "a few seconds"
#define WAVES_S 30.0f           // the roughness swings by a quarter in 20 to 40 s, and a ship at the edge of the range would come and go with it
#define WAVES_START_S 1.0f      // before that the game has a dummy value

enum set set_from_part(const char *part) {
    if (!part) return SET_NONE;
    if (!strncmp(part, "GHG", 3)) return SET_GHG;
    if (!strncmp(part, "KDB", 3)) return SET_KDB;
    if (!strncmp(part, "Balkon", 6)) return SET_BALKON;
    return SET_NONE;
}

enum set best_set(const enum set *fitted, int n) {
    enum set best = SET_NONE;
    for (int i = 0; i < n; i++) if (fitted[i] > best) best = fitted[i];
    return best;
}

const char *set_name(enum set s) {
    switch (s) {
    case SET_GHG: return "GHG";
    case SET_KDB: return "KDB";
    case SET_BALKON: return "Balkongeraet";
    default: return "none";
    }
}

float base_range(enum set s) {
    switch (s) {
    case SET_GHG: case SET_KDB: return RANGE_GHG;
    case SET_BALKON: return RANGE_BALKON;
    default: return 0;
    }
}

// The game's classes: 0 to 13 warships, 100 to 104 merchants, 200 to 203 submarines, 16 icebergs. Whatever else has propellers
// counts as a merchant.
enum kind kind_from_type(int type) {
    if (type == 16) return NEVER_HEARD;
    return (type >= 0 && type <= 13) || (type >= 200 && type <= 203) ? WARSHIP : MERCHANT;
}

const char *kind_name(enum kind k) {
    switch (k) {
    case MERCHANT: return "merchant";
    case WARSHIP: return "warship";
    case NEVER_HEARD: return "never heard";
    default: return "no ship";
    }
}

float target_factor(const struct target *t) {
    if (t->kind == NO_SHIP) return 1;
    if (t->kind == NEVER_HEARD || t->still) return 0;
    float x = fabsf(t->speed_kn) / (t->kind == WARSHIP ? NORMAL_WARSHIP_KN : NORMAL_MERCHANT_KN);
    if (isnan(x)) return 1;
    return MOST_FACTOR / (1 + (MOST_FACTOR - 1) / powf(x, STEEPNESS));  // at rest 1 / infinity, which is 0
}

float group_factor(const struct target *t) { return t->together > 1 ? range_of_ships(t->together) : 1; }

float speed_factor(float speed_kn) {
    if (!(speed_kn > QUIET_KN)) return 1;  // also for a value that is not a number
    return loss_by_speed(speed_kn);
}

// NSAP leaves the enemy 1 / (1 + effect) of the sound. Loudness falls with the square of the distance, so range goes by the root.
// NSAP weakens its layer with the wind, by a formula that goes past zero for a shallow layer and more than 15 m/s. The game's wind stops
// there today. The water never makes the boat hear further, so less than nothing would count as nothing.
float water_factor(float layer, float near_surface) {
    float effect = layer + near_surface;
    return effect > 0 ? 1 / sqrtf(1 + effect) : 1;  // 1 also for a value that is not a number
}

// The game divides an escort's chance by 1 + this. That shortens its reach by nearly the same share as water_factor().
float waves_effect(float roughness, float factor) { return roughness * factor * roughness * factor; }

float average_roughness(float average, float roughness, float s, float dt) {
    s -= WAVES_START_S;
    if (s < 0) return 0;
    if (!(dt > 0)) return average;
    float over = s < WAVES_S ? s : WAVES_S;  // at first, all there is
    return dt < over ? average + (roughness - average) * dt / over : roughness;
}

int effect_makes_sense(float effect) { return fabsf(effect) <= MOST_EFFECT; }  // not for a value that is not a number

// What the boat's own state and the water leave of the range, 1 to 0.
static float conditions(const struct listening *l) { return speed_factor(l->speed_kn) * water_factor(l->layer, l->near_surface); }

float hearing_range(const struct listening *l, const struct target *t) {
    if (l->blocked) return 0;
    float r = base_range(l->set) * conditions(l) * (t ? target_factor(t) * group_factor(t) : 1);
    return r > RANGE_MOST ? RANGE_MOST : r;
}

// Half of the deaf sector at the bow, and of the one at the stern; 0 = none.
static float deaf_at_bow(enum set s) { return s == SET_GHG || s == SET_KDB ? DEAF_GHG : 0; }
static float deaf_at_stern(enum set s) { return s == SET_GHG || s == SET_KDB ? DEAF_GHG : s == SET_BALKON ? DEAF_BALKON : 0; }

int in_deaf_sector(enum set s, float bearing) {
    float off_bow = fabsf(remainderf(bearing, 360));
    return off_bow < deaf_at_bow(s) || 180 - off_bow < deaf_at_stern(s);
}

static float share(float x) { return x > 0 ? x < 1 ? x : 1 : 0; }  // 0 to 1, also for a value that is not a number

float let_through(enum set s, float distance, float bearing, float height) {
    if (s != SET_KDB) return 0;
    int ahead = fabsf(remainderf(bearing, 360)) < 90;
    return fmaxf(ahead ? share((KDB_AHEAD_M - distance) / KDB_AHEAD_FADE_M) : 0, share((height - KDB_OVERHEAD_DEG) / EDGE_DEG));
}

int swept_sectors(enum set s, float limits[4]) {
    float bow = deaf_at_bow(s), stern = deaf_at_stern(s);
    if (!(bow > 0) && !(stern > 0)) return 0;
    if (s == SET_KDB) bow = stern = 0;  // it lets ships through
    limits[0] = bow; limits[1] = 180 - stern; limits[2] = 180 + stern; limits[3] = 360 - bow;
    return 1;
}

float wheel_sweep(float sectors) { return sectors > 0 && sectors <= 720 ? sectors / WHEEL_DEG_PER_S : 0; }

// What a deaf sector leaves of a sound at the wheel: 0 in it, 1 from 5 degrees outside it. The boat's own torpedoes are heard there as
// well as outside, so that the player can tell whether they run.
static float sector_share(enum set s, const struct ship *ship) {
    if (ship->own_torpedo) return 1;
    float off_bow = fabsf(remainderf(ship->bearing, 360)), bow = deaf_at_bow(s), stern = deaf_at_stern(s);
    float by_bearing = (bow > 0 ? share((off_bow - bow) / EDGE_DEG) : 1) * (stern > 0 ? share((180 - off_bow - stern) / EDGE_DEG) : 1);
    return fmaxf(by_bearing, ship->let_through);
}

// Sound adds up and falls with the square of the distance, so range goes by the root of the number. Another ship counts by its bearing
// and, if it is further away, by the square of the distances; also by how loud it is, the square of the target factors, and by how much
// the set hears of it at all. So nothing jumps when a ship passes the edge of a deaf sector.
void count_ships(enum set s, struct ship *sounds, int n) {
    static struct { unsigned ship; float bearing, distance, factor, heard, together; } one[MOST_SOUNDS];  // too large for the stack
    static int which[MOST_SOUNDS];
    int ships = 0;
    if (n > MOST_SOUNDS) n = MOST_SOUNDS;
    for (int i = 0; i < n; i++) {
        const struct ship *x = sounds + i;
        which[i] = -1;
        if (!x->ship || x->target.kind == NO_SHIP || !isfinite(x->bearing) || !isfinite(x->distance)) continue;  // also one that has gone down
        int k = 0;
        while (k < ships && one[k].ship != x->ship) k++;
        which[i] = k;
        if (k < ships) continue;  // the other sound of the same ship
        one[k].ship = x->ship; one[k].bearing = remainderf(x->bearing, 360); one[k].distance = fmaxf(fabsf(x->distance), 1);
        one[k].factor = target_factor(&x->target); one[k].heard = sector_share(s, x);
        ships++;
    }
    for (int i = 0; i < ships; i++) {
        one[i].together = 1;
        if (!(one[i].factor > 0)) continue;  // silent, whoever is beside it
        for (int k = 0; k < ships; k++) {
            float off = fabsf(one[k].bearing - one[i].bearing);
            if (off > 180) off = 360 - off;
            if (k == i || !(off < NOT_TOGETHER_DEG)) continue;
            float nearer = fminf(one[i].distance / one[k].distance, 1), louder = fminf(one[k].factor / one[i].factor, 1);
            one[i].together += one[k].heard * counts_by_distance(nearer) * louder * louder * counts_by_bearing(off);
        }
    }
    for (int i = 0; i < n; i++) sounds[i].target.together = which[i] < 0 ? 1 : one[which[i]].together;
}

// How far off the bearing a ship is 6 dB quieter.
static float fade_width(enum set s, float distance) {
    switch (s) {
    case SET_KDB: return WIDTH_GHG - fmaxf(WIDTH_GHG - KDB_WIDTH, 0) * share((KDB_AS_GHG_M - distance) / (KDB_AS_GHG_M - KDB_SHARP_M));
    case SET_BALKON: return WIDTH_BALKON;
    default: return WIDTH_GHG;
    }
}

static float tento(float x) { return expf(x * 2.302585f); }

// How far the wheel is off a ship, in widths of the maximum. A ship's own length is allowed for.
static float widths_off(const struct listening *l, float wheel, const struct ship *ship) {
    float distance = fabsf(ship->distance), off = fabsf(remainderf(ship->bearing - wheel, 360));
    return fmaxf(off - half_a_ship(distance), 0) / fade_width(l->set, distance);
}
// The maximum: the share of a ship's sound power that depends on where the wheel points.
static float maximum(float widths) { return (1 - ALL_ROUND) * tento(maximum_db(widths) / 10); }

float wheel_loudness(const struct listening *l, float wheel, const struct ship *ship) {
    float range = hearing_range(l, &ship->target), distance = fabsf(ship->distance), off = widths_off(l, wheel, ship);
    if (!(distance < range) || !isfinite(ship->bearing - wheel)) return 0;
    float db = 20 * log10f(share(fade_share(distance / range)) * sector_share(l->set, ship)) + 10 * log10f(maximum(off) + ALL_ROUND) - fall_db(distance / range);
    return fmaxf(100 + db / DB_PER_LOUDNESS, 0);
}

static float own_loudness(const struct listening *l, float wheel, const struct ship *ship) { return wheel_loudness(l, wheel, ship) * share(ship->volume / 100); }
static float power(float loudness) { return loudness > 0 ? tento((loudness - 100) * DB_PER_LOUDNESS / 10) : 0; }

// By how many dB all ships are too loud together, with the wheel where they are loudest. That is on the bearing of one of them.
// There can be a few hundred sounds, so what belongs to one ship is worked out once.
float too_loud(const struct listening *l, const struct ship *ships, int n) {
    float most = 0, all_round = 0;
    static struct { float extra, half, width; } own[MOST_SOUNDS];
    if (n > MOST_SOUNDS) n = MOST_SOUNDS;
    if (n < 1 || !(hearing_range(l, 0) > 0)) return 0;
    for (int i = 0; i < n; i++) {
        own[i].extra = 0;
        if (ships[i].ended) continue;
        float far = power(own_loudness(l, ships[i].bearing + 180, ships + i)), distance = fabsf(ships[i].distance);
        all_round += far;
        own[i].extra = (power(own_loudness(l, ships[i].bearing, ships + i)) - far) / (1 - ALL_ROUND);
        own[i].half = half_a_ship(distance); own[i].width = fade_width(l->set, distance);
    }
    if (!(all_round / ALL_ROUND > MOST_POWER)) return 0;  // not even with all of them on one bearing
    for (int k = 0; k < n; k++) {
        if (k && ships[k].bearing == ships[k - 1].bearing) continue;  // the other sound of the same ship
        float sum = all_round;
        for (int i = 0; i < n; i++) {
            if (!(own[i].extra > 0)) continue;
            float off = fabsf(ships[i].bearing - ships[k].bearing);
            if (off > 180) off = fabsf(remainderf(off, 360));
            off -= own[i].half;
            if (off < 3 * own[i].width) sum += own[i].extra * maximum(off > 0 ? off / own[i].width : 0);
        }
        most = fmaxf(most, sum);
    }
    return most > MOST_POWER ? 10 * log10f(most / MOST_POWER) : 0;
}

int hear_at_wheel(const struct listening *l, float wheel, const struct ship *ships, int n, float less_db, float *loudness) {
    int target = -1;
    for (int i = 0; i < n; i++) {
        loudness[i] = own_loudness(l, wheel, ships + i);
        if (loudness[i] > 0) loudness[i] = fmaxf(loudness[i] - less_db / DB_PER_LOUDNESS, 0);
        if (ships[i].ship && loudness[i] > (target < 0 ? 0 : loudness[target]) && maximum(widths_off(l, wheel, ships + i)) > ALL_ROUND) target = i;
    }
    return target;
}

float sea_less(void) { return SEA_LESS_DB / DB_PER_LOUDNESS; }

float smooth_speed(float smoothed, float speed_kn, float dt) {
    if (!isfinite(speed_kn)) return isfinite(smoothed) ? smoothed : 0;
    if (!isfinite(smoothed)) return speed_kn;
    if (!(dt > 0)) return smoothed;
    return speed_kn + (smoothed - speed_kn) * expf(-dt / SMOOTHING_S);
}
