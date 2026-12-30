// The KDB is the GHG with three improvements (spec, "The KDB"). build.sh runs this three times, twice with other figures for the GHG.
#include "hearing.h"
#include "check.h"
#ifndef RANGE_GHG
#define RANGE_GHG 20000.0f
#define WIDTH_GHG 6.0f
#define DEAF_GHG 20.0f
#endif
#define DB(x) (100 + (x) / 0.94)

// A ship as the game link hands it over. The bow and stern sectors apply, with what the set lets through.
static struct ship ship_at(enum set s, float distance, float bearing, float height, struct target t) {
    return (struct ship){distance, bearing, 100, 1, t, let_through(s, distance, bearing, height)};
}
static const struct target ten = {MERCHANT, 10, 0};  // heard to the base range
static float at(enum set s, float distance, float bearing, float height, float wheel) {
    struct listening l = {.set = s}; struct ship x = ship_at(s, distance, bearing, height, ten);
    return wheel_loudness(&l, wheel, &x);
}
// The crew's rule, as the game link applies it.
static int crew(enum set s, float distance, float bearing, float height) {
    struct listening l = {.set = s};
    return distance <= hearing_range(&l, &ten) && !(in_deaf_sector(s, bearing) && !(let_through(s, distance, bearing, height) > 0));
}

static void never_worse(void) {
    static const float km[] = {0, 0.03f, 0.1f, 0.5f, 1, 2, 2.4f, 2.6f, 2.99f, 3.01f, 4, 4.99f, 5.01f, 6, 6.99f, 7.01f, 9, 12, 15, 19, 19.9f, 23, 25, 35};
    static const float knots[] = {0, 3, 5, 9}, water[] = {0, 0.7f, 3}; static const struct target ships[] = {{MERCHANT, 3, 0}, {MERCHANT, 10, 0}, {WARSHIP, 8, 0}, {WARSHIP, 25, 0}, {MERCHANT, 8, 1}, {NO_SHIP, 0, 0}};
    for (int own = 0; own < 4; own++) for (int w = 0; w < 3; w++) for (int blocked = 0; blocked < 2; blocked++) for (int k = 0; k < 6; k++) {
        struct listening g = {SET_GHG, knots[own], blocked, water[w], 0}, d = {SET_KDB, knots[own], blocked, water[w], 0};
        CHECK(hearing_range(&d, ships + k) == hearing_range(&g, ships + k));
        for (int i = 0; i < 22; i++) for (float b = 0; b < 360; b += 2.5f) for (float h = -90; h <= 90; h += 22.5f) {
            struct ship x = ship_at(SET_GHG, km[i] * 1000, b, h, ships[k]), y = ship_at(SET_KDB, km[i] * 1000, b, h, ships[k]);
            float ghg = wheel_loudness(&g, b, &x), kdb = wheel_loudness(&d, b, &y);
            if (kdb < ghg) { CHECK(kdb >= ghg); return; }
            // beyond every improvement the two are the same, wherever the wheel points
            if (km[i] > 7 && h <= 45) for (float turn = 0; turn < 360; turn += 45) if (wheel_loudness(&g, b + turn, &x) != wheel_loudness(&d, b + turn, &y)) { CHECK(!"the same"); return; }
            // out of range, or blocked: silent, also ahead and overhead
            if (blocked || km[i] * 1000 >= hearing_range(&g, ships + k)) if (kdb != 0) { CHECK(kdb == 0); return; }
        }
    }
    checks++;  // the loops above only count what fails
    for (float m = 0; m < 40000; m += 100) for (float b = 0; b < 360; b += 5) for (float h = 0; h <= 90; h += 15) if (crew(SET_GHG, m, b, h) && !crew(SET_KDB, m, b, h)) { CHECK(!"the crew hears it"); return; }
    checks++;
}

// How far off the bearing the ship is as loud as at one GHG width with the GHG: the maximum's own width, by looking for it.
static float width(enum set s, float distance) {
    float far = at(s, distance, 90, 0, 90) - 4.8669f / 0.94f, a = 0;  // one width off costs 4.8669 dB
    while (a < 60 && at(s, distance, 90, 0, 90 + a) > far) a += 0.002f;
    return a - atan2f(50, distance) * 57.29578f;
}
static void sharper(void) {
    float near = WIDTH_GHG < 3 ? WIDTH_GHG : 3;
    NEAR(width(SET_KDB, 500), near, 0.02);
    NEAR(width(SET_KDB, 4990), near, 0.02);
    NEAR(width(SET_KDB, 5010), near + (WIDTH_GHG - near) * 0.005, 0.02);
    NEAR(width(SET_KDB, 5500), near + (WIDTH_GHG - near) * 0.25, 0.02);
    NEAR(width(SET_KDB, 6000), near + (WIDTH_GHG - near) * 0.5, 0.02);
    NEAR(width(SET_KDB, 6990), WIDTH_GHG - (WIDTH_GHG - near) * 0.005, 0.02);
    NEAR(width(SET_KDB, 7010), WIDTH_GHG, 0.02);
    NEAR(width(SET_GHG, 500), WIDTH_GHG, 0.02);
    for (float m = 200; m < 12000; m += 200) CHECK(width(SET_KDB, m) <= width(SET_GHG, m) + 0.005);
    // kilometres, not a share of the range: the same at 5 knots own speed, for a slow ship and in rough water
    struct listening l = {SET_KDB, 5, 0, 1, 0}; struct ship x = ship_at(SET_KDB, 2000, 90, 0, (struct target){MERCHANT, 7, 0});
    float half = atan2f(50, 2000) * 57.29578f;
    NEAR(wheel_loudness(&l, 90, &x) - wheel_loudness(&l, 90 + half + near, &x), 4.8669 / 0.94, 0.02);
}

static void ahead(void) {
    float full = DB(-20 * 2000 / RANGE_GHG);
    for (float b = -DEAF_GHG + 1; b < DEAF_GHG; b += 1) {
        // the crew: a hard limit at 3 km
        CHECK(crew(SET_KDB, 2999, b, 0) && !crew(SET_KDB, 3001, b, 0) && !crew(SET_KDB, 5000, b, 0) && !crew(SET_GHG, 2000, b, 0));
        // the wheel: silent up to there, half the sound (6.02 dB) at 2.75 km, all of it from 2.5 km. As loud as abeam
        CHECK(at(SET_KDB, 3001, b, 0, b) == 0 && at(SET_KDB, 5000, b, 0, b) == 0 && at(SET_GHG, 2000, b, 0, b) == 0);
        CHECK(at(SET_KDB, 2999, b, 0, b) > 0 && at(SET_KDB, 2999, b, 0, b) < 55);
        NEAR(at(SET_KDB, 2750, b, 0, b), at(SET_KDB, 2750, 90, 0, 90) - 6.0206 / 0.94, 0.02);
        NEAR(at(SET_KDB, 2500, b, 0, b), at(SET_KDB, 2500, 90, 0, 90), 0.001);
        NEAR(at(SET_KDB, 2000, b, 0, b), full, 0.02);
        NEAR(at(SET_KDB, 2000, b, 0, b + 180), full - 10 / 0.94, 0.02);  // all round, too
        // astern: nothing, however close
        CHECK(!crew(SET_KDB, 100, 180 + b, 0) && at(SET_KDB, 100, 180 + b, 0, 180 + b) == 0 && at(SET_KDB, 2000, 180 + b, 0, 180 + b) == 0);
        CHECK(!crew(SET_KDB, 100, 180 + b, 44.9f));
    }
    // across the edge of the sector a near ship keeps its loudness, a far one behaves as with the GHG
    for (float b = 0; b <= 90; b += 0.5f) {
        NEAR(at(SET_KDB, 2000, b, 0, b), full, 0.02);
        CHECK(at(SET_KDB, 6000, b, 0, b) == at(SET_GHG, 6000, b, 0, b));
    }
    // a slow ship beyond its own range stays unheard: a merchant at 2 kn reaches 1.5 x 0.04 / 0.54 = 0.1111 of the base
    struct listening l = {.set = SET_KDB}; struct target slow = {MERCHANT, 2, 0};
    struct ship x = ship_at(SET_KDB, 0.12f * RANGE_GHG, 0, 0, slow);
    CHECK(x.let_through > 0 && wheel_loudness(&l, 0, &x) == 0 && x.distance > hearing_range(&l, &slow));
    // the station's target: a ship close ahead with the KDB, none with the GHG
    float v; x = ship_at(SET_KDB, 2000, 3, 0, ten);
    CHECK(hear_at_wheel(&l, 3, &x, 1, 0, &v) == 0);
    l.set = SET_GHG; x = ship_at(SET_GHG, 2000, 3, 0, ten);
    CHECK(hear_at_wheel(&l, 3, &x, 1, 0, &v) == -1 && v == 0);
}

static void overhead(void) {
    for (float b = 0; b < 360; b += 1) {
        float open = at(SET_KDB, 100, 90, 0, 90);
        // the crew: more than 45 deg up, on every bearing. The wheel: half the sound at 47.5, all of it from 50
        CHECK(crew(SET_KDB, 100, b, 45.1f) && crew(SET_KDB, 100, b, 90) && at(SET_KDB, 100, b, 45.1f, b) > 0);
        NEAR(at(SET_KDB, 100, b, 50, b), open, 0.001);
        NEAR(at(SET_KDB, 100, b, 90, b + 180), at(SET_KDB, 100, 90, 0, 270), 0.001);
        if (in_deaf_sector(SET_KDB, b) && b > 90 && b < 270) {
            CHECK(!crew(SET_KDB, 100, b, 44.9f) && at(SET_KDB, 100, b, 44.9f, b) == 0 && at(SET_KDB, 100, b, 45, b) == 0);
            NEAR(at(SET_KDB, 100, b, 47.5f, b), open - 6.0206 / 0.94, 0.02);
            CHECK(!crew(SET_KDB, 100, b, -80) && at(SET_KDB, 100, b, -80, b) == 0);  // below the boat is not overhead
            CHECK(!crew(SET_GHG, 100, b, 80) && at(SET_GHG, 100, b, 80, b) == 0);
        }
    }
}

// Ships together (spec, "Range"). The KDB hears all that the GHG hears and some more, so no ship is heard less far. Its own distances,
// 3 km ahead and the width up to 5 km, stay as they are however many ships there are.
static void convoy(void) {
    static struct ship x[60], y[60]; unsigned dice = 1, more = 0;
    struct listening g = {.set = SET_GHG}, d = {.set = SET_KDB};
#define ROLL(n) ((dice = dice * 1103515245 + 12345) >> 16) % (n)
    for (int round = 0; round < 400; round++) {
        int n = 2 + ROLL(58), first = ROLL(360), spread = 5 + ROLL(90), near = 100 + ROLL(9000);
        for (int i = 0; i < n; i++) {
            float distance = near + ROLL(4000), bearing = first + ROLL(spread * 10) / 10.0f, height = ROLL(9) ? 0 : ROLL(90);
            int merchant = ROLL(3); struct target t = {merchant ? MERCHANT : WARSHIP, 0, 0}; t.speed_kn = 2 + ROLL(20);
            x[i] = ship_at(SET_GHG, distance, bearing, height, t); y[i] = ship_at(SET_KDB, distance, bearing, height, t);
            x[i].ship = y[i].ship = i + 1;
        }
        count_ships(SET_GHG, x, n); count_ships(SET_KDB, y, n);
        for (int i = 0; i < n; i++) {
            float a = hearing_range(&g, &x[i].target), b = hearing_range(&d, &y[i].target);
            CHECK(b >= a && b <= 34000);
            more += b > a + 1;
            CHECK(wheel_loudness(&d, y[i].bearing, y + i) >= wheel_loudness(&g, x[i].bearing, x + i));  // each ship by itself, before the limit
        }
    }
    CHECK(more > 100);  // a ship let through ahead counts for its neighbours
    // twenty ships dead ahead, just beyond 3 km: silent as one is; and abeam at 4 km the maximum is as wide as for one
    for (int i = 0; i < 20; i++) { x[i] = ship_at(SET_KDB, 3010, 2, 0, ten); y[i] = ship_at(SET_KDB, 4000, 90, 0, ten); x[i].ship = y[i].ship = i + 1; }
    struct ship one = y[0];
    count_ships(SET_KDB, x, 20); count_ships(SET_KDB, y, 20);
    for (float w = 0; w < 360; w += 5) CHECK(wheel_loudness(&d, w, x) == 0);
    NEAR(y[0].target.together, 20, 0.001);
    for (float off = 0; off < 40; off += 1) NEAR(wheel_loudness(&d, 90 + off, y) - wheel_loudness(&d, 90, y), wheel_loudness(&d, 90 + off, &one) - wheel_loudness(&d, 90, &one), 0.01);
    CHECK(let_through(SET_KDB, 3010, 2, 0) == 0);
}

int main(void) {
    struct listening l = {.set = SET_KDB};
    NEAR(hearing_range(&l, 0), RANGE_GHG, 1);  // it follows the GHG's figures
    for (float b = 0; b < 360; b += 0.25f) {
        float x = b > 180 ? 360 - b : b;
        CHECK(in_deaf_sector(SET_KDB, b) == (x < DEAF_GHG || x > 180 - DEAF_GHG) && in_deaf_sector(SET_KDB, b) == in_deaf_sector(SET_GHG, b));
    }
    float a[4];  // the operator's sweep goes all round, or the crew would never find a ship that is let through
    CHECK(swept_sectors(SET_KDB, a) && a[0] == 0 && a[1] == 180 && a[2] == 180 && a[3] == 360);
    never_worse();
    sharper();
    ahead();
    overhead();
    convoy();
    // values that make no sense let nothing through
    CHECK(let_through(SET_KDB, NAN, NAN, NAN) == 0 && let_through(SET_KDB, 9000, 0, NAN) == 0 && let_through(SET_KDB, NAN, 0, 0) == 0);
    CHECK(let_through(SET_KDB, INFINITY, INFINITY, -INFINITY) == 0);
    return DONE("KDB");
}
