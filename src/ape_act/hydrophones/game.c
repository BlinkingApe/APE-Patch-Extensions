#include "game.h"
#include <windows.h>
#define COBJMACROS
#define DIRECTSOUND_VERSION 0x0800
#include <dsound.h>  // its types only: the buffers are the game's
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "estimate.h"
#include "hearing.h"
#include "host.h"

typedef unsigned char u8;
#define AT(type, p, o) (*(type *)((u8 *)(p) + (o)))
#undef THISCALL
#define THISCALL __fastcall  // a thiscall routine seen from C: its second argument is unused

// ---- The game's code (sh3.exe of OAE 2.0 TEST_3, loaded at 0x400000) ----------------------------------------------------

#define CLOCK_CALL 0x4b51e4     // calls the player's station once per frame of a mission
#define CLOCK_ROUTINE 0x4bc2b0
#define RANGE_TEST 0x518b51     // in the crew's routine: distance to a target against the range of one sensor
#define TURN_END 0x519186       // the end of that sensor's turn; every path from RANGE_TEST comes here
#define KIND_ROW 0x519ce0       // gives the row of Sensors.cfg for a kind of sensor
#define SENSOR_IN_SLOT 0x51d5e4 // import: the sensor held by a slot of the boat
#define FIND_BY_ID 0x51d5f8     // import: finds a part of an object by its class
#define MISSION 0x5546c4        // +0x20 the player's station
#define OWN_BOAT 0x5543dc       // +4 the player's boat
#define RANGE_ORDER 0x5118b1    // in the routine of both range orders: the contact is found, its distance comes next
#define RANGE_SAID 0x511958     // from here on the routine says the figure it has stored
#define OWN_CONTACT 0x554698    // the player's boat as a contact: its place
#define CONTACTS 0x5546a0       // all contacts
#define FIND_CONTACT 0x4b2a40   // the contact of a unit's record, 0 if there is none
#define NOTEPAD_SHOW 0x474da6   // in the hydrophone page's own notepad routine: jumps over showing it while nobody is at the station
#define NOTEPAD_HIDE 0x474dcb   // jumps over hiding it while somebody is

// Every place the mod changes, calls or relies on. All are compared before anything is changed.
static const struct place { DWORD at; int n; const char *bytes, *what; } places[] = {
    {CLOCK_ROUTINE, 9, "\x56\x8b\xf1\x83\x7e\x08\xff\x75\x10", "the station's routine"},
    {0x5197f8, 10, "\x56\x50\x57\x8b\xcd\xe8\xfe\xee\xff\xff", "the call of the crew's routine"},
    {0x518a47, 8, "\x8b\xcd\xff\x15\xe4\xd5\x51\x00", "the crew's sensor slots"},
    {RANGE_TEST, 7, "\xd9\x44\x24\x14\xd8\x5e\x54", "the crew's range test"},
    {0x518f1a, 6, "\xd9\x46\x54\xd8\x66\x50", "the range in the crew's chance"},
    {0x518eb2, 9, "\xd9\x05\xd8\x39\x54\x00\xd8\x4f\x0c", "the waves in the crew's chance"},
    {0x518fe8, 9, "\xd9\x47\x10\xd8\xb3\x64\x02\x00\x00", "the speed in the crew's chance"},
    {0x518700, 14, "\x81\xec\xbc\x00\x00\x00\x53\x8b\x9c\x24\xc4\x00\x00\x00", "the crew's routine"},
    {0x518761, 13, "\xd8\x60\x08\xd9\x5c\x24\x74\xff\x15\x28\xd4\x51\x00", "the way to a target"},
    {0x518739, 6, "\x8b\x85\x54\x02\x00\x00", "the boat's place"},
    {0x51874e, 13, "\xd9\x83\xb4\x00\x00\x00\xd8\x60\x04\xd9\x5c\x24\x70", "a target's height"},
    {0x5189fe, 3, "\x8b\x41\x4c", "a ship's type"},
    {0x519063, 3, "\xd9\x47\x1c", "the noise factor in the crew's chance"},
    {0x51907b, 23, "\xd9\x44\x24\x3c\xd8\x4e\x6c\xd8\x7c\x24\x60\xd8\x25\xb0\xda\x51\x00\xd8\x4f\x1c\xd8\x4c\x24", "the target's noise in the crew's chance"},
    {0x4b7f9f, 13, "\xd9\x80\xa8\x02\x00\x00\xd8\x0d\xbc\x4d\x52\x00\xc3", "a ship's speed"},
    {0x5188f7, 6, "\x8b\x97\x24\x03\x00\x00", "a ship's propellers"},
    {0x518c48, 22, "\x8b\x9e\xa0\x00\x00\x00\x33\xed\x85\xdb\x0f\x8e\x2e\x05\x00\x00\x8b\xbe\x9c\x00\x00\x00", "the crew's sectors"},
    {0x518d36, 6, "\xd9\x86\x90\x00\x00\x00", "the sum of the sectors in the crew's chance"},
    {0x518ab8, 7, "\xf6\x86\x98\x00\x00\x00\x02", "whether the crew listens"},
    {0x4bbdb6, 14, "\xd9\x46\x28\x33\xc9\xd8\x0d\xac\x05\x52\x00\xd9\x58\x70", "the time of a sweep at the station"},
    {0x4bbdc4, 18, "\x8a\x56\x10\x84\xd2\x75\x0b\x8b\x56\x28\xb9\x03\x00\x00\x00\x89\x50\x70", "the time of a sweep away from it"},
    {TURN_END, 8, "\x8b\x74\x24\x34\x8b\x54\x24\x18", "the end of a sensor's turn"},
    {RANGE_ORDER, 13, "\x8b\x0d\x98\x46\x55\x00\xdd\x40\x40\xdc\x61\x40\x56", "the range order"},
    {0x511840, 24, "\xa1\xc4\x46\x55\x00\x85\xc0\x57\x8b\xf9\x74\x05\x8b\x48\x20\xeb\x02\x33\xc9\xe8\xd8\xa6\xfa\xff", "the range order's contact"},
    {0x5118be, 14, "\xdd\x40\x48\x8b\x32\xdc\x61\x48\x83\xc6\x64\xd9\x40\x50", "the range order's store"},
    {RANGE_SAID, 9, "\xd9\x06\x6a\x00\xe8\xc3\x5e\x00\x00", "the range order's answer"},
    {0x511985, 10, "\xe8\x36\xf7\xff\xff\x5e\x5f\xc2\x08\x00", "the end of the range order"},
    {0x4bbff4, 3, "\x89\x46\x18", "the contact of the station"},
    {0x4bbfa0, 14, "\x8b\x4e\x14\x8b\x91\xbc\x00\x00\x00\x53\x6a\x01\x68\x97", "the station's ship"},
    {0x4bc29a, 7, "\x89\x77\x14\x5f\x5e\x59\xc3", "the choice of the station's ship"},
    {0x4bc1e4, 12, "\x8b\x0d\xa0\x46\x55\x00\x52\xe8\x50\x68\xff\xff", "the station's contacts"},
    {FIND_CONTACT, 18, "\x8b\x4c\x24\x04\x85\xc9\x75\x05\x33\xc0\xc2\x04\x00\xa1\x94\x46\x55\x00", "the search for a contact"},
    {0x4b3916, 3, "\x89\x6e\x34", "a contact's time"},
    {0x474da4, 15, "\x84\xc0\x74\x0b\x8b\x8e\x18\x01\x00\x00\x8b\x11\xff\x52\x5c", "showing the notepad"},
    {0x474dc9, 15, "\x84\xc0\x75\x0b\x8b\x8e\x18\x01\x00\x00\x8b\x11\xff\x52\x60", "hiding the notepad"},
    {0x4b3cec, 10, "\x8b\x8f\xe4\x00\x00\x00\x66\x8b\x51\x3c", "a unit's number"},
    {KIND_ROW, 25, "\x8b\x44\x24\x04\x50\xe8\x76\xff\xff\xff\x8d\x04\x40\xc1\xe0\x04\x83\xc4\x04\x05\xe0\x39\x54\x00\xc3", "the table of Sensors.cfg"},
    {0x519c60, 21, "\x8b\x44\x24\x04\x48\x83\xf8\x1f\x77\x2c\x0f\xb6\x80\xb8\x9c\x51\x00\xff\x24\x85\x9c", "the kinds of Sensors.cfg"},
};

typedef void(THISCALL *Clock)(void *station, void *unused, float dt);
typedef u8 *(THISCALL *InSlot)(void *slot, void *unused);
typedef float *(__cdecl *KindRow)(int type);
typedef u8 *(THISCALL *FindById)(void *object, void *unused, unsigned id, unsigned class_id, int flag);
typedef u8 *(THISCALL *FindUnit)(void *object, void *unused, unsigned id, unsigned class_id, int flag, int up);
typedef u8(THISCALL *IsClass)(void *object, void *unused, unsigned class_id);
typedef u8 *(THISCALL *FindContact)(void *contacts, void *unused, u8 *record);
typedef void(THISCALL *SetVolume)(void *sound, void *unused, float loudness);

// The wheel and the sea noise are in SH3Sound.act, loaded wherever there is room: offsets from there.
#define WHEEL_ROUTINE 0x9250    // once per frame: the loudness of every sound source at the station
#define SOUND_MODE 0xf964       // 4 = the player listens at the station
#define SOURCES 0xfac4          // the list of sound sources: +4 the next, +0xc the source
#define KNOB 0xf054             // the volume knob, 0.8 to 1
#define BACKGROUND 0x22b0       // sets the loudness of one background sound: which one, 0 to 100. Every change goes through here,
#define AT_STATION 4            // for the station's sea noise once per frame while the player is there, and as it fades in and out
#define FADING 0x108            // in the background's controller: steps left when the player comes or goes, 0 = done
#define FIND_UNIT 0xb040        // import: finds the unit a part of a ship belongs to
#define SUBMARINE_SOUNDS 0x2f93727a  // the class that runs all sounds of a submarine. In it:
#define ENGINE_SOUND 0x90       // the one source of them that the wheel hears, on diesel or electric, surfaced or submerged
static const struct place wheel_places[] = {
    {WHEEL_ROUTINE, 24, "\x83\xec\x20\x53\x55\x56\x8b\xf1\x8b\x6e\x2c\x33\xdb\x3b\xeb\x89\x5e\x74\x0f\x84\x43\x03\x00\x00", "the wheel's routine"},
    {0x92dd, 11, "\x83\xf8\x04\x0f\x85\xc4\x02\x00\x00\x8a\x46", "the wheel's sound mode"},
    {0x9310, 6, "\x8b\x7b\x0c\x8b\x4f\x2c", "the wheel's sound sources"},
    {0x953b, 14, "\x8b\x87\x88\x00\x00\x00\xd8\x8f\x90\x00\x00\x00\x8b\x18", "a source's own volume"},
    {BACKGROUND, 7, "\x8b\x54\x24\x04\x83\xfa\x01", "the background's loudness"},
    {0x230e, 22, "\x8b\x4c\x91\x4c\x85\xc9\x74\x0e\x8b\x11\x6a\x00\x8d\x44\x24\x0c\x50\x6a\x02\xff\x52\x0c", "the choice of a background"},
    {0x2513, 7, "\x6a\x04\xe8\x96\xfd\xff\xff", "the station's background"},
    {0x251c, 7, "\x48\x89\x86\x08\x01\x00\x00", "the background's fading"},
    {0x5b6d, 15, "\x6a\x01\x6a\x03\x68\x97\x99\xd9\x2d\x6a\x00\x8b\xcd\xff\x15", "the unit a sound belongs to"},
    {0x5daf, 5, "\x83\xc0\x48\x89\x08", "the name of a sound"},
    {0x956d, 19, "\x83\xc4\x08\xff\x53\x48\x8a\x4c\x24\x13\x8b\x5c\x24\x20\xd9\x44\x24\x18\x88", "a source's loudness"},
    {0x6a60, 5, "\xb8\x7a\x72\x93\x2f", "the sounds of a submarine"},
    {0x7449, 6, "\x89\xbe\x90\x00\x00\x00", "the engines of a submarine"},
};
// Torpedoes are in sh3sim.act, also loaded wherever there is room.
#define TORPEDO 0x2f39ae75      // the class of every torpedo, whatever its kind
#define FIRED_BY 0x84           // in a torpedo: the unit that fired it, 0 if that is gone. The game saves it and finds it again
#define TORPEDO_SPEED 0xfc      // what its motor drives it at: 0 from the moment the game stops the motor. It then glides on and sinks
#define TORPEDO_RUN 0x104       // how far it has run: 0 until it has been started
#define SCENE 0x2c              // in a unit: its object in the scene. In such an object:
#define PARENT 0x2c             // the object it is a part of
static const struct place torpedo_places[] = {
    {0x20be0, 11, "\x8b\x44\x24\x04\x3d\x75\xae\x39\x2f\x74\x28", "the class of a torpedo"},
    {0x12f7e, 16, "\x8b\x37\x8b\x83\x84\x00\x00\x00\x83\xc6\x58\xe8\x92\xf1\xfe\xff", "who fires a torpedo"},
    {0x21cfb, 10, "\xc7\x86\xfc\x00\x00\x00\x00\x00\x00\x00", "the end of a torpedo's motor"},
    {0x2232c, 12, "\xd8\x85\x04\x01\x00\x00\xd9\x9d\x04\x01\x00\x00", "how far a torpedo has run"},
};
static const struct { DWORD at, to; } wheel_values[] = {{0x92d6, SOUND_MODE}, {0x92fb, SOURCES}, {0x9537, KNOB}, {0x5b7c, FIND_UNIT}};

// sound.act plays them.
#define PLAYED 0x2bc            // in a source's voice: what it plays. In that, byte +0: ready, and:
#define BUFFER 8                // its DirectSound buffer
#define BYTES 0x10              // the length of the file's sound, 16 bit
#define REPEATS 0x28            // 0 = it plays once
#define SOUND_FILE 0x4c         // the file's name
#define WHOLE 0x150             // 1 = the whole file is in the buffer
#define SOUND_NAME 0x48         // in a source itself: the name of its sound
static const struct place sound_places[] = {
    {0x80d0, 12, "\x51\x56\x8b\xf1\x8b\x86\xbc\x02\x00\x00\x85\xc0", "what a voice plays"},
    {0x5063, 6, "\x56\x8b\x71\x08\x57\x8b", "the buffer of a sound"},
    {0x4ee7, 14, "\x8a\x4c\x24\x08\x88\x4e\x28\xc7\x46\x2c\x00\x00\x00\x00", "whether a sound repeats"},
};

// NSAP decides what the water does. It exports its values by name, so any version that has them will do. Read only, never written.
// Where there is no NSAP, the waves are the game's own (below).
// It works them out anew about once per second of real time, and for the first time within a second of the mission's start.
#define NSAP "sh5.act"
#define WATER_WAIT_MS 30000     // real time under way after which NSAP, or the game's sea, counts as not working

// The game's own waves, as the enemy's hydrophones suffer them, in sh3sim.act. The game works them out once per frame. Read only.
#define SEA 0x4497c             // the sea; 0 while there is none. In it:
#define ROUGHNESS 0xdb8         // 10 x wave height for this wind x mean height of the waves in the picture of the sea
#define SENSOR_KINDS 0x3c128    // what Sim.cfg says of the enemy's sensors, 0x2c bytes for each kind; hydrophones are the third
#define WAVES_FACTOR 0x3c198    // there: 1 / "Waves factor", 0 if Sim.cfg has switched the waves off
static const struct place sea_places[] = {
    {0x171bf, 9, "\xd9\x81\xb8\x0d\x00\x00\xd8\x4d\x18", "the waves in an enemy's chance"},
    {0x16fb5, 3, "\x6b\xed\x2c", "the kinds of the enemy's sensors"},
    {0x1cef, 6, "\xd9\x9e\xb8\x0d\x00\x00", "the roughness of the sea"},
};
static const struct { DWORD at, to; } sea_values[] = {{0x171bb, SEA}, {0x16fbe, SENSOR_KINDS}};

#define HYDROPHONE 8            // a sensor's type
#define SLOTS 10
// A sensor
#define TYPE 0x48
#define PART 0x2c               // its part of the boat; the part's name is at +0x1c
#define RANGE 0x54
#define SWEEP 0x70              // seconds for one sweep over all its sectors. It sets the speed of the crew's sweep and of the wheel, and the crew's chance
#define LOWEST 0x60             // metres, negative under water: the set works between these two, from Sensors.dat
#define HIGHEST 0x64
#define HEIGHT 0x80             // where it is now
#define OUT_OF_WATER 0x94       // not 0: above the waves at the boat
#define ALL_SECTORS 0x90        // the sum of the bearings it hears on, worked out once by the game; for the speed of the sweep, and the chance
#define LIMITS 0x9c             // those bearings: pairs, from and to. Each sensor has its own copy
#define LIMIT_COUNT 0xa0
// The player's station
#define STATION_SLOT 8          // the slot of its hydrophone, -1 until it is found
#define WHEEL 0                 // the wheel: +0x2c the boat as an object, +0x5c its bearing, +0x74 its target, +0x78 working
#define MANNED 0x10
#define STATION_SHIP 0x14       // the record of the ship the wheel points at, which the range orders are about
#define STATION_CONTACT 0x18    // its contact, 0 if there is none yet
#define BOAT 4                  // the boat's sensors; its slots start at +0x40, 0x2c bytes each; +0x254 its hull
// The player's boat
#define DIESEL 0x300            // its engines
#define ELECTRIC 0x370
#define PROPELLERS 0x320        // 0x20 bytes each: +4 the engine that drives it, +0xc speed of the shaft (rad/s)
#define PROPELLER_COUNT 0x324
// Any unit: its propellers as the boat's, and
#define UNIT 0x2dd99997         // its class
#define SPEED_AHEAD 0x2a8       // m/s; the game shows it as knots:
#define KNOTS 1.94175f
#define UNIT_TYPE 0x4c          // in the unit's record, which also has its name, at +0x58
#define TURNING 0.21f           // 2 turns a minute. Below that the game, too, lets a ship's propellers fall silent
// A contact. Its place, in metres: +0x40 east, +0x48 north (both double), +0x50 up
#define CONTACT_TIME 0x34       // seconds of the game's calendar when it was last brought up to date; a range order does that first
#define CONTACT_RECORD 0xf4     // the unit's record, or that of a group
// A unit's record
#define UNIT_RECORD 0x20001000  // its class, which its first routine gives
#define UNIT_ID 0x3c            // 16 bits: its number in the game and in saved games, by which these find it again
#define CLASS_NAME 0x54
#define RECORD_OBJECT 0xbc      // its object in the scene
// Rows of Sensors.cfg
#define WAVES 3                 // "Hydrophone waves factor"
#define SPEED 4                 // "Hydrophone speed factor"
#define NOISE 7                 // "Hydrophone noise factor"

// ---- State --------------------------------------------------------------------------------------------------------------

static enum { UNTOUCHED, WAITING, ON, OFF } state;  // UNTOUCHED: nothing changed. WAITING: only the clock is in. OFF: for the whole session
static volatile LONG off_wanted;
static char reason[200];
static double now;              // seconds of mission time
static u8 *boat;                // the player's sensors, as of the last frame
static enum set fitted[SLOTS];  // the known set in each slot of the boat
static enum set best;           // the best of them: the one that counts at the wheel
static int best_slot;
static u8 *hull;                // that boat itself
static u8 *own_boat;            // its propellers can be read; 0 if not
static u8 *sound;               // SH3Sound.act
static float speed_kn = NAN;    // over the ground, smoothed
static struct {
    const char *whose;                  // the source, for the log
    const volatile float *layer, *near_surface;  // NSAP's own, as it exports them
    const volatile float *layer_depth;  // for the log only; 0 if this NSAP does not have it. NSAP leaves it at 0 while layers are switched off
    void *const volatile *works;        // where NSAP keeps the address of the boat's depth: 0 until it works
} water;
static struct { u8 *sim; float s, roughness, effect; } waves;  // sim: 0 with NSAP. Without it: seconds under way, average, and what they come to
static float layer_effect, surface_effect;  // as of this frame
static struct { u8 *sensor; float range; } changed;  // the sensor whose range is changed at this moment
static struct { u8 *sensor; float was, ours; } wheel_turn;  // the station's sensor while somebody is there: its time of a sweep, the game's and ours
static const int zeroed[] = {WAVES, SPEED, NOISE};
static struct { float *row, was[3]; } factors;       // row: 0 unless these factors are zeroed at this moment
static unsigned accepted, refused;                   // turns of the player's boat, and of any other
static int wrong_sensor;

static int readable(const void *p, int n) { return (size_t)p >= 0x10000 && !IsBadReadPtr(p, n); }

// ---- Changing the game's code -------------------------------------------------------------------------------------------

static int poke(u8 *at, const void *bytes, int n) {
    DWORD old;
    lock_code();
    int done = VirtualProtect(at, n, PAGE_EXECUTE_READWRITE, &old);
    if (done) {
        memcpy(at, bytes, n);
        VirtualProtect(at, n, old, &old);
        FlushInstructionCache(GetCurrentProcess(), at, n);
    }
    unlock_code();
    return done;
}

static struct patch { u8 *at; int n, in; u8 before[12], after[12]; } clock_patch, range_patch, turn_patch, wheel_patch, sea_patch, order_patch, notepad_show, notepad_hide;

static int put_bytes(struct patch *p, void *at, int n, const void *bytes) {
    p->at = at; p->n = n;
    memcpy(p->before, p->at, n);
    memcpy(p->after, bytes, n);
    return p->in = poke(p->at, p->after, n);
}
static int put_in(struct patch *p, void *at, int n, u8 opcode, void *to) {
    u8 jump[12];
    memset(jump, 0x90, n);
    jump[0] = opcode;
    *(int *)(jump + 1) = (int)((u8 *)to - ((u8 *)at + 5));
    return put_bytes(p, at, n, jump);
}
// Turns a call to ours in one step, so that the game, which may be running, sees the old call or the new one. 0 if it is not the call
// to `was` any more, or cannot be changed.
static int turn_call(struct patch *p, u8 *at, void *was, void *to) {
    LONG before = (LONG)((u8 *)was - (at + 5)), after = (LONG)((u8 *)to - (at + 5));
    DWORD old;
    p->at = at; p->n = 5;
    memcpy(p->before, at, 5); memcpy(p->after, at, 1); memcpy(p->after + 1, &after, 4);
    lock_code();
    p->in = VirtualProtect(at, 5, PAGE_EXECUTE_READWRITE, &old) != 0;
    if (p->in) {
        p->in = InterlockedCompareExchange((volatile LONG *)(at + 1), after, before) == before;
        VirtualProtect(at, 5, old, &old);
        FlushInstructionCache(GetCurrentProcess(), at, 5);
    }
    unlock_code();
    return p->in;
}
// If another module has put its own hook over ours, it stays; it then leads through ours, which does nothing once we are off.
static void take_out(struct patch *p) {
    if (p->in && !memcmp(p->at, p->after, p->n)) poke(p->at, p->before, p->n);
    p->in = 0;
}

// Names the place, never its address: players may post their logs. Every place has a name of its own.
static const char *differs(const char *what) {
    snprintf(reason, sizeof reason, "the game's code is not as expected: %s", what);
    return reason;
}
static const char *compare(const struct place *p, unsigned n, u8 *module) {
    for (; n--; p++) if (!readable(module + p->at, p->n) || memcmp(module + p->at, p->bytes, p->n)) return differs(p->what);
    return 0;
}
static const char *check_places(void) { return compare(places, sizeof places / sizeof *places, 0); }
static const char *check_wheel(void) {
    if (!(sound = (u8 *)GetModuleHandleA("SH3Sound.act"))) return "SH3Sound.act is not there";
    const char *why = compare(wheel_places, sizeof wheel_places / sizeof *wheel_places, sound);
    for (unsigned i = 0; !why && i < sizeof wheel_values / sizeof *wheel_values; i++)
        if (AT(u8 *, sound, wheel_values[i].at) != sound + wheel_values[i].to) why = differs("the wheel's values");
    u8 *sim = (u8 *)GetModuleHandleA("sh3sim.act");
    if (!why) why = sim ? compare(torpedo_places, sizeof torpedo_places / sizeof *torpedo_places, sim) : "sh3sim.act is not there";
    u8 *player = (u8 *)GetModuleHandleA("sound.act");
    return why ? why : player ? compare(sound_places, sizeof sound_places / sizeof *sound_places, player) : "sound.act is not there";
}

// ---- Uboot Hydrophones ----------------------------------------------------------------------------------------------------
// Guilherme Machado's module works on the same station. If it is there, ours changes nothing at all. Whether it is there goes by the
// file: the game loads modules by name, so it comes after ours, and it may not stay loaded.

#define OTHER_MOD "UbootHydro.act"
static int in_game_folder(const WCHAR *file) {
    WCHAR path[MAX_PATH + 40];
    DWORD n = GetModuleFileNameW(0, path, MAX_PATH);
    while (n && path[n - 1] != L'\\') n--;
    lstrcpyW(path + n, file);
    DWORD kind = GetFileAttributesW(path);
    return kind != INVALID_FILE_ATTRIBUTES && !(kind & FILE_ATTRIBUTE_DIRECTORY);
}
static const char *other_mod(void) {
    if (in_game_folder(L"" OTHER_MOD)) return "Uboot Hydrophones (" OTHER_MOD ") is in the game folder";
    return GetModuleHandleA(OTHER_MOD) ? "Uboot Hydrophones (" OTHER_MOD ") is loaded" : 0;
}

// ---- The water ----------------------------------------------------------------------------------------------------------

static const char *find_nsap(HMODULE m) {
    static const struct { const char *name; int needed; } values[] = {
        {"CalcEffectHydroThermalLayers", 1}, {"CalcEffectHydroUbootNearSurface", 1}, {"AddressOfUbootDepth", 1}, {"ThermalLayerCurrentDepth", 0}};
    const void *at[4];
    for (int i = 0; i < 4; i++) {
        at[i] = (const void *)GetProcAddress(m, values[i].name);
        if (!readable(at[i], 4)) at[i] = 0;
        if (at[i] || !values[i].needed) continue;
        snprintf(reason, sizeof reason, "NSAP (" NSAP ") does not have the value %s", values[i].name);
        return reason;
    }
    water.whose = "NSAP (" NSAP ")"; water.layer = at[0]; water.near_surface = at[1]; water.works = at[2]; water.layer_depth = at[3];
    return 0;
}

// Without NSAP: the game's own waves stand in for its effect near the surface, at every depth, and there is no layer.
static const char *find_waves(u8 *sim) {
    static const float none;
    if (!sim) return "sh3sim.act is not there";
    const char *why = compare(sea_places, sizeof sea_places / sizeof *sea_places, sim);
    for (unsigned i = 0; !why && i < sizeof sea_values / sizeof *sea_values; i++)
        if (AT(u8 *, sim, sea_values[i].at) != sim + sea_values[i].to) why = differs("the sea's values");
    if (why) return why;
    waves.sim = sim;
    water.whose = "the game's sea"; water.layer = water.layer_depth = &none; water.near_surface = &waves.effect; water.works = &AT(void *, sim, SEA);
    return 0;
}
static void follow_waves(float dt) {  // once per frame, while there is a sea
    u8 *sea = AT(u8 *, waves.sim, SEA);
    if (!(dt > 0) || !readable(sea + ROUGHNESS, 4)) return;
    waves.s += dt;
    waves.roughness = average_roughness(waves.roughness, AT(float, sea, ROUGHNESS), waves.s, dt);
    waves.effect = waves_effect(waves.roughness, AT(float, waves.sim, WAVES_FACTOR));
}

// Once, at the first mission. A game that has NSAP but cannot use it is not given the other source: that would hide the fault.
static const char *find_water(void) {
    HMODULE m = GetModuleHandleA(NSAP);
    if (m) {
        const char *lacks = find_nsap(m);
        if (!lacks) log_state("the water is that of NSAP (" NSAP "): its layer and its waves");
        return lacks;
    }
    if (in_game_folder(L"" NSAP)) return "NSAP (" NSAP ") is there but not loaded";
    const char *why = find_waves((u8 *)GetModuleHandleA("sh3sim.act"));
    if (!why) log_always("NSAP is not there: the waves are the game's own, and there is no layer");
    return why;
}

static const char *describe_water(void) {
    static char text[120], depth[40];
    float d = water.layer_depth ? *water.layer_depth : 0;
    if (d > 0) snprintf(depth, sizeof depth, "the layer is at %.0f m", d);
    else strcpy(depth, water.layer_depth ? "there is no layer" : "the layer's depth is unknown");
    snprintf(text, sizeof text, "water: layer effect %.4f, near-surface effect %.4f, %s", layer_effect, surface_effect, depth);
    return text;
}

// Once per frame. Returns why the mod cannot go on, or 0. Until the source works, its effects are 0: as if there were none.
static const char *read_water(float dt) {
    static DWORD last, waited;
    static float told = -1;  // the last factor in the log
    DWORD tick = GetTickCount();
    if (!*water.works) {
        if (dt > 0 && last) waited += min(tick - last, 250);  // a mission that is still loading may stand still for a while
        last = tick;
        if (waited <= WATER_WAIT_MS) return 0;
        snprintf(reason, sizeof reason, "%s does not work out its values", water.whose);
        return reason;
    }
    waited = 0;
    if (waves.sim) follow_waves(dt);
    layer_effect = *water.layer; surface_effect = *water.near_surface;
    if (!effect_makes_sense(layer_effect) || !effect_makes_sense(surface_effect)) {
        snprintf(reason, sizeof reason, "the values of %s make no sense: layer effect %g, near-surface effect %g", water.whose, layer_effect, surface_effect);
        return reason;
    }
    float leaves = water_factor(layer_effect, surface_effect);
    if (log_details() && fabsf(leaves - told) >= 0.02f) {
        told = leaves;
        log_detail("%.1f s: %s", now, describe_water());
    }
    return 0;
}

// ---- What the player's boat is ------------------------------------------------------------------------------------------

static u8 *in_slot(u8 *b, int i) { return AT(InSlot, SENSOR_IN_SLOT, 0)(b + 0x40 + 0x2c * i, 0); }

static const char *part_name(u8 *sensor) {
    u8 *part = AT(u8 *, sensor, PART);
    const char *n = readable(part, 0x20) ? AT(const char *, part, 0x1c) : 0;
    return readable(n, 8) ? n : 0;
}

static int diesels_drive(void) {
    u8 *p = own_boat ? AT(u8 *, own_boat, PROPELLERS) : 0;
    for (int i = 0; p && i < AT(int, own_boat, PROPELLER_COUNT); i++, p += 0x20)
        if (AT(u8 *, p, 4) == own_boat + DIESEL && fabsf(AT(float, p, 0xc)) > TURNING) return 1;
    return 0;
}

// The one place that decides whether the player's boat can hear at all, through this set: 0, or the reason why not. For the wheel
// and the crew alike. Another module can take the decision over here. It uses the game's own signs, not h.sie's Hydrophone Fix.
static const char *hearing_blocked(u8 *sensor) {
    if (diesels_drive()) return "the diesels drive the boat";  // selected but stopped, they don't disturb
    float height = AT(float, sensor, HEIGHT);
    if (AT(float, sensor, OUT_OF_WATER) != 0 || height > AT(float, sensor, HIGHEST) || height < AT(float, sensor, LOWEST)) return "too shallow for the set";
    return 0;
}

static struct listening listening_with(enum set s, u8 *sensor) {
    return (struct listening){.set = s, .speed_kn = speed_kn, .blocked = hearing_blocked(sensor) != 0,
                              .layer = layer_effect, .near_surface = surface_effect};
}

// ---- Deaf sectors for the crew ---------------------------------------------------------------------------------------------
// The sensor's own list of bearings is changed in its place, so the operator's sweep wastes no time on a deaf sector, and the sum with
// it, as if Sensors.dat had these bearings. Whether one ship is heard is decided in at_range_test, by the same rule as at the wheel.

static struct limits { u8 *sensor; float *at, was[4], ours[4], sum; } limits[SLOTS];

static int limits_ours(const struct limits *c, u8 *sensor) {
    return c->sensor && c->sensor == sensor && AT(float *, sensor, LIMITS) == c->at && AT(int, sensor, LIMIT_COUNT) == 2 && !memcmp(c->at, c->ours, sizeof c->ours);
}
static void set_limits(int slot, u8 *sensor) {
    struct limits *c = limits + slot;
    float ours[4], *at = AT(float *, sensor, LIMITS);
    if (!swept_sectors(fitted[slot], ours) || limits_ours(c, sensor)) return;
    if (AT(int, sensor, LIMIT_COUNT) != 2 || !readable(at, sizeof ours)) return;  // never so in OAE
    float sum = at[1] - at[0] + (at[3] - at[2]);
    if (fabsf(AT(float, sensor, ALL_SECTORS) - sum) > 0.01f) return;  // the game has not worked it out yet: next time
    c->sensor = sensor; c->at = at; c->sum = AT(float, sensor, ALL_SECTORS);
    memcpy(c->was, at, sizeof c->was); memcpy(c->ours, ours, sizeof ours);
    memcpy(at, ours, sizeof ours);
    AT(float, sensor, ALL_SECTORS) = ours[1] - ours[0] + (ours[3] - ours[2]);
    log_detail("%.1f s: the crew's sectors for %s are %g..%g and %g..%g now, were %g..%g and %g..%g", now, set_name(fitted[slot]),
               ours[0], ours[1], ours[2], ours[3], c->was[0], c->was[1], c->was[2], c->was[3]);
}
// `b`: the boat that is there at this moment. The sensors of an earlier one are gone, and ours with them.
static void limits_back(u8 *b) {
    for (int i = 0; b && i < SLOTS; i++) {
        struct limits *c = limits + i;
        u8 *sensor = in_slot(b, i);
        if (!readable(sensor, 0xac) || !limits_ours(c, sensor)) continue;
        memcpy(c->at, c->was, sizeof c->was);
        AT(float, sensor, ALL_SECTORS) = c->sum;
    }
    memset(limits, 0, sizeof limits);
}

static void find_sets(void) {
    enum set was = best;
    char said[200] = ""; int n = 0;
    for (int i = 0; i < SLOTS; i++) {
        u8 *s = in_slot(boat, i);
        fitted[i] = SET_NONE;
        if (!readable(s, 0xac) || AT(int, s, TYPE) != HYDROPHONE) continue;
        const char *part = part_name(s);
        fitted[i] = set_from_part(part);
        set_limits(i, s);
        if (n < 150) n += snprintf(said + n, sizeof said - n, "%s%.30s", n ? ", " : "", part ? part : "?");
    }
    best = best_set(fitted, SLOTS);
    for (best_slot = 0; best_slot < SLOTS - 1 && fitted[best_slot] != best;) best_slot++;
    if (best != was)
        log_detail("%.1f s: set %s (fitted: %s), base range %.1f km", now, set_name(best), n ? said : "nothing", base_range(best) / 1000);
}

static void read_speed(u8 *hull, float dt) {
    float x = AT(float, hull, 0xf4), z = AT(float, hull, 0xfc);  // m/s, east and north; the vertical part is not over the ground
    speed_kn = smooth_speed(speed_kn, sqrtf(x * x + z * z) / 0.514444f, dt);
}

// ---- Own speed, waves and the target's noise count once --------------------------------------------------------------------
// The noise factor also makes the crew deaf to a ship whose propellers turn at less than a quarter of their top speed, however near
// it is. At zero the game skips that rule.

static void factors_back(void) {
    if (!factors.row) return;
    // only what is still ours: someone else may have written there meanwhile
    for (int i = 0; i < 3; i++) if (factors.row[zeroed[i]] == 0) factors.row[zeroed[i]] = factors.was[i];
    factors.row = 0;
}
static void factors_to_zero(void) {
    float *row = ((KindRow)KIND_ROW)(HYDROPHONE);
    if (!factors.row) {
        factors.row = row;
        for (int i = 0; i < 3; i++) factors.was[i] = row[zeroed[i]];
        log_detail("%.1f s: the crew's factors for waves (%g), speed (%g) and noise (%g) are zero now", now, factors.was[0], factors.was[1], factors.was[2]);
    }
    for (int i = 0; i < 3; i++) if (row[zeroed[i]] != 0) { factors.was[i] = row[zeroed[i]]; row[zeroed[i]] = 0; }  // also if the game has read its file again
}

// ---- What a ship is and does --------------------------------------------------------------------------------------------

static int propellers_turn(u8 *unit) {
    u8 *p = AT(u8 *, unit, PROPELLERS);
    for (int i = 0; p && i < AT(int, unit, PROPELLER_COUNT); i++, p += 0x20) if (fabsf(AT(float, p, 0xc)) > TURNING) return 1;
    return 0;
}

// `unit`: 0 if it is not one with propellers.
static struct target target_from(u8 *record, u8 *unit) {
    return (struct target){.kind = kind_from_type(AT(int, record, UNIT_TYPE)), .speed_kn = unit ? AT(float, unit, SPEED_AHEAD) * KNOTS : 0,
                           .still = !unit || !propellers_turn(unit)};
}

static const char *describe(const struct target *t) {
    static char text[80];
    snprintf(text, sizeof text, "%s at %.2f kn%s", kind_name(t->kind), t->speed_kn, t->still ? ", propellers still" : "");
    return text;
}

// How many ships each one is heard with, for every set: worked out four times a second in count_groups, for the wheel and the crew.
#define MOST_SHIPS 1024
static struct { int n; double next; struct { u8 *record; float with[SET_BALKON + 1]; } ship[MOST_SHIPS]; } groups;

static float ships_together(u8 *record, enum set s) {
    for (int i = 0; record && i < groups.n; i++) if (groups.ship[i].record == record) return groups.ship[i].with[s];
    return 1;  // new within the last quarter of a second
}

static const char *describe_group(const struct target *t) {
    static char text[60];
    snprintf(text, sizeof text, "x %.3f (%.2f ships together)", group_factor(t), fmaxf(t->together, 1));
    return text;
}

// ---- The crew -----------------------------------------------------------------------------------------------------------

static void range_back(void) {
    if (changed.sensor) AT(float, changed.sensor, RANGE) = changed.range;
    changed.sensor = 0;
}

static struct { u8 *record; enum set set; int in; } seen[1024];  // for the log only; forgotten with each new boat
static int seen_n;

// One line when a ship is first met, and when it comes into or goes out of range.
static void tell_ship(u8 *record, const struct target *t, float distance, float bearing, const struct listening *l, float range, int deaf, float height) {
    int i = 0, in = distance <= range && !deaf, first = 0;
    while (i < seen_n && !(seen[i].record == record && seen[i].set == l->set)) i++;
    if (i == seen_n) {
        if (seen_n == sizeof seen / sizeof *seen) return;
        seen[seen_n].record = record; seen[seen_n].set = l->set; seen[seen_n++].in = 0; first = 1;
    }
    if (seen[i].in == in && !first) return;
    seen[i].in = in;
    const char *name = readable(record, 0x5c) ? AT(const char *, record, 0x58) : 0;
    char through[60];
    snprintf(through, sizeof through, "; let through a deaf sector, %.0f deg up", height);
    log_detail("%.1f s: crew: \"%.60s\" %s range: distance %.2f km, bearing %.0f; %s, own speed %.2f kn, %s; range %.2f km = %.1f x %.3f (speed) x %.3f (water) x %.3f (%s) %s%s",
               now, readable(name, 1) ? name : "?", in ? "comes into" : first ? "is out of" : "goes out of", distance / 1000, bearing, set_name(l->set), l->speed_kn,
               l->blocked ? "blocked" : "not blocked", range / 1000, base_range(l->set) / 1000, speed_factor(l->speed_kn), water_factor(l->layer, l->near_surface), target_factor(t), describe(t), describe_group(t),
               deaf ? "; in a deaf sector" : in_deaf_sector(l->set, bearing) ? through : "");
}

// Before the game compares a target's distance with the sensor's range. The range is also part of the chance worked out
// after that, so the sensor's own value is changed, for this one turn. A ship in a deaf sector has no range at all.
static void __cdecl at_range_test(u8 *sensor, u8 *stack) {
    if (state != ON || AT(int, sensor, TYPE) != HYDROPHONE) return;
    int slot = AT(int, stack, 0x34);
    if (!boat || AT(u8 *, stack, 0x20) != boat) { refused++; return; }
    if (slot < 0 || slot >= SLOTS || in_slot(boat, slot) != sensor) { wrong_sensor = 1; return; }
    accepted++;
    enum set s = fitted[slot];
    if (s == SET_NONE) return;
    struct listening l = listening_with(s, sensor);
    u8 *record = AT(u8 *, stack, 0xd8), *unit = AT(u8 *, stack, 0xd0);
    if (!AT(IsClass, AT(u8 *, unit, 0), 8)(unit, 0, UNIT)) unit = 0;
    struct target target = target_from(record, unit);
    target.together = ships_together(record, s);
    float distance = AT(float, stack, 0x14), bearing = AT(float, stack, 0x74), range = hearing_range(&l, &target);
    float height = asinf(fminf(fmaxf(AT(float, stack, 0x68), -1), 1)) * 57.29578f;  // from the direction to the target, a vector of length 1
    int deaf = in_deaf_sector(s, bearing) && !(let_through(s, distance, bearing, height) > 0);
    range_back();
    changed.sensor = sensor; changed.range = AT(float, sensor, RANGE);
    AT(float, sensor, RANGE) = range > 0 && !deaf ? range : -1;  // -1: not even a ship at distance zero
    if (log_details()) tell_ship(record, &target, distance, bearing, &l, range, deaf, height);
}
static void __cdecl at_turn_end(void) { range_back(); }

static void (__cdecl *c_range_test)(u8 *, u8 *) = at_range_test;
static void (__cdecl *c_turn_end)(void) = at_turn_end;
static void *after_range_test = (void *)(RANGE_TEST + 7), *after_turn_end = (void *)(TURN_END + 8);

// Each does its work with all registers saved, those for floating point too, then the instructions it took the place of. esi: the sensor.
// In between ebp points to what pushad has saved, and ebp + 36 to the game's own stack.
__declspec(naked) static void range_test_hook(void) {
    __asm {
        pushfd
        pushad
        mov ebp, esp
        sub esp, 512
        and esp, -16
        fxsave [esp]
        fninit
        fldcw word ptr [esp]
        cld
        lea eax, [ebp + 36]
        push eax
        push esi
        call dword ptr [c_range_test]
        add esp, 8
        fxrstor [esp]
        mov esp, ebp
        popad
        popfd
        fld dword ptr [esp + 14h]
        fcomp dword ptr [esi + 54h]
        jmp dword ptr [after_range_test]
    }
}
__declspec(naked) static void turn_end_hook(void) {
    __asm {
        pushfd
        pushad
        mov ebp, esp
        sub esp, 512
        and esp, -16
        fxsave [esp]
        fninit
        fldcw word ptr [esp]
        cld
        call dword ptr [c_turn_end]
        fxrstor [esp]
        mov esp, ebp
        popad
        popfd
        mov esi, dword ptr [esp + 34h]
        mov edx, dword ptr [esp + 18h]
        jmp dword ptr [after_turn_end]
    }
}

// ---- How fast the wheel turns -------------------------------------------------------------------------------------------
// While somebody is at the station, the game turns the wheel by the sum of the set's sectors in a third of its time for a sweep, by mouse
// and by order alike. It sets that third when he comes, and the whole time again when he leaves, so ours is gone then without our doing.
// The crew's chance goes by the same time, but the crew does not listen while somebody is there.

static void even_wheel(u8 *station) {
    int slot = AT(int, station, STATION_SLOT);
    u8 *sensor = AT(u8, station, MANNED) && slot >= 0 && slot < SLOTS && fitted[slot] != SET_NONE ? in_slot(boat, slot) : 0;
    float ours = sensor ? wheel_sweep(AT(float, sensor, ALL_SECTORS)) : 0;
    if (!(ours > 0)) { wheel_turn.sensor = 0; return; }
    float is = AT(float, sensor, SWEEP);
    if (wheel_turn.sensor != sensor || is != wheel_turn.ours) {  // he has just come, or come again
        wheel_turn.sensor = sensor; wheel_turn.was = is;
        log_detail("%.1f s: the wheel turns at %.1f degrees a second now, was %.1f", now, AT(float, sensor, ALL_SECTORS) / ours, AT(float, sensor, ALL_SECTORS) / is);
    }
    AT(float, sensor, SWEEP) = wheel_turn.ours = ours;
}
// `station`: the one that is there at this moment, if it is still the same boat's; else 0.
static void wheel_back(u8 *station) {
    int slot = station ? AT(int, station, STATION_SLOT) : -1;
    u8 *sensor = slot >= 0 && slot < SLOTS ? in_slot(boat, slot) : 0;
    if (sensor && sensor == wheel_turn.sensor && AT(u8, station, MANNED) && AT(float, sensor, SWEEP) == wheel_turn.ours) AT(float, sensor, SWEEP) = wheel_turn.was;
    wheel_turn.sensor = 0;
}

// ---- The wheel ----------------------------------------------------------------------------------------------------------

#define MOST_SOURCES MOST_SOUNDS  // a ship has two, hull and propellers
static struct { int n, heard, target; float bearing, less_db; double since, next_look; struct ship ship[MOST_SOURCES]; float loudness[MOST_SOURCES]; u8 *source[MOST_SOURCES]; } at_wheel;

// The record of the unit whose own object in the scene this is; 0 if it is another object.
static u8 *record_at(u8 *object) {
    u8 *owner = AT(u8 *, object, 0x20), *unit = owner ? AT(FindById, FIND_BY_ID, 0)(owner, 0, 0xa667529f, 0x7c5c6cff, 0) : 0;
    return unit ? AT(u8 *, unit, 0x28) : 0;
}

// The submarine whose engines make this sound, as an object in the scene; 0 if it is another sound. A ship's sounds are at the ship's
// own object, but a submarine's is at a part deep inside it. Fires and explosions on board are parts of it too, and stay what they are.
static u8 *submarine_of(u8 *source) {
    for (u8 *o = AT(u8 *, source, 0x2c); o; o = AT(u8 *, o, PARENT)) {
        u8 *sounds = AT(FindUnit, sound, FIND_UNIT)(o, 0, 0, SUBMARINE_SOUNDS, 3, 0);
        if (sounds) return AT(u8 *, sounds, ENGINE_SOUND) == source ? o : 0;
    }
    return 0;
}

// The record of the ship or submarine a sound source belongs to; 0 if it has none, or is the player's own boat. `object`: its own in the scene.
static u8 *record_of(u8 *source, u8 **object) {
    u8 *record = record_at(*object = AT(u8 *, source, 0x2c));
    if (record) return record;
    u8 *submarine = submarine_of(source);
    if (!submarine || submarine == AT(u8 *, hull, SCENE)) return 0;
    return record_at(*object = submarine);
}
static struct target target_at(u8 *record, u8 *object) { return target_from(record, AT(FindUnit, sound, FIND_UNIT)(object, 0, 0, UNIT, 3, 1)); }
// A ship that has gone under has one sound left, that of its breaking up, and its loudness is the game's.
static int goes_down(u8 *source) { return !strncmp((char *)source + SOUND_NAME, "Sink", 4); }

// The torpedo a sound belongs to, at any distance and of any boat; 0 if it is another sound.
static u8 *torpedo_of(u8 *place) { return AT(FindUnit, sound, FIND_UNIT)(place, 0, 0, TORPEDO, 3, 0); }

// Its motor has stopped: the range is up, it has hit without exploding, or a fault of APE's has stopped it. The game lets it sound on
// until it has sunk to 300 m or lies on the bottom. Only read: the torpedo's own routines belong to the game and to APE's Torpedo Faults.
static int is_spent(u8 *torpedo) { return AT(float, torpedo, TORPEDO_SPEED) == 0 && AT(float, torpedo, TORPEDO_RUN) > 0; }

// Is it a part of the player's boat? Its electric motors are.
static int on_own_boat(u8 *place) {
    u8 *whole = AT(u8 *, hull, SCENE);
    while (place && place != whole) place = AT(u8 *, place, PARENT);
    return place != 0;
}

static struct ship ship_from(u8 *own, u8 *other, enum set s) {
    // positions in tens of metres: +0x90 east, +0x94 up, +0x98 north; +0x74 and +0x8c: where the bow points, east and north.
    // The bearing is taken on the chart, so the boat's trim does not turn a ship that passes overhead
    float x = AT(float, other, 0x90) - AT(float, own, 0x90), y = AT(float, other, 0x94) - AT(float, own, 0x94), z = AT(float, other, 0x98) - AT(float, own, 0x98);
    struct ship ship = {.distance = 10 * sqrtf(x * x + y * y + z * z), .bearing = (atan2f(x, z) - atan2f(AT(float, own, 0x74), AT(float, own, 0x8c))) * 57.29578f};
    ship.let_through = let_through(s, ship.distance, ship.bearing, atan2f(y, sqrtf(x * x + z * z)) * 57.29578f);
    return ship;
}

// The game keeps an explosion in its list for many minutes after it has ended, at full volume. A sound that repeats never ends.
static int has_ended(u8 *source) {
    u8 *c = AT(u8 *, AT(u8 *, source, 0x88), PLAYED);
    IDirectSoundBuffer *b = c && AT(u8, c, 0) ? AT(IDirectSoundBuffer *, c, BUFFER) : 0;
    DWORD status;
    return b && !AT(u8, c, REPEATS) && SUCCEEDED(IDirectSoundBuffer_GetStatus(b, &status)) && !(status & DSBSTATUS_PLAYING);
}

// The game's list of sounds is the one place that has all ships, also for the crew, and while nobody is at the wheel.
static void count_groups(u8 *own) {
    static struct target target[MOST_SHIPS];
    static struct ship ships[MOST_SHIPS];
    static u8 *place[MOST_SHIPS];
    if (now < groups.next && now > groups.next - 1) return;
    groups.next = now + 0.25; groups.n = 0;
    for (u8 *node = AT(u8 *, sound, SOURCES); node && groups.n < MOST_SHIPS; node = AT(u8 *, node, 4)) {
        u8 *source = AT(u8 *, node, 0xc), *at = AT(u8 *, source, 0x2c), *object, *record = at ? record_of(source, &object) : 0;
        int k = 0;
        while (k < groups.n && groups.ship[k].record != record) k++;
        if (!record || k < groups.n || goes_down(source)) continue;  // one sound of each ship is enough
        groups.ship[k].record = record; place[k] = at;
        target[k] = target_at(record, object);
        groups.n++;
    }
    for (int s = SET_GHG; s <= SET_BALKON; s++) {
        int fits = 0;
        for (int i = 0; i < SLOTS; i++) fits |= (int)fitted[i] == s;
        if (!fits) continue;
        for (int i = 0; i < groups.n; i++) {
            ships[i] = ship_from(own, place[i], s);
            ships[i].ship = i + 1; ships[i].target = target[i];
        }
        count_ships(s, ships, groups.n);
        for (int i = 0; i < groups.n; i++) groups.ship[i].with[s] = ships[i].target.together;
    }
}

// The game starts the sounds of all ships in the same moment. Ships of one class at one speed then play the same file in step, and
// 48 of them add up like one ship 48 times as strong: far beyond full scale once all are heard at once. So a sound that is in step
// with another is moved to another place in its file, once. After that the two stay apart, as they have the same pitch.
static void set_apart(void) {
    static struct { DWORD at, hz; int bytes; const char *file; } s[MOST_SOURCES];
    static unsigned moved;
    int n = 0;
    for (int i = 0; i < at_wheel.n; i++) {
        u8 *c = AT(u8 *, AT(u8 *, at_wheel.source[i], 0x88), PLAYED);
        if (!c || !AT(u8, c, 0) || AT(u8, c, WHOLE) != 1 || !AT(u8 *, c, BUFFER) || AT(int, c, BYTES) < 2) continue;
        IDirectSoundBuffer *b = AT(IDirectSoundBuffer *, c, BUFFER);
        DWORD status, at, hz;
        if (FAILED(IDirectSoundBuffer_GetStatus(b, &status)) || !(status & DSBSTATUS_PLAYING) || FAILED(IDirectSoundBuffer_GetCurrentPosition(b, &at, 0)) ||
            FAILED(IDirectSoundBuffer_GetFrequency(b, &hz))) continue;
        int bytes = AT(int, c, BYTES); const char *file = (char *)c + SOUND_FILE;
        for (int k = 0; k < n; k++) {
            if (s[k].hz != hz || s[k].bytes != bytes || labs((long)(s[k].at - at)) > (long)(hz * 2 / 500) || strncmp(s[k].file, file, 200)) continue;  // 2 ms
            // steps of the golden section never come close to an earlier place for long
            float share = fmodf(++moved % 4096 * 0.61803399f, 1);
            at = (DWORD)(share * (bytes / 2 - 1)) * 2;
            IDirectSoundBuffer_SetCurrentPosition(b, at);
            break;
        }
        s[n].at = at; s[n].hz = hz; s[n].bytes = bytes; s[n++].file = file;
    }
}

// After the game's own routine, which has turned the wheel and set every source's loudness and the station's target.
static void set_loudness(u8 *wheel) {
    u8 *mission = AT(u8 *, MISSION, 0), *station = readable(mission, 0x24) ? AT(u8 *, mission, 0x20) : 0, *own = AT(u8 *, wheel, 0x2c);
    if (state != ON || !boat || !readable(station, 0x14) || AT(u8 *, station, BOAT) != boat || AT(u8 *, station, WHEEL) != wheel || !own) return;
    count_groups(own);
    at_wheel.n = at_wheel.heard = 0; at_wheel.target = -1; at_wheel.bearing = AT(float, wheel, 0x5c);
    if (AT(int, sound, SOUND_MODE) != AT_STATION || !AT(u8, wheel, 0x78) || best == SET_NONE) { at_wheel.since = now; return; }  // the game itself makes no sound then
    u8 *sensor = in_slot(boat, best_slot);
    if (!sensor) return;
    for (u8 *node = AT(u8 *, sound, SOURCES); node; node = AT(u8 *, node, 4)) {
        u8 *source = AT(u8 *, node, 0xc), *place = AT(u8 *, source, 0x2c);
        if (!place || !AT(u8 *, source, 0x88)) continue;
        struct ship ship = ship_from(own, place, best);
        ship.volume = AT(float, source, 0x90); u8 *object, *record = record_of(source, &object);
        ship.ship = (unsigned)(size_t)record;
        if (record && !goes_down(source)) {
            ship.target = target_at(record, object);
            ship.target.together = ships_together(record, best);
        }
        ship.ended = !record && has_ended(source);
        u8 *torpedo = record ? 0 : torpedo_of(place);
        ship.own_torpedo = torpedo && AT(u8 *, torpedo, FIRED_BY) == hull;
        if (torpedo && is_spent(torpedo)) ship.volume = 0;  // silent, as the game does with a ship whose propellers stand still
        if (!record && !torpedo && on_own_boat(place)) continue;  // the boat's own electric motors: the game's loudness stays
        if (at_wheel.n == MOST_SOURCES) { AT(u8, source, 0x8c) = 0; continue; }
        at_wheel.source[at_wheel.n] = source; at_wheel.ship[at_wheel.n++] = ship;
    }
    struct listening l = listening_with(best, sensor);
    int look = now >= at_wheel.next_look || now < at_wheel.next_look - 1;
    if (look || now < at_wheel.since + 0.5) set_apart();  // at first every frame, while the sounds start
    if (look || now < at_wheel.since + 0.5) {
        at_wheel.next_look = now + 0.25;
        at_wheel.less_db = too_loud(&l, at_wheel.ship, at_wheel.n);
    }
    at_wheel.target = hear_at_wheel(&l, at_wheel.bearing, at_wheel.ship, at_wheel.n, at_wheel.less_db, at_wheel.loudness);
    for (int i = 0; i < at_wheel.n; i++) {
        u8 *source = at_wheel.source[i], *voice = AT(u8 *, source, 0x88);
        float loudness = at_wheel.loudness[i];
        AT(u8, source, 0x8c) = loudness > 0;
        if (!(loudness > 0)) continue;
        at_wheel.heard++;
        AT(SetVolume, AT(u8 *, voice, 0), 0x48)(voice, 0, fminf(fmaxf(loudness * AT(float, sound, KNOB), 0), 100));  // the volume knob, as in the game
    }
    // The station's target, which "Estimate range to contact" is about: the ship the wheel points at. The game would take the loudest
    // source within 10 degrees by its own reckoning, often the boat's own motors.
    AT(u8 *, wheel, 0x74) = at_wheel.target < 0 ? 0 : at_wheel.source[at_wheel.target];
}

// The record of the ship the wheel points at, looked up anew: its sound may have gone since the wheel's last turn. 0: none.
static u8 *target_record(u8 **object) {
    if (at_wheel.target < 0) return 0;
    for (u8 *node = AT(u8 *, sound, SOURCES); node; node = AT(u8 *, node, 4)) {
        u8 *source = AT(u8 *, node, 0xc);
        if (source == at_wheel.source[at_wheel.target]) return AT(u8 *, source, 0x2c) ? record_of(source, object) : 0;
    }
    return 0;
}

// The range orders are about the station's ship. The game finds it by the ship's sound, which fails for a submarine, for the reason above
// submarine_of. So we put it there, after the game's own search in the same frame. Making a contact of it is the game's work, as for a ship.
static void point_station(u8 *station) {
    u8 *object, *contacts = AT(u8 *, CONTACTS, 0);
    if (!AT(u8, station, MANNED) || at_wheel.target < 0 || !contacts) return;
    u8 *record = target_record(&object);
    if (!record || object == AT(u8 *, at_wheel.source[at_wheel.target], 0x2c) || AT(u8 *, record, RECORD_OBJECT) != object) return;  // a ship: found by the game
    AT(u8 *, station, STATION_SHIP) = record;
    AT(u8 *, station, STATION_CONTACT) = ((FindContact)FIND_CONTACT)(contacts, 0, record);
}

// The game's routine: the instructions our jump took the place of, then the rest of it.
static void *after_wheel_entry;
__declspec(naked) static void THISCALL game_wheel(void *wheel, void *unused, float dt) {
    __asm {
        sub esp, 20h
        push ebx
        push ebp
        push esi
        jmp dword ptr [after_wheel_entry]
    }
}
static void THISCALL wheel_hook(void *wheel, void *unused, float dt) {
    game_wheel(wheel, 0, dt);
    set_loudness(wheel);
}

// The game sets the loudness of a background sound: `which` is one of the places the player can be. The station's is the sea noise.
// It is lowered here, on its way, and nowhere stored: without us the game's next call sets its own value again. The last call
// when the player leaves is let through as it is, so nothing of ours stays behind.
static void *after_background_entry;
__declspec(naked) static void THISCALL game_background(void *controller, void *unused, int which, float loudness) {
    __asm {
        mov edx, dword ptr [esp + 4]
        cmp edx, 1
        jmp dword ptr [after_background_entry]
    }
}
static void THISCALL background_hook(void *controller, void *unused, int which, float loudness) {
    int here = AT(int, sound, SOUND_MODE) == AT_STATION || AT(int, controller, FADING) > 0;
    if (state == ON && which == AT_STATION && here && boat && best != SET_NONE) loudness = fmaxf(loudness - sea_less(), 0);
    game_background(controller, 0, which, loudness);
}

// While the station is manned: one line after a second, and then every 30.
static void tell_wheel(u8 *station) {
    static double next = -1;
    if (!log_details()) return;
    if (!AT(u8, station, MANNED) || !AT(u8 *, station, WHEEL)) { next = -1; return; }
    if (next < 0) next = now + 1;
    u8 *sensor = best != SET_NONE ? in_slot(boat, best_slot) : 0;
    if (now < next || !sensor) return;
    next += 30;
    if (next <= now) next = now + 30;
    const char *why = hearing_blocked(sensor);
    struct listening l = listening_with(best, sensor);
    char target[320] = "points at no ship";
    int i = at_wheel.target;
    u8 *object, *record = target_record(&object);
    if (record) {
        const char *name = readable(record, 0x5c) ? AT(const char *, record, 0x58) : 0;
        const struct target *t = &at_wheel.ship[i].target;
        snprintf(target, sizeof target, "points at \"%.60s\" at %.1f deg, %.2f km, loudness %.1f, heard to %.2f km: x %.3f (%s) %s", readable(name, 1) ? name : "?",
                 fmodf(at_wheel.ship[i].bearing + 720, 360), at_wheel.ship[i].distance / 1000, wheel_loudness(&l, at_wheel.bearing, at_wheel.ship + i),
                 hearing_range(&l, t) / 1000, target_factor(t), describe(t), describe_group(t));
    }
    log_detail("%.1f s: wheel at %.1f: %s, own speed %.2f kn, %s; range at normal speed %.2f km = %.1f x %.3f (speed) x %.3f (water); %s; sounds heard: %d of %d, all %.1f dB down; %s", now, at_wheel.bearing,
               set_name(best), l.speed_kn, why ? why : "not blocked", hearing_range(&l, 0) / 1000, base_range(best) / 1000, speed_factor(l.speed_kn),
               water_factor(l.layer, l.near_surface), describe_water(), at_wheel.heard, at_wheel.n, at_wheel.less_db, target);
}

// ---- "Estimate range to contact" ----------------------------------------------------------------------------------------
// "Precise range to contact" uses the same routine, and is left to the game: both orders need an active sonar, and a sonar measures distance.
// The game's own figure is exact with manual targeting off. With it on, the first one is within 1%, or half the way from the stored range to
// the true one if a range is stored already, be it an estimate or another ship's.

static const char *text_at(u8 *record, int at) {
    const char *t = AT(const char *, record, at);
    return readable(t, 1) ? t : 0;
}

// The game has found the ship the wheel points at, or pointed at when the player left the station, and brought its contact up to date.
// No ship: the game has already said so, and we never get here. Stores the estimate where the game keeps its own figure, and returns 1;
// 0 leaves it to the game.
static int __cdecl at_range_order(u8 *contact, int precise) {
    u8 **mission = AT(u8 **, MISSION, 0), *own = AT(u8 *, OWN_CONTACT, 0);
    if (state != ON || !own || !mission[0]) return 0;
    double x = AT(double, contact, 0x40) - AT(double, own, 0x40), z = AT(double, contact, 0x48) - AT(double, own, 0x48), y = AT(float, contact, 0x50) - AT(float, own, 0x50);
    float distance = (float)sqrt(x * x + y * y + z * z);
    u8 *record = AT(u8 *, contact, CONTACT_RECORD);
    if (record && ((unsigned(THISCALL *)(void *, void *))AT(void *, AT(u8 *, record, 0), 0))(record, 0) != UNIT_RECORD) record = 0;
    const char *name = record ? text_at(record, 0x58) : 0;
    unsigned id = record ? AT(unsigned short, record, UNIT_ID) : 0, who = ship_identity(id, record ? text_at(record, CLASS_NAME) : 0, name);
    if (precise) {
        log_detail("%.1f s: precise range order: \"%.60s\" (%u) at %.0f m: the game's own figure", now, name ? name : "?", id, distance);
        return 0;
    }
    float error = ship_error(who, AT(int, contact, CONTACT_TIME)), said = range_estimate(distance, error);
    AT(float, mission[0], 0x64) = said;
    log_detail("%.1f s: range order: \"%.60s\" (%u) at %.0f m, error %.3f (fixed part %.3f) x %.0f m: \"%.0f\"", now, name ? name : "?", id, distance, error,
               fixed_error(who), largest_error(distance), said);
    return 1;
}
static int (__cdecl *c_range_order)(u8 *, int) = at_range_order;
static void *after_range_order = (void *)(RANGE_ORDER + 6), *range_said = (void *)RANGE_SAID;

// eax: the contact, edx: the mission; on the stack a saved register, the return address and 1 for the precise order.
// The rest of the routine expects its last saved register on the stack and the store in esi.
__declspec(naked) static void range_order_hook(void) {
    __asm {
        pushfd
        pushad
        mov ebp, esp
        sub esp, 512
        and esp, -16
        fxsave [esp]
        fninit
        fldcw word ptr [esp]
        cld
        movzx ecx, byte ptr [ebp + 44]
        push ecx
        push dword ptr [ebp + 28]
        call dword ptr [c_range_order]
        add esp, 8
        fxrstor [esp]
        mov esp, ebp
        test eax, eax
        jnz ours
        popad
        popfd
        mov ecx, OWN_CONTACT
        mov ecx, dword ptr [ecx]
        jmp dword ptr [after_range_order]
    ours:
        popad
        popfd
        push esi
        mov esi, dword ptr [edx]
        add esi, 64h
        jmp dword ptr [range_said]
    }
}

// ---- The notepad at the hydrophone --------------------------------------------------------------------------------------
// The game writes a word on it as soon as the wheel is on a ship, and its arrow and tick do something only there. So whoever turns the
// wheel reads off where the ships are. Unless the player wants it, the page keeps the notepad hidden, as the game does while nobody is
// at the station. Its texts are still filled in. Periscope and UZO have notepads and routines of their own.

static int notepad;  // the setting

static int hide_notepad(void) {
    return put_bytes(&notepad_show, (void *)NOTEPAD_SHOW, 2, "\xeb\x0b") && put_bytes(&notepad_hide, (void *)NOTEPAD_HIDE, 2, "\x90\x90");
}

// ---- Once per frame -----------------------------------------------------------------------------------------------------

static u8 *boat_now;  // the station's, in this frame
static u8 *station_now;
static void switch_off(const char *why) {
    range_back();
    int same = boat && boat == boat_now && AT(u8 *, boat, 0x254) == hull;
    wheel_back(same ? station_now : 0);
    limits_back(same ? boat : 0);
    factors_back();
    take_out(&range_patch);
    take_out(&turn_patch);
    take_out(&wheel_patch);
    take_out(&sea_patch);
    take_out(&order_patch);
    take_out(&notepad_show);
    take_out(&notepad_hide);
    take_out(&clock_patch);
    state = OFF;
    log_always("switched off for this session, hearing is the game's own again: %s", why);
}

static int engines_known(u8 *b) {
    if (!readable(b, 0x380)) return 0;
    u8 *p = AT(u8 *, b, PROPELLERS);
    int n = AT(int, b, PROPELLER_COUNT);
    if (n < 1 || n > 4 || !readable(p, 0x20 * n)) return 0;
    for (int i = 0; i < n; i++, p += 0x20) if (AT(u8 *, p, 4) != b + DIESEL && AT(u8 *, p, 4) != b + ELECTRIC) return 0;
    return 1;
}

// One line whenever hearing with the best set stops or returns.
static void tell_blocked(void) {
    static const char *was = "";
    u8 *sensor = log_details() && best != SET_NONE ? in_slot(boat, best_slot) : 0;
    const char *why = sensor ? hearing_blocked(sensor) : was;
    if (why != was) log_detail("%.1f s: %s", now, why ? why : "hearing is not blocked");
    was = why;
}

static void frame(u8 *station, float dt) {
    static double next_look;
    station_now = station; boat_now = AT(u8 *, station, BOAT);
    if (off_wanted) { switch_off("another module asked for it"); return; }
    if (wrong_sensor) { switch_off("a hydrophone in the crew's routine is not one of the player's boat"); return; }
    range_back();  // never needed so far: every turn puts its own change back

    // Whose station is it? Compared again whenever the boat changes: a new mission, or a loaded game.
    u8 *b = boat_now;
    if (!b) return;
    if (b != boat || AT(u8 *, b, 0x254) != hull) {
        u8 *mission = AT(u8 *, MISSION, 0), *own = AT(u8 *, OWN_BOAT, 0);
        boat = 0;
        if (!readable(b, 0x274) || !readable(mission, 0x24) || !readable(own, 8)) return;
        hull = AT(u8 *, b, 0x254);
        if (!hull) return;
        if (AT(u8 *, mission, 0x20) != station || AT(u8 *, own, 4) != hull || !readable(hull, 0x100)) {
            switch_off("the listening station does not belong to the player's boat");
            return;
        }
        if (state == WAITING) {  // the first mission: the last check, as other modules may have changed the code since
            const char *why = check_places();
            if (!why) why = check_wheel();
            if (!why) why = other_mod();
            if (!why) why = find_water();  // NSAP may have been loaded after us
            if (why) { switch_off(why); return; }
            after_wheel_entry = sound + WHEEL_ROUTINE + 6;
            after_background_entry = sound + BACKGROUND + 7;
            if (!put_in(&range_patch, (void *)RANGE_TEST, 7, 0xe9, range_test_hook) || !put_in(&turn_patch, (void *)TURN_END, 8, 0xe9, turn_end_hook) ||
                !put_in(&wheel_patch, sound + WHEEL_ROUTINE, 6, 0xe9, wheel_hook) || !put_in(&sea_patch, sound + BACKGROUND, 7, 0xe9, background_hook) ||
                !put_in(&order_patch, (void *)RANGE_ORDER, 6, 0xe9, range_order_hook) || (!notepad && !hide_notepad())) {
                switch_off("the game's code cannot be changed");
                return;
            }
            state = ON;
            log_state("at work since the first mission of this session");
        }
        boat = b; speed_kn = NAN; waves.s = 0; best = SET_NONE; next_look = 0; accepted = refused = 0; seen_n = 0; groups.n = 0; groups.next = 0; at_wheel.n = 0; at_wheel.target = -1; wheel_turn.sensor = 0;
        own_boat = engines_known(hull) ? hull : 0;
        if (!own_boat) log_always("the boat's engines are not as expected: the diesels will not disturb hearing");
    }
    if (dt > 0 && dt < 60) now += dt;
    const char *dry = read_water(dt);
    if (dry) { switch_off(dry); return; }
    read_speed(hull, dt);
    if (now >= next_look) {  // a set may be fitted some frames after the mission starts
        next_look = now + 1;
        find_sets();
    }
    if (best != SET_NONE) factors_to_zero(); else factors_back();
    even_wheel(station);
    point_station(station);
    tell_blocked();
    tell_wheel(station);
    if (refused > 10000 && !accepted) switch_off("the crew's routine does not work for the player's boat");
}

static void THISCALL clock_hook(void *station, void *unused, float dt) {
    ((Clock)CLOCK_ROUTINE)(station, 0, dt);
    if (state == WAITING || state == ON) frame(station, dt);
}

const char *game_start(int with_notepad) {
    notepad = with_notepad;
    const char *why = other_mod();
    if (why) return why;
    if (GetModuleHandleA(0) != (HMODULE)0x400000) return "the game is not where it is expected in memory";
    if ((why = check_places())) return why;
    u8 *call = (u8 *)CLOCK_CALL;
    if (!readable(call, 5) || *call != 0xe8 || call + 5 + AT(int, call, 1) != (u8 *)CLOCK_ROUTINE) return differs("the clock call");
    state = WAITING;  // before the call is turned: the game may be running, and the next frame ours
    if (turn_call(&clock_patch, call, (void *)CLOCK_ROUTINE, clock_hook)) return 0;
    state = UNTOUCHED;
    return "the game's code cannot be changed";
}
void game_ask_off(void) { InterlockedExchange(&off_wanted, 1); }
