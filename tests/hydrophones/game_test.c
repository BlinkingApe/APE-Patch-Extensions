// The game link without the game: Uboot Hydrophones in the folder, other nations' submarines, and what the log gives away.
// The game link is taken in as source. A stand-in for the few places it reads lies where the game would be.
extern unsigned char game_room[0x200000];  // game_room.c
#include "game.c"
#undef NEAR
#include "check.h"
#include <stdlib.h>

// ---- A scene: objects, and what the game finds at them ----------------------------------------------------------------------

struct object { u8 raw[0x100]; u8 *record, *unit, *sounds, *torpedo; };  // raw: +0x20 its owner (here itself), +0x2c its parent
static u8 *THISCALL find_record(void *owner, void *unused, unsigned id, unsigned class_id, int flag) {
    static u8 holder[0x40];
    AT(u8 *, holder, 0x28) = ((struct object *)owner)->record;
    return id == 0xa667529f && class_id == 0x7c5c6cff && ((struct object *)owner)->record ? holder : 0;
}
static u8 *THISCALL find_unit(void *object, void *unused, unsigned id, unsigned class_id, int flag, int up) {
    struct object *o = object;
    return class_id == UNIT ? o->unit : class_id == SUBMARINE_SOUNDS ? o->sounds : class_id == TORPEDO ? o->torpedo : 0;
}
static u8 *set_in_slot;
static u8 *THISCALL in_first_slot(void *slot, void *unused) { return (u8 *)slot == boat + 0x40 ? set_in_slot : 0; }
static u8 *asked, a_contact[0x130];
static u8 *THISCALL find_contact(void *contacts, void *unused, u8 *record) { asked = record; return a_contact; }
static void THISCALL set_volume(void *voice, void *unused, float loudness) { AT(float, voice, 0x10) = loudness; }

struct source { u8 raw[0x100], voice[0x300], node[0x10]; };
static void *voice_routines[0x20];
static void add(struct source *s, struct object *at) {
    AT(void *, s->raw, 0x2c) = at; AT(void *, s->raw, 0x88) = s->voice; AT(float, s->raw, 0x90) = 100;
    strcpy((char *)s->raw + SOUND_NAME, "hyd");  // fires and explosions have that name too
    AT(void *, s->voice, 0) = voice_routines;
    AT(void *, s->node, 0xc) = s->raw; AT(u8 *, s->node, 4) = AT(u8 *, sound, SOURCES); AT(u8 *, sound, SOURCES) = s->node;
}
static float heard(struct source *s) { return AT(u8, s->raw, 0x8c) ? AT(float, s->voice, 0x10) : 0; }
static void place(struct object *o, struct object *parent, float km, float bearing) {
    AT(void *, o->raw, 0x20) = o; AT(void *, o->raw, PARENT) = parent;
    AT(float, o->raw, 0x90) = km * 100 * sinf(bearing / 57.29578f); AT(float, o->raw, 0x98) = km * 100 * cosf(bearing / 57.29578f);
    AT(float, o->raw, 0x8c) = 1;
}
struct vessel { struct object whole, inside, engine, fire; u8 record[0x100], unit[0x400], propeller[0x20], sounds[0x100]; struct source engine_sound, fire_sound; };
static void set_vessel(struct vessel *v, int type, float km, float bearing, float kn, int turning) {
    place(&v->whole, 0, km, bearing); place(&v->inside, &v->whole, km, bearing); place(&v->engine, &v->inside, km, bearing); place(&v->fire, &v->inside, km, bearing);
    v->whole.record = v->record; v->whole.unit = v->unit;
    AT(int, v->record, UNIT_TYPE) = type; AT(void *, v->record, RECORD_OBJECT) = &v->whole;
    AT(float, v->unit, SPEED_AHEAD) = kn / KNOTS; AT(void *, v->unit, PROPELLERS) = v->propeller; AT(int, v->unit, PROPELLER_COUNT) = 1;
    AT(void *, v->unit, SCENE) = &v->whole; AT(float, v->propeller, 0xc) = turning ? 10 : 0;
}
static void add_submarine(struct vessel *v) {
    v->whole.sounds = v->sounds; AT(void *, v->sounds, ENGINE_SOUND) = v->engine_sound.raw;
    add(&v->engine_sound, &v->engine);
}

static struct vessel own, sub, destroyer;
static u8 station[0x40], wheel[0x100], sensor[0x100], mission[0x40], own_sensors[0x300];

static void turn(float to) { AT(float, wheel, 0x5c) = to; now += 1; set_loudness(wheel); point_station(station); }

static void submarine_tests(void) {
    sound = calloc(1, 0x10000);
    AT(FindUnit, sound, FIND_UNIT) = find_unit; AT(int, sound, SOUND_MODE) = AT_STATION; AT(float, sound, KNOB) = 1;
    AT(FindById, FIND_BY_ID, 0) = find_record; AT(InSlot, SENSOR_IN_SLOT, 0) = in_first_slot;
    *(u8 *)FIND_CONTACT = 0xe9; AT(int, FIND_CONTACT, 1) = (int)((u8 *)find_contact - (u8 *)(FIND_CONTACT + 5));
    AT(void *, CONTACTS, 0) = a_contact; AT(void *, MISSION, 0) = mission; AT(void *, mission, 0x20) = station;
    voice_routines[0x48 / 4] = set_volume;
    boat = own_sensors; hull = own.unit; set_in_slot = sensor; state = ON; speed_kn = 0;
    fitted[0] = best = SET_GHG; best_slot = 0;
    AT(float, sensor, LOWEST) = -300; AT(float, sensor, HIGHEST) = -8; AT(float, sensor, HEIGHT) = -20;
    AT(void *, station, WHEEL) = wheel; AT(void *, station, BOAT) = boat; AT(u8, station, MANNED) = 1;
    AT(void *, wheel, 0x2c) = &own.whole; AT(u8, wheel, 0x78) = 1;
    set_vessel(&own, 200, 0, 0, 4, 1); add_submarine(&own);

    // whose sound is it?
    u8 *object = 0;
    set_vessel(&sub, 200, 9, 100, 3, 1); add_submarine(&sub); add(&sub.fire_sound, &sub.fire);
    set_vessel(&destroyer, 4, 9, 250, 3, 1); add(&destroyer.engine_sound, &destroyer.whole);
    CHECK(record_of(sub.engine_sound.raw, &object) == sub.record && object == (u8 *)&sub.whole);
    CHECK(record_of(destroyer.engine_sound.raw, &object) == destroyer.record && object == (u8 *)&destroyer.whole);
    CHECK(record_of(own.engine_sound.raw, &object) == 0);   // the player's own boat is no ship
    CHECK(record_of(sub.fire_sound.raw, &object) == 0);     // a fire on board is no engine

    // far beyond the range of a warship at 3 knots, which is 2.3 km: silent, like the destroyer. The fire is a sound of no ship
    turn(100);
    CHECK(heard(&sub.engine_sound) == 0 && heard(&destroyer.engine_sound) == 0 && heard(&sub.fire_sound) > 0);
    CHECK(AT(u8 *, wheel, 0x74) == 0 && AT(u8 *, station, STATION_SHIP) == 0);
    CHECK(AT(u8, own.engine_sound.raw, 0x8c) == 0);         // left as the game had it
    CHECK(groups.n == 2);

    // each type of submarine is as loud as a warship at the same place and speed, near and far
    for (int type = 200; type <= 203; type++) for (int kn = 0; kn <= 15; kn += 3) for (float km = 0.5f; km < 22; km += 1.5f) {
        set_vessel(&sub, type, km, 100, kn, kn > 0); set_vessel(&destroyer, 4, km, 250, kn, kn > 0);
        turn(100); float a = heard(&sub.engine_sound); u8 *to = AT(u8 *, wheel, 0x74), *said = AT(u8 *, station, STATION_SHIP);
        AT(u8 *, station, STATION_SHIP) = 0; turn(250);
        NEAR(a, heard(&destroyer.engine_sound), 0.01);
        float x = kn / 15.0f, range = 20 * 1.5f * x * x / (x * x + 0.5f);
        CHECK((a > 0) == (km < range) || fabsf(km - range) < 0.3f);
        CHECK(to == (a > 0 ? sub.engine_sound.raw : 0) && said == (a > 0 ? sub.record : 0));
        CHECK(AT(u8 *, station, STATION_SHIP) == 0);         // the destroyer is the game's own to find
    }
    // propellers still, though it glides on
    set_vessel(&sub, 200, 1, 100, 4, 0); turn(100);
    CHECK(heard(&sub.engine_sound) == 0);

    // the range orders get the submarine and its contact, only while the player listens
    set_vessel(&sub, 200, 1, 100, 6, 1); asked = 0; turn(100);
    CHECK(AT(u8 *, station, STATION_SHIP) == sub.record && AT(u8 *, station, STATION_CONTACT) == a_contact && asked == sub.record);
    AT(u8, station, MANNED) = 0; AT(u8 *, station, STATION_SHIP) = 0; point_station(station);
    CHECK(AT(u8 *, station, STATION_SHIP) == 0);
    AT(u8, station, MANNED) = 1;
    // its sound is gone since the wheel's last turn
    AT(u8 *, sound, SOURCES) = destroyer.engine_sound.node; AT(u8 *, destroyer.engine_sound.node, 4) = 0; point_station(station);
    CHECK(target_record(&object) == 0 && AT(u8 *, station, STATION_SHIP) == 0);

    // it counts for ships together: beside a destroyer as another destroyer would
    AT(u8 *, sound, SOURCES) = 0;
    set_vessel(&sub, 200, 5, 100, 10, 1); add_submarine(&sub); set_vessel(&destroyer, 4, 5, 104, 10, 1); add(&destroyer.engine_sound, &destroyer.whole);
    turn(100);
    CHECK(ships_together(sub.record, SET_GHG) > 1.5f);
    NEAR(ships_together(sub.record, SET_GHG), ships_together(destroyer.record, SET_GHG), 1e-4);
}

// ---- Torpedoes at the end of their run ----------------------------------------------------------------------------------------

struct shot { struct object body; u8 torpedo[0x140]; struct source hum; };
static void set_shot(struct shot *t, void *by, float km, float bearing, float kn, float run_m) {
    place(&t->body, 0, km, bearing); t->body.torpedo = t->torpedo;
    AT(void *, t->torpedo, FIRED_BY) = by; AT(float, t->torpedo, TORPEDO_SPEED) = kn * 0.0514999f; AT(float, t->torpedo, TORPEDO_RUN) = run_m / 10;
}
static void spent_torpedo_tests(void) {
    static struct shot one, other, more[40];
    static u8 before[0x140];
    AT(u8 *, sound, SOURCES) = 0; AT(int, sound, SOUND_MODE) = AT_STATION; state = ON;
    set_vessel(&destroyer, 4, 3, 250, 10, 1); add(&destroyer.engine_sound, &destroyer.whole);
    add(&one.hum, &one.body); add(&other.hum, &other.body);
    // the boat's own dead ahead, in the deaf sector; somebody else's abeam
    for (float km = 0.02f; km < 15; km += 0.7f) for (int w = 0; w < 360; w += 45) {
        set_shot(&one, hull, km, 0, 30, km * 1000); set_shot(&other, destroyer.unit, km, 90, 20, km * 1000); turn(w);
        float a = heard(&one.hum), b = heard(&other.hum), ship = heard(&destroyer.engine_sound);
        CHECK(a > 0 && b > 0);
        // the motor of one stops: only that one falls silent, at once, and nothing of the torpedo or of its sound is changed
        set_shot(&one, hull, km, 0, 0, km * 1000); memcpy(before, one.torpedo, sizeof before); turn(w);
        CHECK(heard(&one.hum) == 0 && heard(&other.hum) == b && heard(&destroyer.engine_sound) == ship);
        CHECK(!memcmp(before, one.torpedo, sizeof before) && AT(float, one.hum.raw, 0x90) == 100);
        set_shot(&other, destroyer.unit, km, 90, 0, km * 1000); turn(w);
        CHECK(heard(&other.hum) == 0 && heard(&destroyer.engine_sound) == ship);
        // slow, but its motor runs; or not started yet
        set_shot(&one, hull, km, 0, 0.1f, km * 1000); turn(w); CHECK(heard(&one.hum) == a);
        set_shot(&one, hull, km, 0, 0, 0); turn(w); CHECK(heard(&one.hum) == a);
    }
    // spent ones take nothing from the loudness of the others
    set_shot(&one, hull, 0.3f, 0, 30, 300); set_shot(&other, hull, 9, 90, 0, 9000); turn(0);
    float alone = heard(&one.hum);
    for (int i = 0; i < 40; i++) { add(&more[i].hum, &more[i].body); set_shot(more + i, hull, 0.3f, 0, 30, 300); }
    turn(0); CHECK(heard(&one.hum) < alone);
    for (int i = 0; i < 40; i++) set_shot(more + i, hull, 0.3f, 0, 0, 300);
    turn(0); CHECK(heard(&one.hum) == alone && at_wheel.less_db == 0);
    // switched off, or a torpedo's sound at the wheel by the game itself: nothing of ours
    state = OFF; AT(u8, more[0].hum.raw, 0x8c) = 1; turn(0); CHECK(AT(u8, more[0].hum.raw, 0x8c) == 1); state = ON;
    AT(u8 *, sound, SOURCES) = 0;
}

// ---- The notepad ------------------------------------------------------------------------------------------------------------
// The two pieces of the game's own routine that show and hide it, as the mod knows them, run on a stand-in for the page and the notepad.

static struct { void **routines; u8 raw[0x100]; } paper;
static int shows, hides;
static void THISCALL show_it(void *p) { AT(int, p, 0x8c) = 1; shows++; }
static void THISCALL hide_it(void *p) { AT(int, p, 0x8c) = 0; hides++; }
__declspec(naked) static void __cdecl run_piece(void *piece, int manned, void *page) {
    __asm {
        push esi
        mov ecx, dword ptr [esp + 8]
        mov eax, dword ptr [esp + 12]
        mov esi, dword ptr [esp + 16]
        call ecx
        pop esi
        ret
    }
}
static int page_frame(int manned) {  // 1: the notepad is on screen
    static u8 page[0x120];
    AT(void *, page, 0x118) = &paper;
    if (AT(int, &paper, 0x8c) == 0) run_piece((void *)(NOTEPAD_SHOW - 2), manned, page);
    if (AT(int, &paper, 0x8c) == 1) run_piece((void *)(NOTEPAD_HIDE - 2), manned, page);
    return AT(int, &paper, 0x8c);
}

static void notepad_tests(void) {
    static void *routines[0x19];
    routines[0x5c / 4] = show_it; routines[0x60 / 4] = hide_it; paper.routines = routines;
    u8 *code = (u8 *)(NOTEPAD_SHOW - 2); int pieces = 0; enum { n = NOTEPAD_HIDE - NOTEPAD_SHOW + 15 };
    for (unsigned i = 0; i < sizeof places / sizeof *places; i++) if (strstr(places[i].what, "ing the notepad")) {
        memcpy((void *)places[i].at, places[i].bytes, places[i].n); *(u8 *)(places[i].at + places[i].n) = 0xc3; pieces++;
    }
    CHECK(pieces == 2);
    static u8 before[n]; memcpy(before, code, sizeof before);

    // the game's own: there while somebody is at the station
    AT(int, &paper, 0x8c) = 0;
    CHECK(!page_frame(0) && page_frame(1) && page_frame(1) && shows == 1 && !page_frame(0) && !page_frame(0) && hides == 1);

    // ours: never there, and not shown for a moment either
    CHECK(hide_notepad()); shows = hides = 0;
    CHECK(!page_frame(0) && !page_frame(1) && !page_frame(1) && !page_frame(0) && !shows && !hides);
    AT(int, &paper, 0x8c) = 1; CHECK(!page_frame(1) && hides == 1 && !page_frame(1) && hides == 1);  // on screen when the mod comes in, or shown by something else
    AT(int, &paper, 0x8c) = 1; CHECK(!page_frame(0));
    int changed = 0; for (int i = 0; i < n; i++) changed += code[i] != before[i];
    CHECK(changed == 3);  // two jumps

    // switched off: the game's bytes, and the notepad is back
    state = ON; switch_off("test");
    CHECK(!memcmp(before, code, sizeof before) && page_frame(1) && !page_frame(0));
}

// ---- How fast the wheel turns -----------------------------------------------------------------------------------------------
// What the game does with the time of a sweep when somebody comes to the station or leaves it, on the stand-in for the station and its sensor.

static void man(int come) {
    float whole = AT(float, station, 0x28);
    AT(u8, station, MANNED) = (u8)come;
    if (AT(int, station, STATION_SLOT) >= 0) AT(float, sensor, SWEEP) = come ? whole * (1 / 3.0f) : whole;
}
static void wheel_speed_tests(void) {
    static const struct { enum set set; float sum, sweep; } sets[] = {{SET_GHG, 280, 15}, {SET_KDB, 360, 15}, {SET_BALKON, 300, 15}, {SET_BALKON, 300, 30}, {SET_GHG, 280, 30}};  // the last two: the XXI, and KC
    AT(int, sensor, TYPE) = HYDROPHONE; AT(int, station, STATION_SLOT) = 0;
    for (unsigned i = 0; i < sizeof sets / sizeof *sets; i++) {
        float whole = sets[i].sweep, third = whole * (1 / 3.0f);
        fitted[0] = best = sets[i].set; state = ON;
        AT(float, sensor, ALL_SECTORS) = sets[i].sum; AT(float, sensor, SWEEP) = AT(float, station, 0x28) = whole;
        AT(u8, station, MANNED) = 0; even_wheel(station); CHECK(AT(float, sensor, SWEEP) == whole);  // nobody there: the game's own
        for (int k = 0; k < 3; k++) {  // he comes and leaves again and again
            man(1); CHECK(AT(float, sensor, SWEEP) == third);
            for (int f = 0; f < 3; f++) { even_wheel(station); NEAR(AT(float, sensor, ALL_SECTORS) / AT(float, sensor, SWEEP), 56, 1e-3); CHECK(wheel_turn.was == third); }
            if (k == 1) { man(0); man(1); even_wheel(station); CHECK(wheel_turn.was == third); }  // gone and back within one frame
            man(0); CHECK(AT(float, sensor, SWEEP) == whole);  // the game puts its own back, before our next frame
            even_wheel(station); CHECK(AT(float, sensor, SWEEP) == whole);
        }
        // the sectors change while he is there: the speed stays
        man(1); even_wheel(station); AT(float, sensor, ALL_SECTORS) = 200; even_wheel(station);
        NEAR(200 / AT(float, sensor, SWEEP), 56, 1e-3); CHECK(wheel_turn.was == third);
        // told to stop: at the station the game's third, away from it the whole time; and nothing is written to a boat that is gone
        wheel_back(station); CHECK(AT(float, sensor, SWEEP) == third && wheel_turn.sensor == 0); man(0); CHECK(AT(float, sensor, SWEEP) == whole);
        wheel_back(station); CHECK(AT(float, sensor, SWEEP) == whole);
        man(1); even_wheel(station); float ours = AT(float, sensor, SWEEP); wheel_back(0); CHECK(AT(float, sensor, SWEEP) == ours);
        // a set the mod does not know, or no slot yet: left alone
        man(0); man(1); fitted[0] = SET_NONE; even_wheel(station); CHECK(AT(float, sensor, SWEEP) == third);
        fitted[0] = sets[i].set; AT(int, station, STATION_SLOT) = -1; even_wheel(station); CHECK(AT(float, sensor, SWEEP) == third);
        AT(int, station, STATION_SLOT) = 0; man(0);
    }
    AT(u8, station, MANNED) = 1; fitted[0] = best = SET_GHG;
}

// ---- The range orders ---------------------------------------------------------------------------------------------------------

static u8 *game_eax, *game_ecx, *game_edx;  // where the game's own routine goes on
__declspec(naked) static void game_goes_on(void) {
    __asm {
        mov game_eax, eax
        mov game_ecx, ecx
        mov game_edx, edx
        pop edi
        xor eax, eax
        ret 8
    }
}
__declspec(naked) static void game_says(void) {
    __asm {
        mov eax, esi
        pop esi
        pop edi
        ret 8
    }
}
// An order, as the game gets to our jump: two arguments, the return address and edi on the stack. Returns where the figure said is stored; 0: left to the game
static void *order_hook = (void *)range_order_hook;
__declspec(naked) static float *__cdecl give_order(u8 *contact, u8 *mission_at, int precise) {
    __asm {
        mov eax, dword ptr [esp + 4]
        mov edx, dword ptr [esp + 8]
        mov ecx, dword ptr [esp + 12]
        push 1
        push ecx
        call routine
        ret
    routine:
        push edi
        jmp dword ptr [order_hook]
    }
}
static void range_order_tests(void) {
    static u8 own_contact[0x130], solution[0x90], contact[0x130];
    AT(void *, MISSION, 0) = mission; AT(void *, mission, 0) = solution; AT(void *, OWN_CONTACT, 0) = own_contact;
    after_range_order = (void *)game_goes_on; range_said = (void *)game_says;
    AT(double, own_contact, 0x40) = -2300000; AT(double, own_contact, 0x48) = 6000000; AT(float, own_contact, 0x50) = -25;
    AT(int, contact, CONTACT_TIME) = 1234567;
    static const float metres[] = {600, 1000, 5000, 14000, 30000};
    float *stored = &AT(float, solution, 0x64);
    for (unsigned i = 0; i < sizeof metres / sizeof *metres; i++) for (int on = 1; on >= 0; on--) {
        AT(double, contact, 0x40) = -2300000 + metres[i] * 0.6; AT(double, contact, 0x48) = 6000000 - metres[i] * 0.8;
        state = on ? ON : OFF;
        float said_first = 0, before[] = {-1e10f, 750, 12345, metres[i]};  // nothing stored, an earlier answer, another ship's
        for (int k = 0; k < 4; k++) for (int precise = 0; precise < 2; precise++) {
            *stored = before[k]; game_eax = game_ecx = game_edx = 0;
            float *said = give_order(contact, mission, precise);
            if (precise || !on) {  // the game goes on by itself, with its registers and the stored range as they were
                CHECK(said == 0 && *stored == before[k]);
                CHECK(game_eax == contact && game_ecx == own_contact && game_edx == mission);
                continue;
            }
            CHECK(said == stored && game_eax == 0);
            if (!k) said_first = *stored;
            CHECK(*stored == said_first);  // whatever was stored before
            CHECK(*stored == range_estimate(metres[i], ship_error(ship_identity(0, 0, 0), 1234567)));
        }
    }
    state = ON;
}

// ---- The registers --------------------------------------------------------------------------------------------------------------
// The three hooks in the middle of a routine: whatever our part does, the game goes on with every register as it was, but for those that
// the instructions the hook took the place of have set.

static _Alignas(16) unsigned char fp_before[512], fp_after[512];
static unsigned set_eax, set_ecx, set_edx, set_ebx, set_ebp, set_esi, set_edi, stack_room[8192], *game_stack = stack_room + 8000, *saved_esp;
static unsigned regs[9];  // as pushad and pushfd leave them: flags, edi, esi, ebp, esp, ebx, edx, ecx, eax
static void *hook_run;
static void __cdecl keep_regs(unsigned *at) { memcpy(regs, at, sizeof regs); }
__declspec(naked) static void caught(void) {
    __asm {
        pushad
        pushfd
        fxsave fp_after
        fninit
        push esp
        call keep_regs
        mov esp, saved_esp
        popad
        ret
    }
}
__declspec(naked) static void run_hook(void) {
    __asm {
        pushad
        mov saved_esp, esp
        fxrstor fp_before
        mov esp, game_stack
        push 0ad7h
        popfd
        mov eax, set_eax
        mov ecx, set_ecx
        mov edx, set_edx
        mov ebx, set_ebx
        mov ebp, set_ebp
        mov esi, set_esi
        mov edi, set_edi
        jmp dword ptr [hook_run]
    }
}
__declspec(naked) static void spoil_fp(void) {  // what our part may do at worst: everything overwritten, and something left on the stack
    __asm {
        fninit
        fldz
        fldz
        fldz
        pcmpeqd xmm0, xmm0
        movaps xmm1, xmm0
        movaps xmm2, xmm0
        movaps xmm3, xmm0
        movaps xmm4, xmm0
        movaps xmm5, xmm0
        movaps xmm6, xmm0
        movaps xmm7, xmm0
        mov ecx, eax
        xor eax, eax
        mov edx, eax
        std
        cld
        ret
    }
}
static void register_tests(void) {
    static u8 a_sensor[0x100];
    static float store = 3;
    static u8 *solution;
    solution = (u8 *)&store;
    void (__cdecl *was_test)(u8 *, u8 *) = c_range_test, (__cdecl *was_end)(void) = c_turn_end;
    int (__cdecl *was_order)(u8 *, int) = c_range_order;
    c_range_test = (void *)spoil_fp; c_turn_end = spoil_fp; c_range_order = (void *)spoil_fp;
    after_range_test = after_turn_end = after_range_order = (void *)caught;
    AT(unsigned, OWN_CONTACT, 0) = 0x12345678; AT(float, a_sensor, RANGE) = 5;
    __asm { fxsave fp_before }
    fp_before[0] = 0x7f; fp_before[1] = 0x02; fp_before[2] = fp_before[3] = 0; fp_before[4] = 0xfc;  // six values on the game's stack, 53 bits
    for (int i = 0; i < 6; i++) { double v = i + 0.5; static const u8 one[10] = {0, 0, 0, 0, 0, 0, 0, 0x80, 0xff, 0x3f}; memcpy(fp_before + 32 + 16 * i, one, 10); fp_before[32 + 16 * i + 6] = (u8)(v * 2); }
    fp_before[3] = 2 << 3;  // the top of six
    for (int i = 0; i < 128; i++) fp_before[160 + i] = (u8)(i * 7 + 1);
    for (int k = 0; k < 3; k++) {
        game_stack[5] = 0x40000000; game_stack[0x34 / 4] = 0x1111; game_stack[0x18 / 4] = 0x2222; game_stack[2] = 0;  // 2.0f; what the turn's end takes back
        set_eax = 1; set_ecx = 2; set_edx = (unsigned)(size_t)&solution; set_ebx = 4; set_ebp = 5; set_esi = (unsigned)(size_t)a_sensor; set_edi = 7;
        hook_run = k == 0 ? (void *)range_test_hook : k == 1 ? (void *)turn_end_hook : (void *)range_order_hook;
        run_hook();
        CHECK(regs[8] == 1 && regs[5] == 4 && regs[3] == 5 && regs[1] == 7 && regs[4] == (unsigned)(size_t)game_stack);
        CHECK(regs[7] == (k == 2 ? 0x12345678 : 2));
        CHECK(regs[6] == (k == 1 ? 0x2222 : set_edx) && regs[2] == (k == 1 ? 0x1111 : set_esi));
        CHECK((regs[0] & 0xcd5) == (0xad7 & 0xcd5));  // the flags
        CHECK(!memcmp(fp_before + 160, fp_after + 160, 128) && !memcmp(fp_before + 24, fp_after + 24, 4));  // xmm0 to xmm7, and their control
        CHECK(!memcmp(fp_before, fp_after, 2) && fp_after[4] == 0xfc && (fp_after[3] >> 3 & 7) == 2);  // control, and how full the stack is
        for (int i = 0; i < 6; i++) CHECK(!memcmp(fp_before + 32 + 16 * i, fp_after + 32 + 16 * i, 10));
    }
    c_range_test = was_test; c_turn_end = was_end; c_range_order = was_order;
}

// ---- The log ----------------------------------------------------------------------------------------------------------------

static int has_address(const char *s) {  // four or more hexadecimal digits in a row, one of them a decimal digit
    for (int n = 0, digits = 0; ; s++) {
        if (*s && strchr("0123456789abcdefABCDEF", *s)) { n++; digits += *s <= '9'; continue; }
        if (n > 3 && digits) return 1;
        if (!*s) return 0;
        n = digits = 0;
    }
}
static void log_tests(void) {
    CHECK(has_address("at x (9250)") && has_address("0x4bc2b0") && !has_address("NSAP (sh5.act) at 12.5 deg, faced"));
    enum { N = sizeof places / sizeof *places };
    static char said[N][200];
    for (unsigned i = 0; i < N; i++) memcpy((void *)places[i].at, places[i].bytes, places[i].n);
    CHECK(check_places() == 0);
    for (unsigned i = 0; i < N; i++) {
        u8 *last = (u8 *)places[i].at + places[i].n - 1;
        *last ^= 1;
        const char *why = check_places();
        *last ^= 1;
        CHECK(why && !has_address(why) && strstr(why, "not as expected: "));
        strcpy(said[i], why ? why : "");
        for (unsigned k = 0; k < i; k++) CHECK(strcmp(said[k], said[i]));  // without the address, the name has to do
    }
    for (unsigned i = 0; i < sizeof wheel_places / sizeof *wheel_places; i++) CHECK(!has_address(differs(wheel_places[i].what)));
    for (unsigned i = 0; i < sizeof torpedo_places / sizeof *torpedo_places; i++) CHECK(!has_address(differs(torpedo_places[i].what)));
    for (unsigned i = 0; i < sizeof sound_places / sizeof *sound_places; i++) CHECK(!has_address(differs(sound_places[i].what)));
}

// ---- Uboot Hydrophones ------------------------------------------------------------------------------------------------------

static int says(const char *why, const char *part) { return why && strstr(why, part); }
static void other_mod_tests(void) {
    char path[MAX_PATH + 20];
    GetModuleFileNameA(0, path, MAX_PATH);
    strcpy(strrchr(path, '\\') + 1, OTHER_MOD);
    DeleteFileA(path); RemoveDirectoryA(path);
    static u8 before[0x1000];
    memcpy(before, (void *)(CLOCK_CALL & ~0xfff), sizeof before);
    CHECK(other_mod() == 0);
    CHECK(says(game_start(0), "not as expected"));  // the search for the file finds none, and goes on
    // any file of that name will do, whatever is in it and whichever module is loaded first
    FILE *f = fopen(path, "wb"); CHECK(f != 0); if (f) fclose(f);
    CHECK(says(other_mod(), "Uboot Hydrophones (UbootHydro.act) is in the game folder"));
    CHECK(says(game_start(0), "is in the game folder"));
    CHECK(!memcmp(before, (void *)(CLOCK_CALL & ~0xfff), sizeof before) && state == UNTOUCHED && !clock_patch.in);
    // the first hook: the four bytes of the call's distance, and only if it is still the game's own call
    u8 *call = (u8 *)CLOCK_CALL; int at = (int)(CLOCK_ROUTINE - (CLOCK_CALL + 5));
    *call = 0xe8; memcpy(call + 1, &at, 4);
    CHECK(turn_call(&clock_patch, call, (void *)CLOCK_ROUTINE, clock_hook) && *call == 0xe8 && call + 5 + AT(int, call, 1) == (u8 *)clock_hook);
    static struct patch second;
    CHECK(!turn_call(&second, call, (void *)CLOCK_ROUTINE, wheel_hook) && !second.in && call + 5 + AT(int, call, 1) == (u8 *)clock_hook);
    extern int code_locks, code_unlocks;
    int locks = code_locks;
    take_out(&clock_patch); CHECK(code_locks == locks + 1 && code_unlocks == code_locks);  // every change is made under the lock
    CHECK(*call == 0xe8 && !memcmp(call + 1, &at, 4) && !clock_patch.in);
    memcpy(call, before + (CLOCK_CALL & 0xfff), 5);
    DeleteFileA(path);
    CHECK(other_mod() == 0);
    CreateDirectoryA(path, 0); CHECK(other_mod() == 0); RemoveDirectoryA(path);
    // loaded from another place
    HMODULE m = LoadLibraryA("build/other/UbootHydro.act"); CHECK(m != 0);
    CHECK(says(other_mod(), "is loaded"));
    FreeLibrary(m);
    CHECK(other_mod() == 0);
}

int main(void) {
    DWORD old;
    u8 *from = (u8 *)0x470000, *to = (u8 *)0x560000;
    if (from < game_room || to > game_room + sizeof game_room || !VirtualProtect(from, to - from, PAGE_EXECUTE_READWRITE, &old)) { puts("game: no room for the stand-in"); return 1; }
    other_mod_tests();
    log_tests();
    submarine_tests();
    wheel_speed_tests();
    spent_torpedo_tests();
    range_order_tests();
    register_tests();
    notepad_tests();
    return DONE("game");
}
