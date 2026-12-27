#ifndef APE_APE_ACT_TORPEDO_FAULTS_ADDRESSES_HPP
#define APE_APE_ACT_TORPEDO_FAULTS_ADDRESSES_HPP

// Where torpedo faults' game side (torpedo_faults.cpp) finds things in the game's files and
// objects, and the bytes that prove it. "Reference" in .scratch/torpedo-faults/PRD.md has
// the whole list.

#include <cstdint>

namespace ape {
namespace torpedo_faults {

using Address = std::uint32_t;

// sh3.exe, absolute: it always loads at its fixed base.
constexpr Address kFireFunction = 0x510A90;
constexpr Address kSingleFireCall = 0x511F1C;
constexpr Address kSalvoFireCall = 0x512297;
constexpr Address kCallLength = 5;  // E8 and a 32-bit distance
constexpr Address kLockedTarget = 0x5547EC;  // the ship the player has locked, or null
// The game's own code that reads it before a shot: mov ecx, [kLockedTarget].
constexpr Address kLockedTargetCode = 0x511C32;
constexpr std::uint8_t kLockedTargetCodeBytes[] = {0x8B, 0x0D, 0xEC, 0x47, 0x55, 0x00};
// h.sie's torpedo failure fix: its code tests this byte and does nothing at 0.
constexpr Address kHsieSwitch = 0x63CF12;
constexpr Address kHsieCode = 0x63404A;
constexpr std::uint8_t kHsieCodeBytes[] = {0x80, 0x3D, 0x12, 0xCF, 0x63, 0x00, 0xFF};

// sh3sim.act, from its load address.
struct TorpedoClass {
  const char* name;
  Address steering_slot;
  Address steering;  // what that slot holds
  Address destructor_slot;
};
constexpr int kClassCount = 4;
constexpr int kLut = 1, kFat = 2;
// The destructor slot is each table's first, so a torpedo's own first field points there.
constexpr TorpedoClass kClasses[kClassCount] = {
    {"straight-running", 0x37724, 0x2F190, 0x376B0},
    {"LUT", 0x3768C, 0x231A0, 0x37618},
    {"FAT", 0x37934, 0x231A0, 0x378C0},
    {"homing", 0x377C4, 0x236B0, 0x37750},
};
// A destructor starts with this: push esi; mov esi, ecx.
constexpr std::uint8_t kDestructorBytes[] = {0x56, 0x8B, 0xF1};

// Multiplayer.act, from its load address. hsie_fix.hpp has its values.
constexpr Address kGameMode = 0x59854;
constexpr Address kModeInObject = 0x44;  // of the object that holds it

// sh3sim.act, from its load address: the first link of the list of ships.
constexpr Address kShips = 0x44980;
constexpr Address kNextLink = 0x04;
constexpr Address kLinkShip = 0x0C;
constexpr Address kShipAheadX = 0x94;    // the direction it points in
constexpr Address kShipAheadZ = 0xAC;
constexpr Address kShipPosition = 0xB0;  // x, height, z in metres
constexpr Address kShipLength = 0x188;

// The torpedo. From its first step on, a distance is in units of 10 m.
constexpr Address kSceneObject = 0x2C;
constexpr Address kWorld = 0x48;
constexpr Address kRealism = 0x4C;
constexpr Address kOwner = 0x84;  // a boat; not set yet at the order
constexpr Address kType = 0xA8;
constexpr Address kSetDepth = 0xBC;
constexpr Address kDiveLimit = 0xC0;
constexpr Address kBlastEffect = 0xD8;  // cleared when it explodes, sinks or runs aground
constexpr Address kPistol = 0xE8;
constexpr Address kCourse = 0xF4;
constexpr Address kTimeToTarget = 0xF8;  // seconds, counting down; the dials' own without a target
constexpr Address kSpeed = 0xFC;
constexpr Address kRange = 0x100;
constexpr Address kRun = 0x104;
constexpr Address kYaw = 0x108;
constexpr Address kTurnRate = 0x110;
// Only in a FAT or LUT.
constexpr Address kPatternRadius = 0x120;
constexpr Address kPatternFirstRun = 0x124;
constexpr Address kPatternHeading = 0x128;
constexpr Address kPatternLeg = 0x12C;
constexpr Address kPatternTurn = 0x130;
constexpr Address kPatternPhase = 0x134;  // 0 to 3, in the order of Pattern::Phase
constexpr float kMetresPerUnit = 10.0f;
constexpr float kUnitsPerKnot = 0.0515f;  // per second

constexpr Address kSceneX = 0x5C;            // in the scene object
constexpr Address kSceneHeight = 0x60;
constexpr Address kSceneZ = 0x64;
constexpr Address kDudTorpedoes = 0x28;      // in the realism settings
constexpr Address kPlayerObject = 0x7F8;     // in the world
constexpr Address kBoatObject = 0x2C;        // in the boat
constexpr Address kYear = 0x82C;             // in the world; 16-bit, like the next two
constexpr Address kMonth = 0x82E;
constexpr Address kDay = 0x832;
constexpr Address kHour = 0x834;             // 16-bit, like the minute and second after it
constexpr Address kWind = 0x3D0;             // m/s
constexpr Address kScene = 0xC4;
constexpr Address kSceneOrigin = 0x2240;     // in the scene; it has a position as well
constexpr float kMetresPerDegree = 120000;

// The pistol.
constexpr Address kArmingDistance = 0x00;
// The pair before these, at 0x04, is for a contact without closing speed.
constexpr Address kDudPairs = 0x0C;
constexpr Address kMagnetic = 0x24;  // one byte
constexpr Address kMagneticPeak = 0x28;  // the strongest reading so far
constexpr Address kWaveSensitivity = 0x2C;

// The game's own instructions that use the fields above, in sh3sim.act. Each must be
// there exactly once, or the fields may not be where this code expects them. A field
// that is added here needs its instruction added, too. ?? is an address or a distance.
// docs/re-notes/12-torpedo-faults-hooks.md records the check for that.
struct FieldUse {
  const char* fields;
  const char* pattern;
};
constexpr FieldUse kSimUses[] = {
    {"the torpedo's type", "8B 83 A8 00 00 00 33 F6 83 F8 0A"},
    {"the torpedo's world and its date",
     "8B 4B 48 66 8B 81 2C 08 00 00 66 3D 97 07 77 13 75 0A 66 83 B9 2E 08 00 00 07"},
    {"the world's player object, and a boat's", "8B 42 48 8B 4B 2C 3B 88 F8 07 00 00"},
    {"the world's scene and its zero point",
     "8B 47 48 8B 90 C4 00 00 00 8B 82 40 22 00 00 D9 40 5C 83 C0 5C D8 43 5C 8D 4E 38 "
     "DC 0D ?? ?? ?? ?? DD 59 08 D9 40 04 D8 43 60 D8 0D ?? ?? ?? ?? D9 59 18 D9 40 08 D8 43 64"},
    {"the tube system's boat", "8B 37 8B 85 84 00 00 00 83 C6 58 E8"},
    {"the torpedo's realism settings",
     "33 C0 89 46 48 E8 ?? ?? ?? ?? 8D 7E 58 53 8B CF 89 46 4C"},
    {"the 'Dud torpedoes' option", "E8 ?? ?? ?? ?? 3B C3 74 39 39 58 28 8B C6 75 34"},
    {"the torpedo's owner", "3B 8D 84 00 00 00 75 17 D9 85 04 01 00 00"},
    {"the torpedo's set depth", "00 00 00 00 D9 47 60 D9 E0 D8 A5 BC 00 00 00"},
    {"the torpedo's dive limit",
     "D8 8D C0 00 00 00 D8 A5 0C 01 00 00 D9 05 ?? ?? ?? ?? D9 C1 DA E9 DF E0 F6 C4 44 7B 45"},
    {"the torpedo's course and yaw", "75 64 D9 85 F4 00 00 00 D8 A5 08 01 00 00"},
    {"the torpedo's time to the target",
     "D9 85 F8 00 00 00 D8 A4 24 AC 00 00 00 D9 95 F8 00 00 00"},
    {"the torpedo's turn rate", "D8 8D 10 01 00 00 D9 5C 24 10"},
    {"the torpedo's run, range and speed",
     "D9 85 04 01 00 00 D8 9D 00 01 00 00 DF E0 F6 C4 41 75 1C D9 05 ?? ?? ?? ?? D9 85 FC 00 00 00"},
    {"the pattern's phase", "8B 91 34 01 00 00 83 FA 03 0F 87"},
    {"the pattern's first run", "D9 81 04 01 00 00 D8 99 24 01 00 00"},
    {"the pattern's heading, turn and radius",
     "D9 81 28 01 00 00 C7 81 34 01 00 00 01 00 00 00 D8 A1 30 01 00 00 D9 99 F4 00 00 00 "
     "D9 81 FC 00 00 00 D8 B1 20 01 00 00"},
    {"the pattern's legs", "D8 99 2C 01 00 00 DF E0 F6 C4 01 75"},
    {"the torpedo's scene object and blast effect",
     "8B 45 2C 83 C0 5C 50 55 C7 85 D8 00 00 00 00 00 00 00"},
    {"the torpedo's pistol and its arming distance",
     "8B 8D E8 00 00 00 85 C9 0F 84 ?? ?? ?? ?? D9 85 04 01 00 00 D8 19"},
    {"the pistol's magnetic setting", "8A 46 24 84 C0 89 74 24 10 0F 84"},
    {"the pistol's strongest magnetic reading", "D8 59 28 DF E0 F6 C4 05 7B 42 D9 41 28"},
    {"the pistol's wave sensitivity", "D9 82 B8 0D 00 00 D8 4E 2C"},
    {"the pistol's dud angles",
     "83 C1 04 8D 9B 00 00 00 00 D8 11 DF E0 F6 C4 41 7B 0D 46 83 C1 08 83 FE 04"},
    {"the pistol's dud chances", "8B 4C 24 10 D8 5C F1 08"},
    {"the ships in their list", "8B 75 0C 8B 06 68 97 99 D9 2D"},
    {"the next ship in the list", "8B 6D 04 85 ED 0F 85 26 FE FF FF D9 44 24 10"},
    {"a ship's length", "D9 86 88 01 00 00 8B 7B 2C"},
    {"a ship's position and direction, x", "D8 8E 94 00 00 00 D8 AE B0 00 00 00"},
    {"a ship's position and direction, z", "D8 8E AC 00 00 00 D8 AE B8 00 00 00"},
};
// The same in sh3.exe. sh3sim.act doesn't use the world's hour, minute and second; this
// copies all three.
constexpr FieldUse kGameUses[] = {
    {"the game's clock",
     "66 8B 82 34 08 00 00 66 89 41 2C 8B 15 ?? ?? ?? ?? 8B 82 D8 00 00 00 "
     "66 8B 90 36 08 00 00 66 89 51 2E A1 ?? ?? ?? ?? 8B 90 D8 00 00 00 "
     "66 8B 82 38 08 00 00 66 89 41 30"},
    {"the world's wind",
     "D8 99 24 08 00 00 DF E0 F6 C4 41 0F 8A ?? ?? ?? ?? 83 FF 02 D9 81 D0 03 00 00"},
    // In the fire function, right after the part that belongs to h.sie.
    {"the tube system and its tubes",
     "8B 83 94 04 00 00 85 C0 57 74 79 8B 7C 24 10 3B B8 B0 00 00 00 7D 6D "
     "8B 88 AC 00 00 00 56 8B F7 6B F6 38 03 F1 8B 0E"},
};
// And in Multiplayer.act: the game mode is set through an interface of its object.
constexpr FieldUse kMultiplayerUses[] = {
    {"the interface to the game mode's object", "8B F9 8D 77 40 8B CE C7 07 ?? ?? ?? ?? C7 06"},
    {"the game mode in that interface",
     "83 F8 03 56 8B F1 89 46 04 C7 86 08 20 00 00 00 00 00 00 77"},
};

// An instruction that holds an address itself, `at` bytes in. That has to be the one
// expected, counted from the module's load address.
struct AddressUse {
  const char* what;
  const char* pattern;
  Address at;
  Address expected;
};
constexpr AddressUse kShipsUse = {
    "the list of ships", "8B 2D ?? ?? ?? ?? 85 ED C7 44 24 24 CD CC CC 3D", 2, kShips};
constexpr AddressUse kModeObjectUse = {
    "the game mode's object", "68 ?? ?? ?? ?? E8 ?? ?? ?? ?? 83 C4 04 B8 ?? ?? ?? ?? C2 0C 00", 14,
    kGameMode - kModeInObject};

// What the fire function's owner leads to.
constexpr Address kTubeSystem = 0x494;
constexpr Address kTubes = 0xAC;
constexpr Address kTubeSize = 0x38;  // the torpedo is each tube's first field
constexpr Address kBoat = 0x84;

}  // namespace torpedo_faults
}  // namespace ape

#endif  // APE_APE_ACT_TORPEDO_FAULTS_ADDRESSES_HPP
