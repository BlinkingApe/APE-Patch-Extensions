// Expected values are worked out by hand from the spec ("Range", "Loudness at the wheel"), not from the code. The KDB: kdb_test.c.
#include "hearing.h"
#include "check.h"
static float range(enum set s, float kn, int blocked) { struct listening l = {s, kn, blocked}; return hearing_range(&l, 0); }

// Loudness of one ship; the boat makes `kn`. A ship covers atan(50 m / distance) to each side, so tests off the bearing start there.
static float loud(enum set s, float kn, float distance, float bearing, float wheel) {
    struct listening l = {s, kn, 0}; struct ship x = {distance, bearing, 100, 1, .let_through = 1};  // the deaf sectors have tests of their own
    return wheel_loudness(&l, wheel, &x);
}
// The spec's levels are in dB. The game's sound.act makes 0.94 dB of each step of loudness.
#define DB(x) (100 + (x) / 0.94)

static void wheel_tests(void) {
    // on the bearing: 20 dB lost over the whole range, so 10 dB halfway
    NEAR(loud(SET_GHG, 0, 10000, 40, 40), DB(-10), 0.01);
    NEAR(loud(SET_KDB, 0, 10000, 40, 40), DB(-10), 0.01);
    NEAR(loud(SET_BALKON, 0, 17000, 40, 40), DB(-10), 0.01);
    // off the bearing the maximum fades into the sound from all round: 10 log(0.9 x 10^(-0.6 x widths^2) + 0.1). By hand:
    // half a width 0.9 x 0.70795 + 0.1 = 0.73715, -1.3244 dB; a whole width 0.9 x 0.25119 + 0.1 = 0.32607, -4.8669 dB
    NEAR(loud(SET_GHG, 0, 10000, 40, 40 + 0.2865f + 3), DB(-11.3244), 0.02);
    NEAR(loud(SET_GHG, 0, 10000, 40, 40 - 0.2865f - 6), DB(-14.8669), 0.02);
    NEAR(loud(SET_GHG, 0, 10000, 2, 359 - 0.2865f), DB(-11.3244), 0.02);
    NEAR(loud(SET_GHG, 0, 10000, 359 - 0.2865f, 2), DB(-11.3244), 0.02);
    NEAR(loud(SET_BALKON, 0, 17000, 40, 40 + 0.1685f + 2), DB(-11.3244), 0.02);
    NEAR(loud(SET_BALKON, 0, 17000, 40, 40 - 0.1685f - 4), DB(-14.8669), 0.02);
    // two widths: 0.9 x 0.0039811 + 0.1 = 0.103583, -9.8471 dB
    NEAR(loud(SET_GHG, 0, 10000, 40, 40 + 0.2865f + 12), DB(-19.8471), 0.02);
    // far off, at every wheel position: 10 dB below the maximum, for each set and also near the limit of range
    for (int s = SET_GHG; s <= SET_BALKON; s++) for (float off = 26; off <= 334; off += 4) {
        NEAR(loud(s, 0, 10000, 40, 40) - loud(s, 0, 10000, 40, 40 + off), 10 / 0.94, 0.02);
        NEAR(loud(s, 0, 500, 40, 40) - loud(s, 0, 500, 40, 40 + off), 10 / 0.94, 0.3);
        NEAR(loud(s, 0, 19000, 40, 40) - loud(s, 0, 19000, 40, 40 + off), 10 / 0.94, 0.02);
        CHECK(loud(s, 0, 19700, 40, 40 + off) > 0);
        CHECK(loud(s, 0, 34100, 40, 40 + off) == 0);
    }

    // near the limit: at 89% nothing is lost yet, at 95% half the sound (6.02 dB), beyond the limit silence
    float km[] = {0, 20000, 20000, 34000};
    for (int s = SET_GHG; s <= SET_BALKON; s++) {
        NEAR(loud(s, 0, 0.89f * km[s], 100, 100), DB(-17.8), 0.02);
        NEAR(loud(s, 0, 0.95f * km[s], 100, 100), DB(-19 - 6.0206), 0.05);
        CHECK(loud(s, 0, 1.01f * km[s], 100, 100) == 0);
        // the range is the crew's: half at 6 knots
        NEAR(loud(s, 6, 0.89f * km[s] / 2, 100, 100), DB(-17.8), 0.02);
        CHECK(loud(s, 6, 1.01f * km[s] / 2, 100, 100) == 0);
        // it only gets fainter with distance, and with the angle
        for (float d = 100; d < km[s]; d += 100) CHECK(loud(s, 0, d + 100, 100, 100) <= loud(s, 0, d, 100, 100));
        for (float a = 0; a < 180; a += 0.5f) CHECK(loud(s, 0, 3000, 100, 100 + a + 0.5f) <= loud(s, 0, 3000, 100, 100 + a));

        // close by, and at distance zero
        NEAR(loud(s, 0, 101, 100, 280), DB(-10), 0.7);
        CHECK(loud(s, 0, 99, 100, 100) > 99);
        CHECK(loud(s, 0, 0, 0, 0) == 100);

        // blocked: silence whatever else applies
        for (float d = 0; d < 40000; d = d * 2 + 50) for (float w = 0; w < 360; w += 45) {
            struct listening l = {s, 0, 1}; struct ship x = {d, 90, 100, 1}; float v;
            CHECK(wheel_loudness(&l, w, &x) == 0);
            CHECK(hear_at_wheel(&l, w, &x, 1, 0, &v) == -1 && v == 0);
        }
        // values that make no sense: a valid loudness
        float odd[] = {NAN, INFINITY, -INFINITY, -100, 1e30f};
        for (int i = 0; i < 5; i++) for (int k = 0; k < 4; k++) {
            float v = loud(s, k == 3 ? odd[i] : 0, k == 0 ? odd[i] : 1000, k == 1 ? odd[i] : 0, k == 2 ? odd[i] : 0);
            CHECK(v >= 0 && v <= 100);
        }
    }
    CHECK(loud(SET_NONE, 0, 50, 0, 0) == 0);

    // several ships: the wheel points at the loudest one within its maximum; none: -1
    struct listening l = {SET_GHG, 0, 0};
    struct ship x[] = {{25000, 40, 100, 1}, {15000, 40, 100, 1}, {5000, 41, 100, 1}, {2000, 210, 100, 1}};
    float v[4] = {1, 1, 1, 1};
    CHECK(hear_at_wheel(&l, 40, x, 4, 0, v) == 2);
    CHECK(v[0] == 0 && v[1] > 0 && v[2] > v[1] && v[3] > 0);
    CHECK(hear_at_wheel(&l, 210, x, 4, 0, v) == 3);
    CHECK(hear_at_wheel(&l, 300, x, 4, 0, v) == -1);
    CHECK(v[0] == 0 && v[1] > 0 && v[2] > 0 && v[3] > 0);  // ... though three are heard
    CHECK(hear_at_wheel(&l, 40, 0, 0, 0, 0) == -1);
    // a faint ship on the bearing, a loud one far off it that is louder even there
    struct ship y[] = {{18900, 90, 100, 1}, {200, 210, 100, 1}};
    CHECK(hear_at_wheel(&l, 90, y, 2, 0, v) == 0 && v[1] > v[0]);
    // the maximum ends where the sound from all round takes over: 0.9 x 10^(-0.6 w^2) = 0.1, w = 1.261 widths, 7.57 deg for the GHG
    struct ship z = {10000, 90, 100, 1};
    CHECK(hear_at_wheel(&l, 90 + 0.2865f + 7.5f, &z, 1, 0, v) == 0);
    CHECK(hear_at_wheel(&l, 90 - 0.2865f - 7.5f, &z, 1, 0, v) == 0);
    CHECK(hear_at_wheel(&l, 90 + 0.2865f + 7.64f, &z, 1, 0, v) == -1);
    // a sound without a ship, and a ship without propeller noise, are never pointed at
    struct ship w[] = {{3000, 90, 100, 0}, {3000, 90, 0, 1}, {12000, 90, 100, 1}};
    CHECK(hear_at_wheel(&l, 90, w, 3, 0, v) == 2);
    CHECK(hear_at_wheel(&l, 90, w, 2, 0, v) == -1);
    // the game's own volume for a ship counts: loudness 90 here, at half volume 45
    z.volume = 50;
    hear_at_wheel(&l, 90, &z, 1, 0, v);
    NEAR(v[0], DB(-10) / 2, 0.01);
}

// Slow ships are harder to hear. Factor = 1.5 x^2 / (x^2 + 0.5), x = speed / 10 kn for merchants, / 15 kn for warships.
static float heard_to(enum set s, float own_kn, enum kind k, float kn) { struct listening l = {s, own_kn, 0}; struct target t = {k, kn, 0}; return hearing_range(&l, &t); }

static void target_tests(void) {
    // by hand: merchant 5 kn 1.5 x 0.25 / 0.75 = 0.5; 8 kn 0.96 / 1.14 = 0.842105; 15 kn 3.375 / 2.75 = 1.227273
    NEAR(heard_to(SET_GHG, 0, MERCHANT, 5), 10000, 1);
    NEAR(heard_to(SET_GHG, 0, MERCHANT, 8), 16842.1, 1);
    NEAR(heard_to(SET_GHG, 0, MERCHANT, 10), 20000, 1);
    NEAR(heard_to(SET_GHG, 0, MERCHANT, 15), 24545.5, 1);
    // warship 5 kn 0.166667 / 0.611111 = 0.272727; 8 kn 0.426667 / 0.784444 = 0.543909; 25 kn 4.166667 / 3.277778 = 1.271186
    NEAR(heard_to(SET_GHG, 0, WARSHIP, 5), 5454.5, 1);
    NEAR(heard_to(SET_GHG, 0, WARSHIP, 8), 10878.2, 1);
    NEAR(heard_to(SET_GHG, 0, WARSHIP, 15), 20000, 1);
    NEAR(heard_to(SET_GHG, 0, WARSHIP, 25), 25423.7, 1);
    NEAR(heard_to(SET_KDB, 0, WARSHIP, 8), 10878.2, 1);
    // Balkongeraet: 34 km x 0.543909. The limit comes last: at 6 knots own speed a merchant at 15 has 17 km x 1.227273
    NEAR(heard_to(SET_BALKON, 0, WARSHIP, 8), 18492.9, 1);
    NEAR(heard_to(SET_BALKON, 0, MERCHANT, 5), 17000, 1);
    NEAR(heard_to(SET_BALKON, 0, MERCHANT, 15), 34000, 0.01);
    NEAR(heard_to(SET_BALKON, 6, MERCHANT, 15), 20863.6, 1);
    // never falling as the speed rises, never above the limits, and fading in from rest without a jump
    for (int s = SET_GHG; s <= SET_BALKON; s++) for (int k = MERCHANT; k <= WARSHIP; k++) {
        CHECK(heard_to(s, 0, k, 0) == 0);
        CHECK(heard_to(s, 0, k, 0.1f) > 0 && heard_to(s, 0, k, 0.1f) < 20);
        for (float v = 0; v < 60; v += 0.1f) {
            CHECK(heard_to(s, 0, k, v + 0.1f) >= heard_to(s, 0, k, v));
            CHECK(heard_to(s, 0, k, v) <= 34000 && heard_to(s, 0, k, v) <= 1.5 * base_range(s));
            CHECK(heard_to(s, 0, k, -v) == heard_to(s, 0, k, v));  // astern as ahead
        }
        // values that make no sense
        float odd[] = {NAN, INFINITY, -INFINITY, 1e30f, -1e30f, 1e-30f, -0.0f};
        for (int i = 0; i < 7; i++) { float r = heard_to(s, 0, k, odd[i]); CHECK(isfinite(r) && r >= 0 && r <= 34000); }
        // propellers still: silent, even if the ship glides on. Blocked: silent at any speed
        struct listening l = {s, 0, 0}; struct target t = {k, 8, 1};
        CHECK(hearing_range(&l, &t) == 0);
        l.blocked = 1; t.still = 0;
        CHECK(hearing_range(&l, &t) == 0);
    }
    CHECK(heard_to(SET_GHG, 0, NEVER_HEARD, 8) == 0);
    NEAR(heard_to(SET_GHG, 0, NO_SHIP, 0), 20000, 1);  // a sound without a speed, such as that of a ship going down

    // the kind, by the game's types
    for (int i = 0; i <= 13; i++) CHECK(kind_from_type(i) == WARSHIP);
    for (int i = 100; i <= 104; i++) CHECK(kind_from_type(i) == MERCHANT);
    for (int i = 200; i <= 203; i++) CHECK(kind_from_type(i) == WARSHIP);
    CHECK(kind_from_type(16) == NEVER_HEARD);
    CHECK(kind_from_type(14) == MERCHANT && kind_from_type(105) == MERCHANT && kind_from_type(-1) == MERCHANT);

    // at the wheel: the same limit, on the bearing and far off it, and the loudness goes by distance / range
    struct listening l = {SET_GHG, 0, 0};
    struct ship x = {9790.4f, 90, 100, 1, {WARSHIP, 8, 0}};                // 90% of 10,878 m: 18 dB down
    NEAR(wheel_loudness(&l, 90, &x), DB(-18), 0.02);
    NEAR(wheel_loudness(&l, 270, &x), DB(-28), 0.02);
    x.distance = 11966;                                                    // 110%: silent wherever the wheel points
    for (float w = 0; w < 360; w += 5) CHECK(wheel_loudness(&l, w, &x) == 0);
    x.target = (struct target){MERCHANT, 5, 0}; x.distance = 5000;         // halfway to 10 km
    NEAR(wheel_loudness(&l, 90, &x), DB(-10), 0.02);
    x.target.speed_kn = 0;
    CHECK(wheel_loudness(&l, 90, &x) == 0);
    // the wheel points at a fast ship far away rather than at a slow one out of range nearer by
    struct ship y[] = {{12000, 90, 100, 1, {WARSHIP, 8, 0}}, {22000, 90, 100, 1, {WARSHIP, 25, 0}}}; float v[2];
    CHECK(hear_at_wheel(&l, 90, y, 2, 0, v) == 1 && v[0] == 0 && v[1] > 0);
    // a group of ships out of range does not turn the others down
    struct ship g[9]; for (int i = 0; i < 8; i++) g[i] = (struct ship){1500, 90, 100, 1, {WARSHIP, 1, 0}};
    CHECK(too_loud(&l, g, 8) == 0);
}

// NSAP's effects: range x 1 / root of (1 + both together).
static float in_water(enum set s, float own_kn, float layer, float surface, enum kind k, float kn) {
    struct listening l = {.set = s, .speed_kn = own_kn, .layer = layer, .near_surface = surface}; struct target t = {k, kn, 0};
    return hearing_range(&l, &t);
}
static void water_tests(void) {
    NEAR(water_factor(0, 0), 1, 1e-6);
    NEAR(water_factor(1, 0), 0.70711, 1e-4);
    NEAR(water_factor(0, 1), 0.70711, 1e-4);
    NEAR(water_factor(3, 0), 0.5, 1e-6);
    // added first: 1 and 2 together are 3. One after the other they would leave 0.408
    NEAR(water_factor(1, 2), 0.5, 1e-6);
    NEAR(water_factor(2.58f, 0.42f), 0.5, 1e-6);
    for (float e = 0; e < 20; e += 0.1f) CHECK(water_factor(e + 0.1f, 0) < water_factor(e, 0));
    // less than nothing, which NSAP's formula could give in more than 15 m/s of wind, counts as nothing; the other effect is set against it first
    NEAR(water_factor(-0.3f, 0), 1, 1e-6);
    NEAR(water_factor(-10, 0), 1, 1e-6);
    NEAR(water_factor(-0.5f, 1.5f), 0.70711, 1e-4);

    // with the target and own speed. By hand: merchant at 8 kn 0.842105, warship at 8 kn 0.543909, own speed 6 kn half
    NEAR(in_water(SET_GHG, 0, 3, 0, MERCHANT, 10), 10000, 1);
    NEAR(in_water(SET_GHG, 0, 3, 0, MERCHANT, 8), 8421.1, 1);
    NEAR(in_water(SET_KDB, 6, 3, 0, MERCHANT, 8), 4210.5, 1);
    NEAR(in_water(SET_BALKON, 0, 3, 0, WARSHIP, 8), 9246.5, 1);
    // the 34 km come last: a merchant at 15 kn has 34 x 1.227273 = 41.73 km before them. Effect 0.25 leaves 0.894427 of that, 1 leaves 0.707107
    NEAR(in_water(SET_BALKON, 0, 0.25f, 0, MERCHANT, 15), 34000, 0.01);
    NEAR(in_water(SET_BALKON, 0, 1, 0, MERCHANT, 15), 29505.4, 1);
    // at the wheel: 5 km is halfway to 10 km; beyond them silence at every wheel position
    struct listening l = {.set = SET_GHG, .layer = 2, .near_surface = 1}; struct ship x = {5000, 90, 100, 1, {MERCHANT, 10, 0}};
    NEAR(wheel_loudness(&l, 90, &x), DB(-10), 0.02);
    x.distance = 10100;
    for (float w = 0; w < 360; w += 5) CHECK(wheel_loudness(&l, w, &x) == 0);
    // blocked: silent in any water
    l.blocked = 1; x.distance = 500;
    CHECK(wheel_loudness(&l, 90, &x) == 0);

    // which values are taken, and a valid range whatever comes
    float good[] = {0, 1.2f, 3.5f, -0.3f, -10, 100}, odd[] = {NAN, INFINITY, -INFINITY, 101, -101, 1e30f, -1e30f};
    for (int i = 0; i < 6; i++) CHECK(effect_makes_sense(good[i]));
    for (int i = 0; i < 7; i++) {
        CHECK(!effect_makes_sense(odd[i]));
        for (int k = 0; k < 7; k++) { float r = in_water(SET_GHG, 0, odd[i], odd[k], MERCHANT, 10); CHECK(r >= 0 && r <= 20000); }
    }
}

// Without NSAP: the game's waves. Roughness and range left at 0, 5, 10 and 15 m/s of wind with the factor of GWX-KC.
static void waves_tests(void) {
    static const float rough[] = {0.17f, 0.27f, 0.55f, 1.14f}, left[] = {0.97f, 0.94f, 0.81f, 0.55f};
    for (int i = 0; i < 4; i++) NEAR(water_factor(0, waves_effect(rough[i], 1 / 0.75f)), left[i], 0.006);
    NEAR(waves_effect(1.5f, 1 / 0.75f), 4, 1e-5);
    NEAR(water_factor(0, waves_effect(0.95f, 1 / 0.95f)), 0.70711, 1e-4);  // OAE's factor
    CHECK(waves_effect(3, 0) == 0);                                        // Sim.cfg has switched the waves off
    CHECK(!effect_makes_sense(waves_effect(NAN, 1)) && !effect_makes_sense(waves_effect(1, INFINITY)) && !effect_makes_sense(waves_effect(20, 1)));

    // the dummy value of the first second is never used, then a steady sea is there at once
    float a = 0, s = 0;
    while (s < 0.85f) { s += 0.1f; a = average_roughness(a, 1, s, 0.1f); CHECK(a == 0); }
    for (int i = 0; i < 20; i++) { s += 0.1f; a = average_roughness(a, 0.5f, s, 0.1f); CHECK(a == 0 || fabsf(a - 0.5f) < 1e-5f); }
    CHECK(a > 0);
    // a swing by a quarter within 30 s comes to less than a twentieth, whatever the length of a frame
    for (int k = 0; k < 3; k++) {
        float dt = (float[]){0.02f, 0.2f, 1}[k], low = 9, high = 0;
        a = 0; s = 0;
        while (s < 600) { s += dt; a = average_roughness(a, 1 + 0.25f * sinf(s * 6.283185f / 30), s, dt); if (s > 200) { low = fminf(low, a); high = fmaxf(high, a); } }
        CHECK(low > 0.95f && high < 1.05f && low < 0.97f);
    }
    // a new sea is felt by two thirds after 30 s; no time, no change; a frame longer than all there is so far
    a = 1; for (s = 100; s < 130; s += 0.1f) a = average_roughness(a, 2, s, 0.1f);
    NEAR(a, 2 - exp(-1), 0.01);
    CHECK(average_roughness(1, 2, 50, 0) == 1 && average_roughness(1, 2, 50, -1) == 1 && average_roughness(0, 2, 5, 5) == 2);
}

static double power(const float *v, int n) { double p = 0; for (int i = 0; i < n; i++) if (v[i] > 0) p += pow(10, 0.094 * (v[i] - 100)); return p; }

// Large groups: together at most the power of 3.5 sounds at full loudness, the same taken from all, wherever the wheel points.
static void group_tests(void) {
    static struct ship x[600]; static float v[600]; float less;
    for (int s = SET_GHG; s <= SET_BALKON; s++) {
        struct listening l = {s, 0, 0};
        // one ship, hull and propellers, however close: never limited
        for (int i = 0; i < 2; i++) x[i] = (struct ship){60, 90, 100, 1};
        less = too_loud(&l, x, 2);
        CHECK(less == 0);
        // eight sounds close by on one bearing: 8 x 1 is 3.59 dB above 3.5
        for (int i = 0; i < 8; i++) x[i] = (struct ship){0, 90, 100, 1};
        less = too_loud(&l, x, 8);
        hear_at_wheel(&l, 90, x, 8, less, v);
        NEAR(less, 3.5902, 0.001);
        NEAR(v[0], DB(-3.5902), 0.01);
        // 300 ships, 0.5 to 15 km, all round, two sounds each
        for (int i = 0; i < 600; i++) x[i] = (struct ship){500 + (i / 2 * 7919 % 14500), (i / 2 * 97) % 360, 97, 1, .let_through = 1};
        less = too_loud(&l, x, 600);
        CHECK(less > 5);
        for (float w = 0; w < 360; w += 1) {
            hear_at_wheel(&l, w, x, 600, less, v);
            CHECK(power(v, 600) < 3.5 * 1.03);
            for (int i = 0; i < 600; i += 60) {       // the same is taken from every ship
                float alone = wheel_loudness(&l, w, x + i) * 0.97f;
                NEAR(v[i], alone - less / 0.94, 0.01);
            }
        }
        // a group across the bow is as loud as the same group abeam, and as one whose bearings are counted from below zero
        for (int i = 0; i < 40; i++) x[i] = (struct ship){1000, 80 + i / 2, 97, 1, .let_through = 1};
        less = too_loud(&l, x, 40);
        CHECK(less > 0);
        for (int i = 0; i < 40; i++) x[i].bearing = (350 + i / 2) % 360;
        NEAR(too_loud(&l, x, 40), less, 0.001);
        for (int i = 0; i < 40; i++) if (x[i].bearing > 180) x[i].bearing -= 720;
        NEAR(too_loud(&l, x, 40), less, 0.001);
        // each of 40 ships in a group is still loudest on its bearing
        for (int i = 0; i < 80; i++) x[i] = (struct ship){1500 + 100 * (i / 2), 60 + 1.5f * (i / 2), 97, 1};
        less = too_loud(&l, x, 80);
        CHECK(less > 0);
        for (int i = 0; i < 80; i += 13) {
            hear_at_wheel(&l, x[i].bearing, x, 80, less, v);
            float best = v[i];
            for (float off = 0; off < 360; off += 2) { hear_at_wheel(&l, x[i].bearing + off, x, 80, less, v); CHECK(v[i] <= best && v[i] > 0); }
        }
        // the same ships, blocked
        l.blocked = 1;
        CHECK(too_loud(&l, x, 80) == 0 && hear_at_wheel(&l, 90, x, 80, 0, v) == -1 && power(v, 80) == 0);
    }
}

// The boat's own torpedoes are heard in a deaf sector too, as loud as outside it, and nothing else is.
static void torpedo_tests(void) {
    float edge[] = {0, 20, 20, 30};
    for (int s = SET_GHG; s <= SET_BALKON; s++) {
        struct listening l = {s, 0, 0};
        for (float b = 0; b < 360; b += 0.5f) for (float d = 20; d < 9000; d *= 3) {
            // ship = 0: the game link gives a torpedo no ship
            struct ship own = {.distance = d, .bearing = b, .volume = 100, .own_torpedo = 1}, other = own, beside = own;
            other.own_torpedo = 0; beside.bearing = 90;
            NEAR(wheel_loudness(&l, b, &own), wheel_loudness(&l, 90, &beside), 0.01);  // the wheel on it
            NEAR(wheel_loudness(&l, b + 50, &own), wheel_loudness(&l, 140, &beside), 0.01);  // and well beside it
            CHECK(wheel_loudness(&l, b, &own) > 0);
            // a torpedo of anyone else, and an explosion, which is the same to the model: silent in the sector, whole 5 degrees outside
            float off = fminf(fabsf(remainderf(b, 360)) + (s == SET_BALKON ? 1000 : 0), 180 - fabsf(remainderf(b, 360)));
            if (off < edge[s]) CHECK(wheel_loudness(&l, b, &other) == 0 && wheel_loudness(&l, b + 50, &other) == 0);
            if (off >= edge[s] + 5) NEAR(wheel_loudness(&l, b, &other), wheel_loudness(&l, b, &own), 0.001);
        }
        // by hand: 5 km ahead or astern with the wheel on it, 20 dB over the whole range: 5 dB of 20 km, 2.941 dB of 34 km
        struct ship x = {.distance = 5000, .bearing = 180, .volume = 100, .own_torpedo = 1};
        NEAR(wheel_loudness(&l, 180, &x), s == SET_BALKON ? DB(-2.9412) : DB(-5), 0.01);
        // out of range, or while nothing can be heard at all, it is silent like the rest
        x.distance = 34100; CHECK(wheel_loudness(&l, 180, &x) == 0);
        x.distance = 5000; l.blocked = 1; CHECK(wheel_loudness(&l, 180, &x) == 0);
    }
    // never the target, though it is the loudest and right on the wheel: a fainter ship beside it is, or nothing
    struct listening l = {SET_GHG, 0, 0};
    struct ship x[8] = {{.distance = 500, .bearing = 30, .volume = 100, .own_torpedo = 1}, {.distance = 9000, .bearing = 32, .volume = 100, .ship = 7}};
    float v[8];
    CHECK(hear_at_wheel(&l, 30, x, 2, 0, v) == 1 && v[0] > v[1] && v[1] > 0);
    CHECK(hear_at_wheel(&l, 30, x, 1, 0, v) == -1 && v[0] > 90);
    // never counted with ships, nor with other torpedoes
    x[2] = x[0]; x[2].bearing = 31;
    count_ships(SET_GHG, x, 3);
    CHECK(x[0].target.together == 1 && x[1].target.together == 1 && x[2].target.together == 1);
    // in a deaf sector they count for the limit, as they are heard: eight side by side, 100 m off, make 8 x 0.977 (0.1 dB for the distance)
    // of the 3.5 that are allowed, 3.49 dB too much. Of anyone else's nothing is left
    for (int i = 0; i < 8; i++) x[i] = (struct ship){.distance = 100, .bearing = 0, .volume = 100, .own_torpedo = 1};
    float less = too_loud(&l, x, 8), sum = 0;
    NEAR(less, 3.49, 0.02);
    CHECK(hear_at_wheel(&l, 0, x, 8, less, v) == -1);
    for (int i = 0; i < 8; i++) sum += powf(10, (v[i] - 100) * 0.094f);
    NEAR(sum, 3.5, 0.01);
    for (int i = 0; i < 8; i++) x[i].own_torpedo = 0;
    CHECK(too_loud(&l, x, 8) == 0);
}

// Deaf sectors: 20 deg each side of bow and stern for the GHG, 30 each side of the stern for the Balkongeraet.
static float at(enum set s, float bearing, float wheel, int through) {
    struct listening l = {s, 0, 0}; struct ship x = {5000, bearing, 100, 1, {MERCHANT, 10, 0}, through};
    return wheel_loudness(&l, wheel, &x);
}
static void sector_tests(void) {
    // every edge: the bearing where it lies, and which way the deaf side is
    struct { enum set s; float edge, deaf; } e[] = {{SET_GHG, 20, -1}, {SET_GHG, 160, 1}, {SET_GHG, 200, -1}, {SET_GHG, 340, 1}, {SET_BALKON, 150, 1}, {SET_BALKON, 210, -1}};
    for (int i = 0; i < 6; i++) for (int turn = -720; turn <= 720; turn += 360) {
        enum set s = e[i].s; float b = e[i].edge + turn, d = e[i].deaf;
        float full = DB(s == SET_GHG ? -5 : -100 / 34.0);  // 5 km of 20 or 34
        // the crew: a hard limit, and on it the ship is heard, as by the game's own comparison
        CHECK(in_deaf_sector(s, b + d * 0.05f) && in_deaf_sector(s, b + d * 5) && !in_deaf_sector(s, b) && !in_deaf_sector(s, b - d * 0.05f));
        // the wheel: silent up to the limit, half the sound (6.02 dB) 2.5 deg beyond it, a tenth (20 dB) at 0.5, all of it from 5 deg
        CHECK(at(s, b + d * 0.05f, b, 0) == 0 && at(s, b + d * 0.05f, b + d * 0.05f, 0) == 0);
        CHECK(at(s, b - d * 0.05f, b, 0) > 0);
        NEAR(at(s, b - d * 0.5f, b - d * 0.5f, 0), full - 20 / 0.94, 0.05);
        NEAR(at(s, b - d * 2.5f, b - d * 2.5f, 0), full - 6.0206 / 0.94, 0.05);
        NEAR(at(s, b - d * 5.05f, b - d * 5.05f, 0), full, 0.05);
        // it goes by the ship's bearing: 2.5 deg beyond the limit it is as much fainter with the wheel anywhere else
        for (float w = 0; w < 360; w += 7) NEAR(at(s, b - d * 2.5f, w, 0), at(s, b - d * 2.5f, w, 1) - 6.0206 / 0.94, 0.05);
    }
    // everywhere: which bearings are deaf, also across 0 and 180, and there no wheel position has any sound
    for (float b = -360.5f; b <= 720; b += 1) {
        float x = fmodf(b + 720, 360);
        int ghg = x < 20 || (x > 160 && x < 200) || x > 340, balkon = x > 150 && x < 210;
        CHECK(in_deaf_sector(SET_GHG, b) == ghg && in_deaf_sector(SET_BALKON, b) == balkon && !in_deaf_sector(SET_NONE, b));
        for (float w = 0; w < 360; w += 10) {
            CHECK((at(SET_GHG, b, w, 0) == 0) == ghg && (at(SET_BALKON, b, w, 0) == 0) == balkon);
            CHECK(at(SET_GHG, b, w, 1) > 0 && at(SET_BALKON, b, w, 1) > 0);  // let through
        }
        NEAR(at(SET_GHG, b, b, 1), DB(-5), 0.01);
    }
    CHECK(in_deaf_sector(SET_GHG, 0) && in_deaf_sector(SET_GHG, 180) && in_deaf_sector(SET_GHG, -180) && in_deaf_sector(SET_GHG, 360));
    CHECK(!in_deaf_sector(SET_BALKON, 0) && !in_deaf_sector(SET_BALKON, 360) && in_deaf_sector(SET_BALKON, 180) && in_deaf_sector(SET_BALKON, -180));

    // the station's target: never a ship in a deaf sector, though nearer and right on the wheel, but one beside it. Let through, it is
    struct listening l = {SET_GHG, 0, 0}; float v[2];
    struct ship x[] = {{1000, 18, 100, 1}, {9000, 23, 100, 1}};
    CHECK(hear_at_wheel(&l, 18, x, 2, 0, v) == 1 && v[0] == 0 && v[1] > 0);
    CHECK(hear_at_wheel(&l, 18, x, 1, 0, v) == -1);
    x[0].let_through = 1;  // only this one: the other stays as it was
    float before = v[1];
    CHECK(hear_at_wheel(&l, 18, x, 2, 0, v) == 0 && v[0] > 0 && v[1] == before);
    // letting through is no help beyond the range, or when nothing can be heard
    x[0].distance = 20100; CHECK(hear_at_wheel(&l, 18, x, 1, 0, v) == -1 && v[0] == 0);
    l.blocked = 1; x[0].distance = 1000; CHECK(hear_at_wheel(&l, 18, x, 1, 0, v) == -1 && v[0] == 0);
    // ships in a deaf sector do not turn the others down
    l.blocked = 0; struct ship g[12]; for (int i = 0; i < 12; i++) g[i] = (struct ship){300, 170 + i, 100, 1};
    CHECK(too_loud(&l, g, 12) == 0);
    for (int i = 0; i < 12; i++) g[i].let_through = 1;
    CHECK(too_loud(&l, g, 12) > 0);

    // what the crew's sweep goes over
    float a[4] = {1, 2, 3, 4};
    CHECK(!swept_sectors(SET_NONE, a) && a[0] == 1 && a[3] == 4);
    CHECK(swept_sectors(SET_GHG, a) && a[0] == 20 && a[1] == 160 && a[2] == 200 && a[3] == 340);
    CHECK(swept_sectors(SET_BALKON, a) && a[0] == 0 && a[1] == 150 && a[2] == 210 && a[3] == 360);
    // neither set lets a ship through, however close or high above
    for (float h = -90; h <= 90; h += 10) for (float b = 0; b < 360; b += 10)
        CHECK(let_through(SET_NONE, 10, b, h) == 0 && let_through(SET_GHG, 10, b, h) == 0 && let_through(SET_BALKON, 10, b, h) == 0);
}

// Ships together. Range x root of (1 + each other one's weight). Weight = 2^-(degrees / 8)^2, less if it is further away or quieter.
static void sound(struct ship *x, unsigned ship, float km, float bearing, enum kind k, float kn) {
    *x = (struct ship){.distance = km * 1000, .bearing = bearing, .volume = 100, .ship = ship, .target = {k, kn, 0}};
}
static void together_tests(void) {
    static struct ship x[600]; static float v[600];
    struct listening l = {SET_GHG, 0, 0};
    // three equal ships on one bearing: root of 3. Merchant at 8 kn 16.8421 km x 1.732051 = 29.1714
    for (int i = 0; i < 3; i++) sound(x + i, i + 1, 10, 90, MERCHANT, 8);
    count_ships(SET_GHG, x, 3);
    for (int i = 0; i < 3; i++) { NEAR(x[i].target.together, 3, 1e-5); NEAR(hearing_range(&l, &x[i].target), 29171.4, 1); }
    // three far apart: no gain
    for (int i = 0; i < 3; i++) sound(x + i, i + 1, 10, 50 + 40 * i, MERCHANT, 8);
    count_ships(SET_GHG, x, 3);
    for (int i = 0; i < 3; i++) { CHECK(x[i].target.together == 1); NEAR(hearing_range(&l, &x[i].target), 16842.1, 1); }
    // one ship has two sounds, and the range of one ship; two ships with two sounds each count as two, in any order in the list
    for (int i = 0; i < 2; i++) sound(x + i, 7, 10, 90, MERCHANT, 8);
    count_ships(SET_GHG, x, 2);
    for (int i = 0; i < 2; i++) { CHECK(x[i].target.together == 1); NEAR(hearing_range(&l, &x[i].target), 16842.1, 1); }
    for (int i = 0; i < 4; i++) sound(x + i, 7 + i % 2, 10, 90, MERCHANT, 8);
    count_ships(SET_GHG, x, 4);
    for (int i = 0; i < 4; i++) NEAR(x[i].target.together, 2, 1e-5);
    // sounds that belong to no ship, a ship that has gone under and a stopped one: none counts, none gains
    sound(x, 1, 10, 90, MERCHANT, 8);
    sound(x + 1, 0, 1, 90, NO_SHIP, 0); sound(x + 2, 0, 1, 90, NO_SHIP, 0);
    sound(x + 3, 2, 1, 90, NO_SHIP, 0);
    sound(x + 4, 3, 1, 90, MERCHANT, 0);
    sound(x + 5, 4, 1, 90, MERCHANT, 8); x[5].target.still = 1;
    sound(x + 6, 5, 1, 90, NEVER_HEARD, 8);
    count_ships(SET_GHG, x, 7);
    for (int i = 0; i < 7; i++) CHECK(x[i].target.together == 1);
    // by bearing: 8 deg apart a half, 16 deg 2^-4, both sides alike, also across 0 and however the bearings are counted
    float apart[] = {0, 2, 4, 8, 16}, weight[] = {1, 0.957603f, 0.840896f, 0.5f, 0.0625f};
    for (int i = 0; i < 5; i++) for (float b = -720; b <= 720; b += 45) for (int side = -1; side <= 1; side += 2) {
        sound(x, 1, 10, b, MERCHANT, 8); sound(x + 1, 2, 10, 45 + side * apart[i], MERCHANT, 8);
        x[0].let_through = x[1].let_through = 1;
        count_ships(SET_BALKON, x, 2);
        if (fabsf(remainderf(b - 45, 360)) > 1) continue;
        NEAR(x[0].target.together, 1 + weight[i], 1e-4); NEAR(x[1].target.together, 1 + weight[i], 1e-4);
    }
    sound(x, 1, 10, 359, MERCHANT, 8); sound(x + 1, 2, 10, 1, MERCHANT, 8);
    count_ships(SET_BALKON, x, 2);
    NEAR(x[0].target.together, 1.957603, 1e-4); NEAR(x[1].target.together, 1.957603, 1e-4);
    sound(x, 1, 10, 179, MERCHANT, 8); sound(x + 1, 2, 10, 181, MERCHANT, 8); x[0].let_through = x[1].let_through = 1;  // and across the stern
    count_ships(SET_GHG, x, 2);
    NEAR(x[0].target.together, 1.957603, 1e-4); NEAR(x[1].target.together, 1.957603, 1e-4);
    // by distance: one twice as far away counts a quarter, a nearer one as one ship and no more
    sound(x, 1, 5, 90, MERCHANT, 8); sound(x + 1, 2, 10, 90, MERCHANT, 8);
    count_ships(SET_GHG, x, 2);
    NEAR(x[0].target.together, 1.25, 1e-5); NEAR(x[1].target.together, 2, 1e-5);
    // by loudness: merchants at 5 kn (factor 0.5) and 15 kn (1.227273). The loud one gains (0.5 / 1.227273)^2 = 0.165981, 8% of its
    // range; the quiet one the root of 2 and no more
    sound(x, 1, 10, 90, MERCHANT, 5); sound(x + 1, 2, 10, 90, MERCHANT, 15);
    count_ships(SET_GHG, x, 2);
    NEAR(x[0].target.together, 2, 1e-5); NEAR(x[1].target.together, 1.165981, 1e-4);
    NEAR(hearing_range(&l, &x[0].target), 14142.1, 1); NEAR(hearing_range(&l, &x[1].target), 26504.5, 2);
    // the 34 km come last: own speed and water before them. Balkongeraet, three merchants at 10 kn, own speed 6 kn: 17 km x 1.732051; NSAP's
    // effect 3 halves that; without either 58.9 km would be too far
    for (int i = 0; i < 3; i++) sound(x + i, i + 1, 10, 90, MERCHANT, 10);
    count_ships(SET_BALKON, x, 3);
    struct listening far = {.set = SET_BALKON}, fast = {.set = SET_BALKON, .speed_kn = 6}, wet = {.set = SET_BALKON, .speed_kn = 6, .layer = 3}, none = {.set = SET_BALKON, .blocked = 1};
    NEAR(hearing_range(&far, &x[0].target), 34000, 0.01);
    NEAR(hearing_range(&fast, &x[0].target), 29444.9, 1);
    NEAR(hearing_range(&wet, &x[0].target), 14722.4, 1);
    CHECK(hearing_range(&none, &x[0].target) == 0);

    // a ship in a deaf sector does not count for one beside it: the set does not hear it. On the 5 degrees at the edge it counts by what is heard
    float b[] = {15, 19.9f, 21, 22.5f, 25, 30}, heard[] = {0, 0, 0.2f, 0.5f, 1, 1};
    for (int i = 0; i < 6; i++) {
        sound(x, 1, 10, 26, MERCHANT, 8); sound(x + 1, 2, 10, b[i], MERCHANT, 8);
        count_ships(SET_GHG, x, 2);
        float off = (26 - b[i]) / 8;
        NEAR(x[0].target.together, 1 + heard[i] * powf(2, -off * off), 1e-3);
        NEAR(x[1].target.together, 1 + powf(2, -off * off), 1e-3);
        x[1].let_through = 1;  // let through, it counts
        count_ships(SET_GHG, x, 2);
        NEAR(x[0].target.together, 1 + powf(2, -off * off), 1e-3);
    }

    // at the wheel: three together at 25 km are heard, on their bearing and beside it, one alone is not
    for (int i = 0; i < 3; i++) sound(x + i, i + 1, 25, 90, MERCHANT, 8);
    CHECK(hear_at_wheel(&l, 90, x, 3, 0, v) == -1 && v[0] == 0);
    count_ships(SET_GHG, x, 3);
    CHECK(hear_at_wheel(&l, 90, x, 3, 0, v) >= 0 && v[0] > 0);
    NEAR(v[0], DB(-20 * 25 / 29.1714), 0.6);  // 85.7% of the range
    CHECK(hear_at_wheel(&l, 270, x, 3, 0, v) == -1 && v[0] > 0);

    // convoys of all kinds: never less than alone, never more than 34 km, never louder together than the limit, each ship loudest on its bearing
    unsigned dice = 1;
#define ROLL(n) ((dice = dice * 1103515245 + 12345) >> 16) % (n)
    for (int round = 0; round < 40; round++) for (int s = SET_GHG; s <= SET_BALKON; s++) {
        int n = 2 + ROLL(240), first = ROLL(360), spread = 1 + ROLL(120), near = 200 + ROLL(20000);
        for (int i = 0; i < n; i++) {
            float km = (near + ROLL(6000)) / 1000.0f, at = first + ROLL(spread * 10) / 10.0f, kn = 3 + ROLL(20); int k = ROLL(4) ? MERCHANT : WARSHIP;
            sound(x + 2 * i, i + 1, km, at, k, kn); x[2 * i + 1] = x[2 * i];
        }
        struct listening here = {.set = s};
        for (int i = 0; i < 2 * n; i++) v[i] = hearing_range(&here, &x[i].target);
        count_ships(s, x, 2 * n);
        for (int i = 0; i < 2 * n; i++) {
            float r = hearing_range(&here, &x[i].target);
            CHECK(r >= v[i] && r <= 34000 && x[i].target.together <= n + 0.01);
        }
        float less = too_loud(&here, x, 2 * n);
        for (float w = 0; w < 360; w += 3) { hear_at_wheel(&here, w, x, 2 * n, less, v); CHECK(power(v, 2 * n) < 3.5 * 1.03); }
        for (int i = 0; i < 2 * n; i += 37) {
            hear_at_wheel(&here, x[i].bearing, x, 2 * n, less, v);
            float best = v[i];
            for (float off = 10; off < 360; off += 10) { hear_at_wheel(&here, x[i].bearing + off, x, 2 * n, less, v); CHECK(v[i] <= best); }
        }
    }

    // sounds that have ended don't count for the limit. An attack at 400 m: six finished explosions, four fires, one ship
    for (int i = 0; i < 10; i++) { sound(x + i, 0, 0.4f, 90, NO_SHIP, 0); x[i].ended = i < 6; }
    sound(x + 10, 1, 4, 90, MERCHANT, 8); x[11] = x[10];
    float with_all, left = too_loud(&l, x, 12), fires = too_loud(&l, x + 6, 6);
    for (int i = 0; i < 6; i++) x[i].ended = 0;
    with_all = too_loud(&l, x, 12);
    CHECK(left == fires && left < with_all - 2);
    for (int i = 0; i < 6; i++) x[i].ended = 1;
    x[6] = x[10]; x[7] = x[10];
    CHECK(too_loud(&l, x, 8) == 0);

    // values that make no sense, and none
    float odd[] = {NAN, INFINITY, -INFINITY, 0, -5000, 1e30f};
    for (int i = 0; i < 6; i++) for (int k = 0; k < 3; k++) {
        sound(x, 1, 10, 90, MERCHANT, 8); sound(x + 1, 2, k == 0 ? odd[i] : 10, k == 1 ? odd[i] : 90, MERCHANT, k == 2 ? odd[i] : 8);
        count_ships(SET_GHG, x, 2);
        for (int j = 0; j < 2; j++) CHECK(x[j].target.together >= 1 && x[j].target.together <= 2);
    }
    count_ships(SET_GHG, 0, 0);
}

int main(void) {
    // each set, one ship, stopped
    NEAR(range(SET_GHG, 0, 0), 20000, 1);
    NEAR(range(SET_KDB, 0, 0), 20000, 1);
    NEAR(range(SET_BALKON, 0, 0), 34000, 1);

    // full up to 3 knots, half at 6, a fifth at 9
    NEAR(range(SET_GHG, 3, 0), 20000, 1);
    NEAR(range(SET_GHG, 6, 0), 10000, 1);
    NEAR(range(SET_GHG, 9, 0), 4000, 1);
    NEAR(range(SET_KDB, 3, 0), 20000, 1);
    NEAR(range(SET_KDB, 6, 0), 10000, 1);
    NEAR(range(SET_KDB, 9, 0), 4000, 1);
    NEAR(range(SET_BALKON, 3, 0), 34000, 1);
    NEAR(range(SET_BALKON, 6, 0), 17000, 1);
    NEAR(range(SET_BALKON, 9, 0), 6800, 1);

    // between them: 4.5 kn is half a step past 3, 1 / (1 + 0.25); 12 kn is three steps, 1 / 10
    NEAR(speed_factor(4.5f), 0.8, 1e-5);
    NEAR(speed_factor(12), 0.1, 1e-5);
    // no jump at 3 knots, and never rising with speed
    NEAR(speed_factor(3.001f), 1, 1e-5);
    for (float v = 0; v < 40; v += 0.25f) CHECK(speed_factor(v + 0.25f) <= speed_factor(v));

    // blocked: silence whatever else applies
    for (int s = SET_NONE; s <= SET_BALKON; s++) for (float v = 0; v < 12; v += 3) CHECK(range(s, v, 1) == 0);
    // no known set: nothing to say
    CHECK(range(SET_NONE, 0, 0) == 0);

    // speeds that make no sense give a valid range
    CHECK(range(SET_GHG, NAN, 0) >= 0 && range(SET_GHG, NAN, 0) <= 34000);
    CHECK(range(SET_GHG, INFINITY, 0) == 0);
    NEAR(range(SET_GHG, -5, 0), 20000, 1);

    // the part's name decides the set: OAE's eight parts, and others
    CHECK(set_from_part("GHG") == SET_GHG);
    CHECK(set_from_part("GHG_2") == SET_GHG);
    CHECK(set_from_part("GHG_9") == SET_GHG);
    CHECK(set_from_part("KDB_top") == SET_KDB);
    CHECK(set_from_part("KDB_top_type9") == SET_KDB);
    CHECK(set_from_part("BalkonGerat") == SET_BALKON);
    CHECK(set_from_part("BalkonGerat_type9") == SET_BALKON);
    CHECK(set_from_part("BalkonGerat_type21") == SET_BALKON);
    CHECK(set_from_part("QC") == SET_NONE);
    CHECK(set_from_part("my GHG") == SET_NONE);
    CHECK(set_from_part("GH") == SET_NONE);
    CHECK(set_from_part("") == SET_NONE);
    CHECK(set_from_part(0) == SET_NONE);
    // the best set fitted: Balkongeraet, then KDB, then GHG
    enum set all[] = {SET_GHG, SET_BALKON, SET_NONE, SET_KDB}, two[] = {SET_NONE, SET_KDB, SET_GHG}, one[] = {SET_NONE, SET_GHG};
    CHECK(best_set(all, 4) == SET_BALKON);
    CHECK(best_set(two, 3) == SET_KDB);
    CHECK(best_set(one, 2) == SET_GHG);
    CHECK(best_set(one, 1) == SET_NONE);
    CHECK(best_set(0, 0) == SET_NONE);

    // smoothing over a few seconds: a jump from 0 to 8 kn is felt in part after a second, nearly whole after 20
    float v = 0;
    for (int i = 0; i < 10; i++) v = smooth_speed(v, 8, 0.1f);
    CHECK(v > 0.5 && v < 4);
    for (int i = 0; i < 190; i++) v = smooth_speed(v, 8, 0.1f);
    NEAR(v, 8, 0.2);
    // the same whatever the length of a frame, so time compression does not change it
    float a = 0, b = 0;
    for (int i = 0; i < 300; i++) a = smooth_speed(a, 8, 0.01f);
    for (int i = 0; i < 3; i++) b = smooth_speed(b, 8, 1);
    NEAR(a, b, 0.01);
    // a steady speed stays; no time passed, no change; a value that is not a number does not stick
    NEAR(smooth_speed(5, 5, 1), 5, 1e-6);
    NEAR(smooth_speed(5, 8, 0), 5, 1e-6);
    NEAR(smooth_speed(5, NAN, 1), 5, 1e-6);
    NEAR(smooth_speed(NAN, 5, 1), 5, 1e-6);
    NEAR(smooth_speed(5, 8, -1), 5, 1e-6);
    // the wheel turns by the sum of the sectors in this time: 56 degrees a second whatever the set, the mod's sectors and the game's own
    static const float sums[] = {280, 300, 320, 340, 360};
    for (int i = 0; i < 5; i++) NEAR(sums[i] / wheel_sweep(sums[i]), 56, 1e-3);
    NEAR(wheel_sweep(280), 5, 1e-5);  // the GHG's in OAE: 15 s, a third of it at the station
    CHECK(wheel_sweep(0) == 0 && wheel_sweep(-280) == 0 && wheel_sweep(NAN) == 0 && wheel_sweep(INFINITY) == 0);
    NEAR(sea_less() * 0.94, 8, 1e-4);  // the sea noise: 8 dB quieter
    wheel_tests();
    target_tests();
    water_tests();
    waves_tests();
    group_tests();
    sector_tests();
    torpedo_tests();
    together_tests();
    return DONE("hearing");
}
