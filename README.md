# APE Patch Extensions

APE is a small suite of patches for *Silent Hunter 3* with h.sie/Stiebler hardcode patches, adding new tunable behavior — currently a reworked u-tanker hull-repair rate, a rewritten diesel-engine damage model, depth stress, historical torpedo faults, hydrophones that hear further the slower you go, and one crush-time setting for every U-boat.

## Usage

![The APE GUI patcher, with Depth Stress, Torpedo Faults and Real Hydrophones ticked](images/APE%20v1.17.png)

- **The GUI patcher** (`src/patcher_gui/`) — a standalone Windows tool you
  drop in the SH3 game root. It finds your install, shows what's currently
  applied, lets you edit the hull-repair, diesel-damage, crush-time,
  depth-stress, torpedo-fault and hydrophone settings, and commits every change as a verified write to
  `sh3.exe`, `hsie.ini`, `data/Menu/en_menu.txt`, `data/Zones.cfg` and the
  U-boats' `.zon` files. Unchecking a feature and applying it again restores the original
  bytes exactly — that's the uninstaller.
- **Depth stress** (`ape.act`) — below 100 m, and more below the player's
  tier-2 depth, the electric engine room takes on water and hull damage is
  multiplied. While that room is flooded past a threshold and the motors are
  running, both motors take damage. The chief engineer warns you once before that,
  in your own words if you like. The patcher deploys `ape.act` into the
  game folder with the player's values written in. Stock `sh3.exe` loads
  every `*.act` there at startup, so nothing else is installed.
- **Stiebler's Silent Running Fix** — in silent running below 100 m it pulls the
  ordered depth down, in place of water the pumps don't take out. Depth stress lets
  in real water, and with both on the boat sinks faster. So applying depth stress
  switches the fix off in `sh3.exe` if it is on, as in OAE (GWX-KC ships it off).
  Unchecking depth stress switches it on again, but only if APE had switched it off.
  If you switch it on again yourself, APE switches it off the next time you apply.
  APE leaves an `sh3.exe` without Stiebler's code alone.
- **Torpedo faults** (`ape.act`), by WonteR and BlinkingApe — the player's torpedoes fail in the ways the real
  ones did: circular runs, surface and deep runners, Duds, early explosions, shots
  that never leave the tube, and more, by torpedo type, date and sometimes weather.
  They replace the game's own torpedo failures and h.sie's, in the running game only.
  Five groups can be switched off one by one, and one fault rate scales every chance.
  It needs the game's "Dud torpedoes" realism option, and works in single player on
  OAE and GWX-KC 2.5 and 2.7; on any other code it changes nothing. Notes for
  testers and modders: [`docs/torpedo-faults-testing.md`](docs/torpedo-faults-testing.md).
- **Real Hydrophones** (`ape.act`), by Guilherme Machado and BlinkingApe — how far the
  player's own boat hears, at the wheel and through the crew. It depends on the boat's
  speed, the ships' speed and number, the waves, and the set: slow down to hear further.
  With the diesels driving the boat you hear nothing. You hear less at periscope depth, more
  at 20 m. Where the Night Surface Attack Project (NSAP) is installed, its layer and waves
  count: higher waves obstruct your hearing, so go down to 40 m in storms. Elsewhere the
  game's own waves count. The notepad that shows where ships are is hidden unless you keep
  it. In OAE and GWX-KC a pull-down chart takes its place, which tells a ship's speed by
  its propeller beats. How its figures are worked out: [OAE](https://blinkingape.github.io/APE-Patch-Extensions/oae/),
  [GWX-KC](https://blinkingape.github.io/APE-Patch-Extensions/kc/). There the volume
  knob switches Real High Tones: turned right (in OAE with Shift + mouse wheel, in GWX-KC by
  a click on the right side of the left knob), propellers get the high tones of real ships.
  Enemy hydrophones don't change. It is safe to enable and disable, during patrols or
  otherwise. Turn off h.sie's Hydrophone Fix: Real Hydrophones replaces it completely.
  Tested in OAE and GWX-KC 2.5 and 2.7.
- **Starboard motor zone fix** — The GWX damage model, used by OAE and GWX-KC, puts the
  starboard electric motor in the bow quarters (`data/Zones.cfg`,
  `[ElectricEngine1] Father=24`; stock SH3 has 30, the electric engine room).
  Its damage then shows in the bow quarters, and only a repair team sent
  there repairs it. This optional fix sets it back to 30, keeping the
  original as `Zones.cfg.ape-orig` for the revert. Without it, send your
  repair team to the bow quarters to fix the starboard motor.
- **No contact prompt** — the game no longer stops to ask what to do ("MERCHANT
  SPOTTED!": engage, maintain orders or dive) when a warship, merchant,
  submarine or aircraft is sighted. The boat keeps its current orders, even if
  you saved another default action. The crew still reports normally.
- **h.sie's clock code** — Depth stress reads the game clock through a small
  cave of h.sie's in `sh3.exe` (at `0x004C2115`, mirroring the clock to
  `0x0063FF80`). Some installs' `sh3.exe` lack it, GWX-KC 2.5's among them
  (GWX-KC 2.7's has it). There, checking depth stress also writes h.sie's cave bytes into `sh3.exe`,
  keeping the original as `sh3.exe.ape-orig`; unchecking depth stress puts
  both sites back and deletes the copy. APE writes it only where both sites
  hold stock code, and never touches an `sh3.exe` that already has the cave.

Diesel damage builds on h.sie's own Diesel Damage switch, which is off by
default in OAE and GWX. If the patcher shows it as unavailable, turn the
switch on in `HsieOptionsSelector`, then reopen APE. APE doesn't switch it on
for you. The only switch of h.sie's and Stiebler's that APE changes on disk is the
Silent Running Fix (see above).

The message shown when a diesel is damaged can be typed in the patcher, in any
language Windows is set up for (its language for non-Unicode programs). APE keeps a
message that is already in `en_menu.txt`, also when diesel damage is unchecked, unless it
is APE's own or h.sie's English one.

The chief engineer's flooding warning can be typed too, under Motor damage, by the same
rules: one line, at most 120 characters, no `%` or `|`. Empty means APE's own. There is no
warning while Motor damage is 0. This text is kept in `ape.act`, not in `en_menu.txt`, so
reinstalling the game's menu files doesn't lose it. Unchecking depth stress resets it, like
the other depth stress values.

## Torpedo faults in pictures

![Six ways a torpedo goes astray, seen from above](images/torpedo-paths.svg)

![Six ways a torpedo runs at the wrong depth, seen from the side](images/torpedo-depths.svg)

![How many of 100 well-aimed torpedoes fail, by type, pistol and period](images/torpedo-how-often.svg)

![The main faults and how often they strike, in three periods of the war](images/torpedo-main-faults.svg)

## Download

Pre-built patcher binaries are published under this repo's
[Releases](../../releases). Download the latest release archive, extract
the patcher exe into your SH3 install root alongside `sh3.exe`, and run it.

### Linux (Wine/Proton)

As of v1.13, APE runs under Wine's builtin `msvcr71.dll`. No DLL override
is needed.

If you applied diesel damage with v1.12 or earlier, open the v1.13 patcher
and press **Apply** once. Older versions found the C runtime's `pow` at a
fixed offset that only exists in Microsoft's own `msvcr71.dll`, so the game
crashed under Wine's version unless you set `WINEDLLOVERRIDES="msvcr71=n,b"`.
v1.13 looks `pow` up by name instead. Once you've re-applied, you can remove
that override.

## Building from source

Requires MSVC (Visual Studio Build Tools 2022 or later) with the **x86**
toolset, CMake 3.21+, Ninja, and .NET Framework 4.x tooling for the GUI
patcher.

```
cmake --preset x86-release           in a vcvars32 shell, then
cmake --build --preset x86-release   -> build\x86-release\ape.act (embedded by build.cmd)
src\patcher_gui\build.cmd            -> dist\ApePatchExtensions_v<ver>.exe
src\patcher_gui\build.cmd run        build and launch against the live install
src\patcher_gui\build.cmd test       -> dist\ApePatchExtensions_TEST-BUILD_<commit>.exe
tests\patcher_gui\run.cmd            run the patcher test suite
```

See [`src/patcher_gui/README.md`](src/patcher_gui/README.md) for the
patcher's internal shape and test conventions.

## Project layout

- `src/patcher_gui/` — the C# WinForms GUI patcher (the shipped tool).
- `src/`, `third_party/` — the C++ `ape.act` runtime module and its vendored
  dependencies (MinHook, doctest).
- `tools/re-static/` — Python static-analysis scripts used to derive and
  verify the patch manifest against real `sh3.exe` builds.
- `docs/adr/` — architecture decisions. `docs/re-notes/` — reverse-engineering
  notes behind each patch site. `CONTEXT.md` — project glossary and domain
  vocabulary.
- `.scratch/` — this project's issue tracker: PRDs and tickets as markdown,
  organized one directory per feature effort.

## Special thanks

**Stoss (M. Hamacher on YouTube)** shaped depth stress more than anyone
else, generously giving his time to correcting my misconceptions. This module wouldn't have happened without his knowledge and insight, big thanks! He also consulted for Torpedo Faults - double thanks!

**WonteR** had the original idea for Torpedo Faults and set out its scope.

**Guilherme Machado** made *Uboot Hydrophones*. The idea of Real Hydrophones and several of its figures and formulas come from that mod, including data for the propeller beat chart.

**Ocean Networks Canada** recorded the ships whose high tones you hear in Real High Tones ([CC BY 4.0](https://creativecommons.org/licenses/by/4.0/), by way of the data set [VTUAD](https://zenodo.org/records/23773305) by Yuan, Wang and Li). Changed by us: only the high tones are kept, and they follow the game's propeller beat.

**Toyota** suggested the diesel message in your own language.

## Attribution

APE's patch data (offsets, replacement bytes, and derived formulas) is
reverse-engineered from **h.sie/Stiebler**'s hardcode patches. Credit
to both for the original patch logic APE builds on. Real Hydrophones takes several
figures and formulas from **Guilherme Machado**'s *Uboot Hydrophones*, all kept in
[`src/mods/hydrophones/borrowed.h`](src/mods/hydrophones/borrowed.h), and reads the
layer and waves of **Rik007**'s *Night Surface Attack Project* where that is installed. APE does not modify or
redistribute `sh3.exe` itself — the patcher edits your own copy in place.

## License

APE's own code is licensed under the [MIT License](LICENSE). Vendored
third-party libraries under `third_party/` (MinHook, doctest) keep their own
licenses (both MIT). The high tones in `data/sounds/` come from **Ocean Networks
Canada** and are licensed CC BY 4.0: [`data/sounds/LICENSE.txt`](data/sounds/LICENSE.txt).
