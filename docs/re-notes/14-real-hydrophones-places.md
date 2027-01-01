# RE note: Real Hydrophones' places in the game

Real Hydrophones, 2026-12-30. The code is `src/ape_act/hydrophones/game.c`, the only file with
addresses. Each place stands there with its bytes and what it does, so they are not repeated here.
The rules of hearing are in `src/mods/hydrophones/hearing.c` and hold no address. Why the feature
hooks at all: the second status note of ADR-0001.

**Proven on:**

| File | OneAlex Extended 2.0 TEST_3, SHA-256 | GWX-Knights Cross 2.5, SHA-256 |
|---|---|---|
| `sh3.exe` | `0f1176b6894d77dfb619e13798649f786a22ec892f61afe49e7aa555abfa029e` | `6b0c712c01c88fdfb5734cfb0884caae313c65caac84dd07c2add90827773190` |
| `SH3Sound.act` | `5d5d4383c596ae3b75ca65f12c44267639047e524f2fbfe393aad024c057158f` | `5d5d4383c596ae3b75ca65f12c44267639047e524f2fbfe393aad024c057158f` |
| `sound.act` | `46499265b5aa5212fa43a9fe62471eb6206ee58e33b6f693b10e719ea28e4ff3` | `460b1f5e09491e9cd7f95fe427ddb3b9c2085ee4eed5b73a8a189f9249319bd7` |
| `sh3sim.act` | `f5c9d9804a554630304ad7af0ef8e3943720f305346797fc5f42a6d784787f45` | `af9f08ed56c02b2eabdd75888d1367ed6b028ab064c65fe00eced342508de35b` |

`sh3.exe` always loads at `0x400000`, so its addresses are absolute. Offsets in the `.act` files
count from the module's load address.

## Changed in the running game

All of them or none, and only from the first mission on, but for the first one.

| Site | At | What is put there |
|---|---|---|
| The call that runs the station once per frame | `sh3.exe` `0x4B51E4` | a call to APE, which calls the game's routine |
| The crew's range test | `sh3.exe` `0x518B51` | a jump: each ship gets its own range |
| The end of a sensor's turn | `sh3.exe` `0x519186` | a jump: the set gets its own range back |
| The range order | `sh3.exe` `0x5118B1` | a jump: works out the rough estimate |
| Showing and hiding the notepad | `sh3.exe` `0x474DA6`, `0x474DCB` | the two jumps there always or never taken; left alone if the player keeps the notepad |
| The wheel's routine | `SH3Sound.act` `+0x9250` | a jump: the loudness of every sound at the station |
| The loudness of a background sound | `SH3Sound.act` `+0x22B0` | a jump: a quieter sea at the station |

Besides code, the feature changes these values in memory, and puts them back when it stops: the waves,
speed and noise factors of the hydrophone in the table of `Sensors.cfg`, and in each set its
range, its bearings, their sum and the time of a sweep.

`sh3sim.act` and `sound.act` are only read.

## The water

If `sh5.act` (the Night Surface Attack Project) is there, two of its exported values count and
nothing else: the effect of its layer and of its waves. If it is there but unusable, the feature
stays off. If it is not there, the game's own roughness of the sea in `sh3sim.act` counts, as the
enemy's hydrophones suffer it. The places for that are compared only then.

## Standing aside

If `UbootHydro.act`, `real-hydrophones.act` or `oae-hydrophones.act` lies next to `sh3.exe`,
nothing is hooked. `ape_act.log` names the file.
