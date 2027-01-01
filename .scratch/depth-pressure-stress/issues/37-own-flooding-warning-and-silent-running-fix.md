# 37: The player's own flooding warning, and Stiebler's Silent Running Fix

Type: task
Status: resolved

Map: [depth stress map](../map.md)

## Blocked by

None. Builds on [ticket 35](35-motor-room-flooding-warning-build.md) and
[gui-patcher ticket 16](../../gui-patcher/issues/16-diesel-message-in-the-players-language.md).
Reverses option (d) of [ticket 29](29-seepage-sinks-the-boat-in-silent-running.md).

## Question

1. The flooding warning was English only, while the diesel message can be the player's own
   since ticket 16. Can the warning be, too?
2. OAE ships Stiebler's Silent Running Fix on. In silent running below 100 m it pulls the
   ordered depth down, in place of water the pumps don't take out. Depth stress lets in real
   water, so with both on the boat sinks faster. The README asked the player to switch the
   fix off. Should APE do it?

## Answer

Decided with the user 2027-01-01, for v1.17.

The warning:

1. **A field "Message in the game"** under Motor damage, by the diesel message's rules: one
   line, at most 120 characters, no `%` or `|`, in the alphabet of Windows' language for
   non-Unicode programs. Empty means APE's default.
2. **Greyed out at motor damage 0**, because there is no warning then.
3. **Kept in `ape.act`**, not in `en_menu.txt`: reinstalling the game's menu files doesn't
   lose it. Unticking depth stress resets it, like the other depth stress values.
4. **Settings from v1.16 still load**; the warning is then APE's default.

The Silent Running Fix:

5. **Applying depth stress switches it off** if it is on. The review lists it. No tick box of
   its own.
6. **Unticking depth stress switches it on again**, only if APE had switched it off.
7. **If the player switches it on again** in the options program, APE switches it off at the
   next Apply.
8. **An `sh3.exe` without Stiebler's code** is left alone.

## Facts

- The switch is one byte in Stiebler's own table, at file offset `0x14FF03` (VA `0x63DF03`):
  `FF` is on, `00` is off. His code at VA `0x638752` (file offset `0x14A752`) compares it with
  `FF`. APE goes by that code, and takes any other value of the switch as not there.
- OAE ships it on; GWX-KC 2.5 and 2.7 ship it off, so nothing changes there.
- The warning, and the note that APE switched the fix off, are in a new marked struct,
  "depth-stress-extras", in `ape.act` (`src/mods/depth_stress/extras.hpp`). It is a struct of
  its own because a new field in the constants would need a new version there, and the settings
  in a v1.16 `ape.act` could then no longer be read.

## Seen in the game (2027-01-01)

- **Warning, OAE 2.0 TEST_3:** a German text of 119 characters shows whole, on two lines, umlauts
  and sharp s right. The game's own string was back 110 ms later.
- **Warning, GWX-KC 2.7:** a German text shows with its umlauts, as the room floods below 100 m.
- **The fix, OAE 2.0 TEST_3,** at 130 m, all stop, silent running: with it on and no APE, the
  ordered depth went from 130.000 to 130.426 m by game second 199, 0.0025 m a second. With depth
  stress applied and leakage 0 it stayed at 130.000 m.
- **Taking it out, OAE 1.5.2:** `sh3.exe` is byte for byte as it was.

At motor damage 0, an invalid text in the greyed field is dropped: the warning `ape.act` already
had stays, or APE's default in a new install.
