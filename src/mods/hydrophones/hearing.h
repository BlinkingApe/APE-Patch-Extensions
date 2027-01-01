// The hearing model: how far the player's boat hears. A pure calculation that knows nothing of the game.
#pragma once

// From worst to best, so the best of two sets is the larger one.
enum set { SET_NONE, SET_GHG, SET_KDB, SET_BALKON };

enum set set_from_part(const char *part);  // by the name of the part fitted to the boat; SET_NONE if it is not a known set
enum set best_set(const enum set *fitted, int n);  // the one that counts at the wheel
const char *set_name(enum set s);

// What a sound comes from. Slow ships are harder to hear, merchants and warships each along a curve of their own.
enum kind { NO_SHIP, MERCHANT, WARSHIP, NEVER_HEARD };
enum kind kind_from_type(int type);  // by the game's own types of units
const char *kind_name(enum kind k);

struct target {
    enum kind kind;   // NO_SHIP: a sound that doesn't depend on speed, such as that of a ship going down
    float speed_kn;   // its real speed, either way
    int still;        // its propellers stand still: silent, even if it glides on
    float together;   // how many ships it is heard with, itself included, from count_ships(). Less than 1: alone
};
float target_factor(const struct target *t);  // 0 at rest, 1 at the kind's normal speed, never above 1.5
float group_factor(const struct target *t);   // the root of the number of ships together

// Everything the range depends on, but for the target.
struct listening {
    enum set set;
    float speed_kn;  // own speed over the ground, smoothed
    int blocked;     // nothing can be heard at all. Decided by the caller; the model does not ask why
    float layer, near_surface;  // the two effects of the water, 0 = none: NSAP's, or without it the game's waves as near_surface. Of a sound, 1 / (1 + both) is left
};

float base_range(enum set s);        // metres, for one ship at its normal speed and a stopped boat
float speed_factor(float speed_kn);  // 1 to 0
float water_factor(float layer, float near_surface);  // 1 to 0, for any value
int effect_makes_sense(float effect);  // can this be one of those effects at all?
// Without NSAP: what the waves do to the enemy's hydrophones, in the game's own way, as such an effect. `factor`: as the game keeps it, 1 / that of Sim.cfg
float waves_effect(float roughness, float factor);
// The roughness of the sea averaged over the last half minute: the new average. `s`: seconds under way, `dt` of them in this frame.
float average_roughness(float average, float roughness, float s, float dt);
float hearing_range(const struct listening *l, const struct target *t);  // metres; 0 = hears nothing. t = 0: a ship at its normal speed

// Deaf sectors, by the ship's own bearing (degrees from the bow, clockwise), not the wheel's. For the crew they are hard limits.
// The KDB has the GHG's, but lets some ships through.
int in_deaf_sector(enum set s, float bearing);
// How much of a ship is heard in a deaf sector all the same: 0 to 1. The one place that decides it. For the crew anything above 0 is
// enough; at the wheel it fades in. Only the KDB does so: ships close ahead, and ships overhead. `height`: degrees above the horizontal.
float let_through(enum set s, float distance, float bearing, float height);
// The bearings the operator's sweep goes over: two pairs, from and to. All round if the set lets some ships through a deaf sector,
// because the crew finds nothing that the sweep does not pass over. Returns 0 if the game's own stay.
int swept_sectors(enum set s, float limits[4]);
// The game turns the wheel by the sum of a set's sectors in the time of one sweep, so every set had a speed of its own. This is the time
// in seconds that gives them all the same one. `sectors`: that sum, in degrees. 0 if there is none: the game's own stays.
float wheel_sweep(float sectors);

// One sound as the boat has it. A ship has two, hull and propellers.
struct ship {
    float distance, bearing;  // metres; degrees from the bow, clockwise
    float volume;             // the game's own volume for it, 0 to 100
    unsigned ship;            // which ship it comes from, the same for both its sounds. 0: a sound that belongs to no ship. It is
                              // heard, but the wheel never points at it, and it is never counted with others
    struct target target;
    float let_through;        // the share of it that is heard in a deaf sector as well
    int own_torpedo;          // a torpedo the boat itself has fired: a deaf sector takes nothing from it
    int ended;                // it has finished playing, though the game still lists it: it does not count for too_loud()
};

// The most sounds the model takes at once; any above that are left alone.
#define MOST_SOUNDS 2048

// Ships close together in bearing are heard further away than one alone. Fills in target.together for every sound: ships are counted,
// not sounds. For the wheel and the crew alike, so it goes by the set. Under half a millisecond for 120 ships.
void count_ships(enum set s, struct ship *sounds, int n);

// What one ship sounds like with the wheel at this bearing: 0 (silent) to 100, on the game's scale, before its own volume.
// Within range it is heard at every wheel position, loudest on its bearing, unless it is in a deaf sector.
float wheel_loudness(const struct listening *l, float wheel, const struct ship *ship);
// By how many dB a large group is too loud, 0 if it is not. The same wherever the wheel points, so that the loudest point stays on
// the bearing. Takes most of a millisecond for 100 ships: a few times a second is enough.
float too_loud(const struct listening *l, const struct ship *ships, int n);
// Every ship's final loudness, 0 to 100, before the volume knob, all of them turned down by `less_db`. Returns the ship the wheel
// points at: the loudest whose maximum takes in the wheel's bearing, or -1.
int hear_at_wheel(const struct listening *l, float wheel, const struct ship *ships, int n, float less_db, float *loudness);

// How much lower the game's sea noise is set while the player listens, on the scale of loudness.
float sea_less(void);

// Own speed smoothed over a few seconds: the new value, `dt` seconds after `smoothed`.
float smooth_speed(float smoothed, float speed_kn, float dt);
