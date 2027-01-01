// Expected values are worked out by hand from the table and rules of the spec, not from the code.
#include "estimate.h"
#include "check.h"
#include <stdio.h>
#include <string.h>

static const float steps[][2] = {{1000, 50}, {2000, 100}, {4000, 200}, {9000, 500}, {12000, 1000}, {1e9f, 2000}};  // up to, step
static float step_at(float r) { int i = 0; while (r > steps[i][0]) i++; return steps[i][1]; }

static void table_tests(void) {
    // distance, at most off by, and the answers with the error at -1 and +1
    static const float t[][4] = {{500, 27.5f, 450, 550}, {1000, 60, 950, 1100}, {2000, 140, 1900, 2200}, {5000, 500, 4500, 5500},
                                 {10000, 1500, 8500, 12000}, {20000, 5000, 16000, 26000}, {34000, 13260, 20000, 34000}};
    for (int i = 0; i < 7; i++) {
        NEAR(largest_error(t[i][0]), t[i][1], 0.01);
        NEAR(range_estimate(t[i][0], -1), t[i][2], 0);
        NEAR(range_estimate(t[i][0], 1), t[i][3], 0);
    }
    float before = 0;
    for (float d = 1; d <= 60000; d += 7) { float s = largest_error(d) / d; CHECK(s >= before - 1e-6f); before = s; }
}

static void rounding_tests(void) {
    // halves go up, the steps go by the estimate
    NEAR(range_estimate(24.9f, 0), 0, 0);
    NEAR(range_estimate(25, 0), 50, 0);
    NEAR(range_estimate(974.9f, 0), 950, 0);
    NEAR(range_estimate(975, 0), 1000, 0);
    NEAR(range_estimate(1049, 0), 1000, 0);
    NEAR(range_estimate(1050, 0), 1100, 0);
    NEAR(range_estimate(2100, 0), 2200, 0);
    NEAR(range_estimate(4250, 0), 4500, 0);
    NEAR(range_estimate(9500, 0), 10000, 0);
    NEAR(range_estimate(13000, 0), 14000, 0);
    int bad_step = 0, bad_range = 0, bad_error = 0, rises = 0, close = 0;
    for (float e = -1; e <= 1.0001f; e += 0.05f) {
        float before = 0;
        for (float d = 0; d <= 60000; d += 3) {
            float r = range_estimate(d, e);
            // a step's borders are multiples of the steps on both sides
            if (fmodf(r, step_at(r)) != 0) bad_step++;
            if (!(r >= 0 && r <= 34000)) bad_range++;
            if (d <= 34000 && fabsf(r - d) > largest_error(d) + step_at(d + largest_error(d)) / 2 + 0.01f) bad_error++;
            if (d <= 1000 && fabsf(r - d) > 110.01f) close++;
            if (r < before) rises++;  // the same as an answer that rises while the ship comes nearer
            before = r;
        }
    }
    CHECK(!bad_step); CHECK(!bad_range); CHECK(!bad_error); CHECK(!rises); CHECK(!close);
}

static void nonsense_tests(void) {
    NEAR(range_estimate(0, 1), 0, 0);
    NEAR(range_estimate(-5, 1), 0, 0);
    NEAR(range_estimate(NAN, 1), 0, 0);
    NEAR(range_estimate(-INFINITY, 1), 0, 0);
    NEAR(range_estimate(INFINITY, 0), 34000, 0);
    NEAR(range_estimate(1e30f, -1), 20000, 0);
    NEAR(range_estimate(1000, NAN), 1000, 0);
    NEAR(range_estimate(1000, INFINITY), 1100, 0);
    NEAR(range_estimate(1000, -INFINITY), 950, 0);
    NEAR(largest_error(NAN), 0, 0);
    NEAR(largest_error(-1), 0, 0);
    double odd[] = {NAN, INFINITY, -INFINITY, 1e300, -1e300, -1, 0, 1e11};
    for (int i = 0; i < 8; i++) { float e = ship_error(7, odd[i]); CHECK(e >= -1 && e <= 1); }
    CHECK(ship_identity(3, 0, 0) == ship_identity(3, 0, 0));
}

static void number_tests(void) {
    enum { N = 20000 };
    static float all[N];
    int tenth[10] = {0}, outside = 0, steep = 0, fixed_moves = 0;
    double sum = 0, near = 0, sum_all = 0, neighbours = 0;
    for (int i = 0; i < N; i++) {
        char name[32]; snprintf(name, sizeof name, "Ship#%d", i % 50);  // as in the game: ids one after the other, names that repeat
        unsigned who = ship_identity(i, i % 7 ? "M22A" : "KDTribal", name);
        float f = all[i] = fixed_error(who);
        sum += f; near += f * f; if (i) neighbours += f * all[i - 1];
        int k = (int)((f + 1) * 5); tenth[k > 9 ? 9 : k < 0 ? 0 : k]++;
        double at = 1e6 + i * 977.0;
        float e = ship_error(who, at), later = ship_error(who, at + 60);
        sum_all += e;
        if (!(f >= -1 && f <= 1 && e >= -1 && e <= 1)) outside++;
        // two thirds never change, so the number stays within a third of it
        if (fabsf(e - 2 / 3.f * f) > 1 / 3.f + 1e-5f) fixed_moves++;
        // over 600 s the drift moves by 2 at most, 1.5 times as fast in the middle: 2 x 1.5 x 60 / 600 / 3 = 0.1 in a minute
        if (fabsf(later - e) > 0.1001f) steep++;
    }
    CHECK(!outside); CHECK(!fixed_moves); CHECK(!steep);
    // an even spread has mean 0 (four standard errors: 4 x 0.577 / 141 = 0.016), mean square 1/3, and 2,000 in each tenth (4 x 42)
    NEAR(sum / N, 0, 0.0164); NEAR(sum_all / N, 0, 0.0164); NEAR(near / N, 1 / 3.0, 0.01); NEAR(neighbours / N, 0, 0.01);
    for (int i = 0; i < 10; i++) NEAR(tenth[i], 2000, 170);
    // the drift does move, and has forgotten where it was after a few steps: the average of many answers over time keeps the fixed part
    unsigned who = ship_identity(5, "M22A", "S1"); float low = 1, high = -1; double mean = 0;
    for (int i = 0; i < 6000; i++) { float e = ship_error(who, i * 60.0); low = fminf(low, e); high = fmaxf(high, e); mean += e / 6000; }
    CHECK(high - low > 0.5f); CHECK(high - low <= 2 / 3.f + 1e-5f); NEAR(mean, 2 / 3.f * fixed_error(who), 0.05);
    // who it is decides: the id, the type and the name each count, and the same three always give the same
    CHECK(ship_identity(1, "a", "b") == ship_identity(1, "a", "b"));
    CHECK(ship_identity(1, "a", "b") != ship_identity(2, "a", "b"));
    CHECK(ship_identity(1, "a", "b") != ship_identity(1, "a", "c"));
    CHECK(ship_identity(1, "ab", "c") != ship_identity(1, "a", "bc"));
}

// 20 questions within a minute about a ship at a steady distance: at most two neighbouring figures, for any ship and distance
static void asking_again_tests(void) {
    int bad = 0;
    for (int s = 0; s < 400; s++) for (float d = 700; d < 34000; d *= 1.13f) {
        unsigned who = ship_identity(s, "M22A", "S");
        float low = 1e9f, high = 0;
        for (int i = 0; i < 20; i++) { float r = range_estimate(d, ship_error(who, 5000 + 37 * s + 3 * i)); low = fminf(low, r); high = fmaxf(high, r); }
        if (high - low > step_at(high)) bad++;
    }
    CHECK(!bad);
}

int main(void) {
    table_tests();
    rounding_tests();
    nonsense_tests();
    number_tests();
    asking_again_tests();
    return DONE("estimate");
}
