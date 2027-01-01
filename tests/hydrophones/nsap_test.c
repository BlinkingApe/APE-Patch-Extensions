// Finding and reading the water, without the game. NSAP: lacking a value, not ready, at work, senseless, there but not loaded; without it the game's waves.
// The game link is taken in as source, so that its own routines are tested. Nothing here touches an address of the game.
#include <windows.h>
static DWORD clock_ms = 1000;
static DWORD fake_clock(void) { return clock_ms; }
#define GetTickCount fake_clock
static HMODULE game_sim;  // stands for sh3sim.act, 0: the real answer
static HMODULE WINAPI fake_module(const char *name) { return game_sim && !strcmp(name, "sh3sim.act") ? game_sim : GetModuleHandleA(name); }
#define GetModuleHandleA fake_module
#include "game.c"
#undef NEAR
#include "check.h"

// A stand-in for sh3sim.act: the places the mod compares, the factor and the sea.
static u8 sim[0x46000], sea[0x1000];
static void set_sim(void) {
    for (unsigned i = 0; i < sizeof sea_places / sizeof *sea_places; i++) memcpy(sim + sea_places[i].at, sea_places[i].bytes, sea_places[i].n);
    for (unsigned i = 0; i < sizeof sea_values / sizeof *sea_values; i++) AT(u8 *, sim, sea_values[i].at) = sim + sea_values[i].to;
    AT(u8 *, sim, SEA) = 0; AT(float, sim, WAVES_FACTOR) = 1 / 0.75f; AT(float, sea, ROUGHNESS) = 1;
}
static int says(const char *why, const char *part);
static void waves_tests(void) {
    // which source: a file that is not loaded means that something is broken, a folder of that name does not count
    char path[MAX_PATH + 20];
    GetModuleFileNameA(0, path, MAX_PATH);
    strcpy(strrchr(path, '\\') + 1, NSAP);
    DeleteFileA(path); RemoveDirectoryA(path);
    CHECK(says(find_water(), "sh3sim.act is not there"));
    FILE *f = fopen(path, "wb"); CHECK(f != 0); if (f) fclose(f);
    CHECK(says(find_water(), "NSAP (sh5.act) is there but not loaded"));
    DeleteFileA(path); CreateDirectoryA(path, 0);
    CHECK(says(find_water(), "sh3sim.act is not there"));
    RemoveDirectoryA(path);
    CHECK(waves.sim == 0);

    // every place and value is compared, and named without its address
    set_sim();
    for (unsigned i = 0; i < 5; i++) {
        u8 *x = sim + (i < 3 ? sea_places[i].at : sea_values[i - 3].at);
        *x ^= 1;
        CHECK(says(find_waves(sim), i < 3 ? sea_places[i].what : "the sea's values") && waves.sim == 0);
        *x ^= 1;
    }
    CHECK(find_waves(sim) == 0);

    // no sea yet: no effect, and no end either while the game is paused; then the first second, then the sea as it is
    layer_effect = surface_effect = 0;
    CHECK(read_water(0.1f) == 0 && surface_effect == 0 && waves.s == 0);
    AT(u8 *, sim, SEA) = sea;
    static u8 was[sizeof sim]; memcpy(was, sim, sizeof sim);
    for (int i = 0; i < 9; i++) CHECK(read_water(0.1f) == 0 && surface_effect == 0);
    AT(float, sea, ROUGHNESS) = 0.55f;
    for (int i = 0; i < 30; i++) CHECK(read_water(0.1f) == 0);
    NEAR(surface_effect, 0.55 * 0.55 / 0.75 / 0.75, 1e-4);
    CHECK(layer_effect == 0 && strstr(describe_water(), "layer effect 0.0000, near-surface effect 0.5378, there is no layer"));
    float before = waves.s;
    CHECK(read_water(0) == 0 && waves.s == before);          // paused
    AT(float, sim, WAVES_FACTOR) = 1 / 0.95f;                  // the game's own figure, whatever a mod has made of it
    CHECK(read_water(0.1f) == 0); NEAR(surface_effect, 0.55 * 0.55 / 0.95 / 0.95, 1e-4);
    AT(float, sim, WAVES_FACTOR) = 0;
    CHECK(read_water(0.1f) == 0 && surface_effect == 0);
    AT(float, sim, WAVES_FACTOR) = 1 / 0.75f;
    CHECK(!memcmp(was, sim, sizeof sim) && AT(float, sea, ROUGHNESS) == 0.55f);  // only read
    // the game clears the sea between missions: the last values stay
    CHECK(read_water(0.1f) == 0); before = surface_effect;
    AT(u8 *, sim, SEA) = 0; CHECK(read_water(0.1f) == 0 && surface_effect == before); AT(u8 *, sim, SEA) = sea;

    static const float odd[] = {NAN, INFINITY, -INFINITY, 1e9f};
    for (int i = 0; i < 4; i++) {
        waves.s = 0; waves.roughness = 0; AT(float, sea, ROUGHNESS) = odd[i];
        const char *why = 0;
        for (int k = 0; k < 20 && !why; k++) why = read_water(0.1f);
        CHECK(says(why, "the values of the game's sea make no sense"));
    }
    AT(u8 *, sim, SEA) = 0;
    const char *why = 0;
    for (int k = 0; k < 700 && !why; k++) { clock_ms += 100; why = read_water(0.1f); }
    CHECK(says(why, "the game's sea does not work out its values"));
}

static int says(const char *why, const char *part) { return why && strstr(why, part); }

int main(void) {
    HMODULE m = LoadLibraryA("build/lacking/sh5.act");
    CHECK(m != 0);
    CHECK(says(find_water(), "does not have the value CalcEffectHydroThermalLayers"));  // broken: not the other source
    CHECK(waves.sim == 0);
    FreeLibrary(m);
    CHECK(says(find_water(), "sh3sim.act is not there"));

    m = LoadLibraryA("build/whole/sh5.act");
    CHECK(m != 0);
    CHECK(find_water() == 0 && waves.sim == 0);
    if (!m || !water.layer) return DONE("nsap");
    float *layer = (float *)water.layer, *surface = (float *)water.near_surface;
    void **works = (void **)water.works;

    // with the game's own waves there as well, and different: NSAP alone counts. First where they cannot even be read, then at work
    float a_depth = 25;
    *layer = 1.5f; *surface = 0.25f; *works = &a_depth;
    game_sim = (HMODULE)VirtualAlloc(0, sizeof sim, MEM_RESERVE | MEM_COMMIT, PAGE_NOACCESS); CHECK(game_sim != 0);
    memset(&water, 0, sizeof water);
    CHECK(find_water() == 0 && waves.sim == 0 && water.layer == layer && water.near_surface == surface && !strcmp(water.whose, "NSAP (sh5.act)"));
    CHECK(read_water(0.1f) == 0 && layer_effect == 1.5f && surface_effect == 0.25f);
    set_sim(); AT(u8 *, sim, SEA) = sea; game_sim = (HMODULE)sim;
    CHECK(find_water() == 0 && waves.sim == 0);
    for (int i = 0; i < 40; i++) CHECK(read_water(0.1f) == 0 && layer_effect == 1.5f && surface_effect == 0.25f && waves.s == 0);
    game_sim = 0; layer_effect = surface_effect = *layer = *surface = 0; *works = 0; AT(u8 *, sim, SEA) = 0;

    // not ready: no effect, and nothing it holds by then is used. A pause of the program counts as a quarter second at most
    *layer = NAN;
    CHECK(read_water(0.02f) == 0);
    clock_ms += 600000;
    CHECK(read_water(0.02f) == 0);
    CHECK(layer_effect == 0 && surface_effect == 0);
    // the game is paused: the time does not count
    for (int i = 0; i < 400; i++) { clock_ms += 100; CHECK(read_water(0) == 0); }
    // 30 seconds under way without a result
    const char *why = 0;
    int ms = 250;
    while (!why && ms < 60000) { clock_ms += 100; ms += 100; why = read_water(0.1f); }
    CHECK(says(why, "does not work out its values"));
    CHECK(ms > 30000 && ms <= 30200);

    // at work: the values as they are, and only read
    float depth = 60;
    *works = &depth; *layer = 1.2f; *surface = 0.3f;
    CHECK(read_water(0.02f) == 0);
    CHECK(layer_effect == 1.2f && surface_effect == 0.3f);
    CHECK(*layer == 1.2f && *surface == 0.3f && *works == &depth && depth == 60);
    *layer = 0; *surface = 0;
    CHECK(read_water(0.02f) == 0);
    CHECK(water_factor(layer_effect, surface_effect) == 1);

    float odd[] = {NAN, INFINITY, -INFINITY, 1960, -1e30f};
    for (int i = 0; i < 5; i++) {
        *layer = odd[i]; *surface = 0;
        CHECK(says(read_water(0.02f), "make no sense"));
        *layer = 0; *surface = odd[i];
        CHECK(says(read_water(0.02f), "make no sense"));
    }
    *layer = *surface = 0; CHECK(read_water(0.02f) == 0);
    FreeLibrary(m);
    waves_tests();
    return DONE("nsap");
}
