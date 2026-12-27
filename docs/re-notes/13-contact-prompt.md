# RE note: the Contact Prompt ("MERCHANT SPOTTED!")

2026-12-27. Static analysis plus hidden runs of the real game on Windows. Addresses are VAs in `sh3.exe`, image base
`0x400000`; `.text` sits at its RVA in the file. The bytes at the site are identical in OAE 2.0 TEST_3 (sha256 not
recorded, md5 `61892c22...`), GWX-KC 2.5 (md5 `49c3dbd1...`) and the three h.sie 1.6E1 reference exes.

## The function

`0x47DB50` (thiscall, one argument: the contact, `ret 4`) is called from one place, `0x47E2EA`. It returns 1 for
"handled". In order:

1. No contact: closes an open prompt. Weather too rough, or `contact+0x110` set: 1, nothing shown.
2. A prompt is open already, or `[0x566044]` is set: 0.
3. The type from `contact+0xFC` (`0x47B6B0`): 0 warship, 1 merchant, 2 submarine, 3 aircraft, 4 land. Land: nothing.
4. Can a gun engage it? Aircraft: `0x4E41A0`, the flak guns. Others: `0x4E4180`, the deck gun. If not: nothing.
   So a boat without a deck gun never gets the prompt for ships (KC's VIIC in 1942, for example).
5. `0x47DC46`: the saved default, `GameplaySettings + 0xA0 + 4*type`. 0 shows the prompt; anything else runs
   `0x47B410`: 1 does nothing (Maintain current orders), 2 engages, 3 dives.

The box is group `0x3F330000` in `menu_1024_768.ini`; its texts are 2670-2678 in `en_menu.txt`.

## The saved default

`Utils.dll` reads `[MiscSettings] AlwaysAutotargeting=w,m,s,a,l` from the documents folder's
`Data/Cfg/GameplaySettings.cfg`, and only if the key is missing there from the game's own `data/cfg`. OAE TEST_2 and
TEST_3 ship `1,1,1,1,1` (never ask), KC 2.5 `0,0,0,0,0`. An existing documents file wins, so shipping the value cannot
switch the prompt off reliably.

## The patch

At `0x47DC46`, `call GetGameplaySettings` (`E8 75 10 09 00`) becomes `jmp 0x47DC1B` and nops (`EB D3 90 90 90`).
`0x47DC1B` is the function's own exit for "handled, nothing shown", with the same registers on the stack. Neither the
prompt nor a saved Engage or Dive is reached. The site covers `0x47DC1B`-`0x47DC55`, so the exit is checked too.

## Runs

Each run logged every call of `0x47DB50`, whether the box was open after it, and the boat's depth. The exes were
patched by `PatchSession`.

| Game | Saved default | Option | Units sighted | Result |
|---|---|---|---|---|
| OAE | ask | off | merchant; warship; aircraft (one run each) | prompt each time (the merchant on a build before this one) |
| OAE | dive | off | merchant | no prompt, boat dives to 10.7 m in 90 s |
| OAE | dive | on | all three | no prompt, stays at 5 m |
| OAE | engage | on | all three | no prompt |
| KC | ask | off | merchant; warship; aircraft (one run each) | prompt each time |
| KC | dive | on | all three | no prompt, stays at 5 m |

Not run: a submarine contact (same path as a ship), careers. No "Ship spotted" text line showed in these missions,
with the option or without it, so the crew's sighting report itself was not seen in either.
