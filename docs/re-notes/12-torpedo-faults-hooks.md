# RE note: torpedo faults' hooks and signatures

Torpedo faults, 2026-12-27. The code is `src/ape_act/torpedo_faults.cpp`, its addresses and
patterns are in `src/ape_act/torpedo_faults_addresses.hpp`, and the meaning of every field is in
`.scratch/torpedo-faults/PRD.md`, "Reference". This note has only what the shipped code itself
uses. Why the feature hooks at all: the status note of ADR-0001.

**Proven on:**

| File | OneAlex Extended 2.0 TEST_3, SHA-256 | GWX-Knights Cross 2.5, SHA-256 |
|---|---|---|
| `sh3.exe` | `0f1176b6894d77dfb619e13798649f786a22ec892f61afe49e7aa555abfa029e` | `6b0c712c01c88fdfb5734cfb0884caae313c65caac84dd07c2add90827773190` |
| `sh3sim.act` | `f5c9d9804a554630304ad7af0ef8e3943720f305346797fc5f42a6d784787f45` | `af9f08ed56c02b2eabdd75888d1367ed6b028ab064c65fe00eced342508de35b` |
| `Multiplayer.act` | `bba64e7abca0724e1fbcaeaab8bbcf04a332f7b6dccf1f701f0ad5a4567daf49` | `bba64e7abca0724e1fbcaeaab8bbcf04a332f7b6dccf1f701f0ad5a4567daf49` |

`sh3.exe` always loads at `0x400000`, so its addresses are absolute. Offsets in the `.act` files
count from the module's load address.

## Hooks

Four bytes each, swapped in one step. All of them or none.

| Site | At | Must hold |
|---|---|---|
| Single fire call | `sh3.exe` `0x511F1C` | `E8`, a call to `0x510A90` |
| Salvo fire call | `sh3.exe` `0x512297` | the same |
| Steering slot, straight runners | `sh3sim.act` `+0x37724` | `+0x2F190` |
| Steering slot, LUT | `sh3sim.act` `+0x3768C` | `+0x231A0` |
| Steering slot, FAT | `sh3sim.act` `+0x37934` | `+0x231A0` |
| Steering slot, homing | `sh3sim.act` `+0x377C4` | `+0x236B0` |
| Destructor slots, same order | `sh3sim.act` `+0x376B0`, `+0x37618`, `+0x378C0`, `+0x37750` | an address in `sh3sim.act` where `56 8B F1` stands |

The start of the fire function belongs to h.sie, so only the calls to it are redirected.

## One byte written

h.sie's torpedo failure fix does nothing while the byte at `sh3.exe` `0x63CF12`, in its flag
table, is 0. APE sets it in memory at each order: 0 in single player, the value it found in every
other mode. The file on disk is never changed. First, `0x63404A` must hold `80 3D 12 CF 63 00 FF`,
the test of that byte.

## Fixed addresses

| What | At | Proof |
|---|---|---|
| The ship the player has locked | `sh3.exe` `0x5547EC` | `0x511C32` holds `8B 0D EC 47 55 00`, which reads it |
| List of ships | `sh3sim.act` `+0x44980` | the signature below holds this address, 2 bytes in |
| Game mode | `Multiplayer.act` `+0x59854` | field `+0x44` of the object whose address the first signature below holds, 14 bytes in. The second gives the object's interface at `+0x40`, and the third the mode at `+4` in that |

## Signatures

Each is an instruction of the game that uses the field, so that a changed layout is noticed. `??`
is an address or a distance: it differs with where the file is loaded, or between builds.

**`sh3sim.act`**

| Proves | Signature |
|---|---|
| The torpedo's type | `8B 83 A8 00 00 00 33 F6 83 F8 0A` |
| The torpedo's world and its date | `8B 4B 48 66 8B 81 2C 08 00 00 66 3D 97 07 77 13 75 0A 66 83 B9 2E 08 00 00 07` |
| The world's player object, and a boat's | `8B 42 48 8B 4B 2C 3B 88 F8 07 00 00` |
| The world's scene and its zero point | `8B 47 48 8B 90 C4 00 00 00 8B 82 40 22 00 00 D9 40 5C 83 C0 5C D8 43 5C 8D 4E 38 DC 0D ?? ?? ?? ?? DD 59 08 D9 40 04 D8 43 60 D8 0D ?? ?? ?? ?? D9 59 18 D9 40 08 D8 43 64` |
| The tube system's boat | `8B 37 8B 85 84 00 00 00 83 C6 58 E8` |
| The torpedo's realism settings | `33 C0 89 46 48 E8 ?? ?? ?? ?? 8D 7E 58 53 8B CF 89 46 4C` |
| The 'Dud torpedoes' option | `E8 ?? ?? ?? ?? 3B C3 74 39 39 58 28 8B C6 75 34` |
| The torpedo's owner | `3B 8D 84 00 00 00 75 17 D9 85 04 01 00 00` |
| The torpedo's set depth | `00 00 00 00 D9 47 60 D9 E0 D8 A5 BC 00 00 00` |
| The torpedo's dive limit | `D8 8D C0 00 00 00 D8 A5 0C 01 00 00 D9 05 ?? ?? ?? ?? D9 C1 DA E9 DF E0 F6 C4 44 7B 45` |
| The torpedo's course and yaw | `75 64 D9 85 F4 00 00 00 D8 A5 08 01 00 00` |
| The torpedo's time to the target | `D9 85 F8 00 00 00 D8 A4 24 AC 00 00 00 D9 95 F8 00 00 00` |
| The torpedo's turn rate | `D8 8D 10 01 00 00 D9 5C 24 10` |
| The torpedo's run, range and speed | `D9 85 04 01 00 00 D8 9D 00 01 00 00 DF E0 F6 C4 41 75 1C D9 05 ?? ?? ?? ?? D9 85 FC 00 00 00` |
| The pattern's phase | `8B 91 34 01 00 00 83 FA 03 0F 87` |
| The pattern's first run | `D9 81 04 01 00 00 D8 99 24 01 00 00` |
| The pattern's heading, turn and radius | `D9 81 28 01 00 00 C7 81 34 01 00 00 01 00 00 00 D8 A1 30 01 00 00 D9 99 F4 00 00 00 D9 81 FC 00 00 00 D8 B1 20 01 00 00` |
| The pattern's legs | `D8 99 2C 01 00 00 DF E0 F6 C4 01 75` |
| The torpedo's scene object and blast effect | `8B 45 2C 83 C0 5C 50 55 C7 85 D8 00 00 00 00 00 00 00` |
| The torpedo's pistol and its arming distance | `8B 8D E8 00 00 00 85 C9 0F 84 ?? ?? ?? ?? D9 85 04 01 00 00 D8 19` |
| The pistol's magnetic setting | `8A 46 24 84 C0 89 74 24 10 0F 84` |
| The pistol's strongest magnetic reading | `D8 59 28 DF E0 F6 C4 05 7B 42 D9 41 28` |
| The pistol's wave sensitivity | `D9 82 B8 0D 00 00 D8 4E 2C` |
| The pistol's dud angles | `83 C1 04 8D 9B 00 00 00 00 D8 11 DF E0 F6 C4 41 7B 0D 46 83 C1 08 83 FE 04` |
| The pistol's dud chances | `8B 4C 24 10 D8 5C F1 08` |
| The ships in their list | `8B 75 0C 8B 06 68 97 99 D9 2D` |
| The next ship in the list | `8B 6D 04 85 ED 0F 85 26 FE FF FF D9 44 24 10` |
| A ship's length | `D9 86 88 01 00 00 8B 7B 2C` |
| A ship's position and direction, x | `D8 8E 94 00 00 00 D8 AE B0 00 00 00` |
| A ship's position and direction, z | `D8 8E AC 00 00 00 D8 AE B8 00 00 00` |
| The list of ships | `8B 2D ?? ?? ?? ?? 85 ED C7 44 24 24 CD CC CC 3D` |

**`sh3.exe`**

| Proves | Signature |
|---|---|
| The game's clock | `66 8B 82 34 08 00 00 66 89 41 2C 8B 15 ?? ?? ?? ?? 8B 82 D8 00 00 00 66 8B 90 36 08 00 00 66 89 51 2E A1 ?? ?? ?? ?? 8B 90 D8 00 00 00 66 8B 82 38 08 00 00 66 89 41 30` |
| The world's wind | `D8 99 24 08 00 00 DF E0 F6 C4 41 0F 8A ?? ?? ?? ?? 83 FF 02 D9 81 D0 03 00 00` |
| The tube system and its tubes | `8B 83 94 04 00 00 85 C0 57 74 79 8B 7C 24 10 3B B8 B0 00 00 00 7D 6D 8B 88 AC 00 00 00 56 8B F7 6B F6 38 03 F1 8B 0E` |

**`Multiplayer.act`**

| Proves | Signature |
|---|---|
| The game mode's object | `68 ?? ?? ?? ?? E8 ?? ?? ?? ?? 83 C4 04 B8 ?? ?? ?? ?? C2 0C 00` |
| The interface to the game mode's object | `8B F9 8D 77 40 8B CE C7 07 ?? ?? ?? ?? C7 06` |
| The game mode in that interface | `83 F8 03 56 8B F1 89 46 04 C7 86 08 20 00 00 00 00 00 00 77` |

**Uniqueness:** on 2026-12-27 each of the 37 signatures matched exactly once across all
executable sections of its file, in both installs, and at the same place in both. `ape.act` repeats
this check in memory at every start of the game: a signature that is missing or matches twice is
written to `ape_act.log` as a mismatch, and then nothing is hooked or written.

## When it checks

On APE's own thread, once `sh3sim.act` and `Multiplayer.act` are loaded; the game may load them after
`ape.act`. If one hasn't come within 5 minutes, the feature stays off.
