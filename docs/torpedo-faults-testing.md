# Torpedo faults: notes for testers and modders

Players don't need any of this. It covers the optional text file, the Fault Trace, and
how to force a fault. The rules themselves are in
[the PRD](../.scratch/torpedo-faults/PRD.md).

## Before you start

- Tick **Torpedo faults** in APE and apply.
- Turn on the game's **Dud torpedoes** realism option. With it off no torpedo fails, not
  even a forced one.
- Play a single mission or career. In multiplayer the feature stays out.
  h.sie's own torpedo failures then work as they did without APE.
- If `ape_act.log` says `mismatch`, this game has other code than the feature knows. It
  then changes nothing, and the line names the place that differs.

## The text file

Make a text file named `ape-torpedoes.ini` in the game folder, next to `sh3.exe`. The game
reads it once, when it starts. APE neither makes nor changes it.

```ini
[Trace]
FaultTrace=1
Seed=539
ForceFaults=dead_torpedo, none, dud

[Rates]
dead_torpedo_late=12.5
```

- Anything you leave out keeps its built-in value. Without the file there is no trace, and
  every chance is the built-in one.
- An unknown key or a bad value is ignored. `ape_act.log`, also in the game folder, says so.
- Decimals use a point (`12.5`), also on a Windows that writes `12,5`.
- A `;` starts a comment. Upper and lower case don't matter.

### `[Trace]`

| Key | Meaning |
|---|---|
| `FaultTrace` | `1` writes the trace. Default `0` |
| `Seed` | A whole number repeats the same rolls, shot by shot. `0`, the default, picks one at random. The seed used is always in the trace |
| `ForceFaults` | Which faults each shot gets. Works only with `FaultTrace=1`, and not if the trace files can't be written; `ape_act.log` says so then |

`ForceFaults` has one entry per shot, in firing order, with commas between them. The last
one repeats for all later shots.

- `none`: this shot gets no fault.
- `dead_torpedo+dud`: `+` joins one launch fault with others that need a hit or the like.
- `name:form`: picks the form of a fault that has several, for instance
  `surface_runner:leap`. Without it the form is rolled.
- A shot gets exactly what its entry names, whatever the chances, the date, the weather and
  the groups in APE say. A Standing Error, such as `depth_error`, comes on top unless its
  group is off.
- A fault that can't happen to that torpedo type is refused, and the trace says so. An
  unknown name gives that shot no fault, and `ape_act.log` says so.
- A shot the game itself refuses still uses up its entry, and so does a `launch_failure`. An
  order for a torpedo that is still blocked after one isn't a shot: it uses up nothing.

| Fault | What it does |
|---|---|
| `circular_run` | Circles to the end of its range. Forms: `at_once` (after 10 m), `later` (after 50 to 500 m) |
| `turns_back` | Turns round once, then runs straight on |
| `veers_off` | Turns 10 to 60 degrees once, then runs straight on |
| `homing_failure` | T IV, T V and T XI only. Forms: `depth` (2 to 4 m too deep or too shallow from the start; it still homes). From 400 m on, instead of homing: `circle`, `veer` (10 to 60 degrees once, then straight on), `own_boat` (homes on your own boat, but keeps its depth, so it passes over one that has dived deep) |
| `erratic_run` | Swings about its depth or course. Forms: `hunt` (in depth), `snake` (from side to side), `both`. A FAT or LUT only hunts, and its pattern goes on |
| `surface_runner` | Forms: `flat` stays about 0 to 2 m deep, deeper in rough sea, and can still hit; `leap` leaves the water 1 to 3 times, then dives to 10-15 m and stays there |
| `too_deep` | Runs 1 to 3 m deeper, on top of its depth error |
| `premature` | Explodes on the way: after arming, and before 90% of the way to the target. Without a locked target within its range: before 60% of its range |
| `program_failure` | FAT and LUT only, when the pattern should begin. Forms: `circle` (to the end of its range), `mirror` (the same pattern to the other side), `straight` (never begins it) |
| `dead_torpedo` | Leaves the tube and sinks |
| `launch_failure` | The shot doesn't leave the tube, and nothing says so. That torpedo can't be fired for 2 to 5 minutes of game time; the other tubes work |
| `stops_early` | T VII only: stops at 20 to 90% of its range and sinks |
| `dud` | Doesn't explode when it hits |
| `end_of_run` | Explodes when its range is up. Needs a torpedo that gets there: not one that hits, stops early or sinks |
| `wake_explosion` | T V, T XI only: explodes in the wake of a ship, up to 150 m behind the stern and 15 m to either side. The ship must make 4 knots, and the torpedo must be armed |
| `no_keel_explosion` | Its magnetic pistol doesn't notice a ship above it. It still explodes when it hits |
| `chain_explosion` | Together with `premature`: when it explodes, it sets off every armed torpedo of its salvo within 100 m |

A `premature` needs the pistol set to magnetic, except on a T V or T XI. Set to impact, the
torpedo drops it at the launch, and the trace says so. `no_keel_explosion` makes no difference
to an impact pistol.

`chain_explosion` goes to the shot that explodes first, not to the ones it is to set off:
`premature+chain_explosion, none, none`. Without `premature` it does nothing.

Which side, how far and from where is always rolled, so it depends on the seed and the shot.

### `[Rates]`

Chances in percent, from 0 to 100, before the **Fault rate** set in APE. They work with or
without the trace. *est.* marks an estimate: there is no direct historical source for it.

| Suffix | Rate Period |
|---|---|
| `_early` | Up to 31 May 1940 |
| `_middle` | 1 June 1940 to 31 January 1942 |
| `_late` | From 1 February 1942; the T VII on every date |

| Key | Built in | Applies to |
|---|---|---|
| `circular_run_early` | 1.5 *est.* | T I, T II, T III, FAT and LUT |
| `circular_run_middle` | 1 *est.* | The same |
| `circular_run_late` | 0.5 *est.* | The same, and the T VII |
| `turns_back_early`, `_middle`, `_late` | 0.75, 0.5, 0.25 *est.* | As above |
| `veers_off_early`, `_middle`, `_late` | 0.75, 0.5, 0.25 *est.* | As above |
| `homing_failure_homing` | 1.2 *est.* | T V, T XI |
| `homing_failure_t4` | 1.2 *est.* | T IV |
| `erratic_run_early_g7a` | 7 *est.* | T I, FAT I, LUT I |
| `erratic_run_early_g7e` | 3 *est.* | T II, T III, FAT II, LUT II |
| `erratic_run_middle`, `_late` | 1, 0.5 *est.* | As for `circular_run` |
| `surface_runner_early`, `_middle`, `_late` | 4, 2, 1 *est.* | As for `circular_run`. More in winter, in rough weather and when set shallow: see below |
| `surface_runner_homing` | 0.3 | T V, T XI |
| `surface_runner_t4` | 0.3 | T IV |
| `too_deep_middle`, `_late` | 4, 0.5 *est.* | As for `circular_run`. None in the early period |
| `premature_early` | 14 *est.* | T I, T II, T III, FAT and LUT |
| `premature_late_g7a` | 2 *est.* | T I, FAT I, LUT I from 1 August 1943 |
| `premature_late_g7e` | 1 | T II, T III, FAT II, LUT II from 1 December 1942 |
| `premature_late_g7e_rough` | 6 | Instead of that one, with wind above 10 m/s until 31 July 1943 |
| `premature_homing` | 2 | T V, T XI, whatever the pistol setting |
| `program_failure_late` | 1 *est.* | FAT and LUT. None before |
| `dead_torpedo_early`, `_middle`, `_late` | 3, 2, 0.75 *est.* | As for `circular_run` |
| `dead_torpedo_homing` | 0.9 | T V, T XI |
| `dead_torpedo_t4` | 0.9 | T IV |
| `launch_failure_early`, `_middle`, `_late` | 1, 1, 0.5 *est.* | As for `circular_run` |
| `launch_failure_homing` | 5.2 | T V, T XI |
| `launch_failure_t4` | 5.2 | T IV |
| `stops_early_t7` | 5 *est.* | T VII |
| `dud_early_below_10` | 100 | Hits at less than 10 degrees. 90 degrees is a square hit |
| `dud_early_10_21` | 75 *est.* | 10 to 21 degrees |
| `dud_early_21_50` | 33 *est.* | 21 to 50 degrees |
| `dud_early_above_50` | 10 *est.* | Above 50 degrees |
| `dud_middle_below_6`, `dud_late_below_6` | 100 | Less than 6 degrees |
| `dud_middle_6_10`, `dud_late_6_10` | 50 *est.* | 6 to 10 degrees |
| `dud_middle_above_10`, `dud_late_above_10` | 0.5 | Above 10 degrees |
| `no_keel_explosion_early` | 10 *est.* | T I, T II, T III, FAT and LUT set to magnetic |
| `no_keel_explosion_late` | 1 *est.* | The same, once the magnetic pistol is no longer withdrawn |
| `chain_explosion` | 50 *est.* | Each armed torpedo within 100 m of a premature of its salvo, any type and pistol setting |
| `wake_explosion` | 20 | T V, T XI, once, in the first wake it enters |
| `end_of_run_homing` | 50 | T V, T XI that reach the end of their range |
| `end_of_run_magnetic` | 10 *est.* | The others, set to magnetic, unless that is withdrawn |
| `end_of_run_impact` | 2 *est.* | The others set to impact, those with a withdrawn magnetic pistol, and the T IV |

`premature` and `no_keel_explosion` have no `_middle` key, because the magnetic pistol is withdrawn
for the whole of that period. `program_failure` has none because it doesn't happen before 1942.

The surface runner chances of the T I, T II, T III, FAT and LUT rise in this order: from December to
March north of 55 N to 1.5 times the period's own; then doubled for a torpedo set shallower than 3 m,
or shallower than 4 m with wind above 10 m/s; then held to 12%, before the **Fault rate**.

A Dud chance of 100 stays 100 when the **Fault rate** is below 1.0. Switching off the **Pistol**
group still removes it.

Except for the homing torpedoes, prematures happen only to a torpedo set to magnetic, and not
while its magnetic pistol is withdrawn:

| | Withdrawn |
|---|---|
| T I, FAT I, LUT I | 2 October to 7 November 1939; 1 June 1940 to 31 July 1943. At 44 knots also from 8 November 1939 to 31 May 1940 |
| T II, T III, FAT II, LUT II | 18 October to 7 November 1939; 1 June 1940 to 30 November 1942 |

A torpedo set to magnetic then explodes only on contact, whatever `ForceFaults` says. Only a
forced `premature` still happens. The withdrawal belongs to the **Pistol** group.

A Dud chance can't be higher than the one for a smaller angle. If it is, the smaller one
counts, and `ape_act.log` says so. Dates, weather limits and distances can't be changed.

## The Fault Trace

Each start of the game makes two files in `ape-torpedo-trace`, a folder in the game folder:

- `<date>_<time>-report.txt`, for people. A shot gets its block when its torpedo is gone.
- `<date>_<time>-table.tsv`, for scripts: tab-separated, one row per check or event, written
  as it happens.

Both begin with APE's version, all settings, the changed rates, the forced faults and the
seed. If the game crashes or is killed, the table is complete up to then. The report lacks
the shots that were still running.

To follow the table while the game runs, open a command prompt in the game folder:

```
powershell -NoExit "Get-Content (Get-ChildItem ape-torpedo-trace\*-table.tsv | Select-Object -Last 1) -Wait"
```

### Reading a block

```
=== SHOT 1  T II, tube 1, salvo 1, 1942-06-15 ===================
  Inputs    magnetic pistol, set 4.0 m, 30 kn, wind 0.4 m/s, 50.0 N, multiplier 1.0
            magnetic_pistol: withdrawn on this date: works as impact
  Launch    rolled 3.21, faults cover 0 to 4.25 -> dead_torpedo
            circular_run       0.50%    0.00 -  0.50
            turns_back         0.25%    0.50 -  0.75
            veers_off          0.25%    0.75 -  1.00
            erratic_run        0.50%    1.00 -  1.50
            surface_runner     1.00%    1.50 -  2.50
            too_deep           0.50%    2.50 -  3.00
            premature          0.00%    3.00 -  3.00
            dead_torpedo       0.75%    3.00 -  3.75   <<<
            launch_failure     0.50%    3.75 -  4.25
  Rolls     dud: rolled 63.91 -> fails if it hits below 6 degrees (below 6: 100.00%, 10: 50.00%, 90: 0.50%)
            no_keel_explosion: rolled 61.05 -> works (1.00%)
     0.0 s  launched: run 0.0 m, depth 0.2 m, 30.0 kn
     0.0 s  magnetic_pistol: withdrawn: explodes only on contact
     0.0 s  dead_torpedo: range set to 0 m
     0.0 s  stopped: run 0.3 m, depth 0.1 m, 0.0 kn
  RESULT    dead torpedo: sank: run 17.2 m, depth 300.0 m, 0.0 kn [check: ok]
```

- **Inputs**: what the chances depend on, then any rule that changed one, and whether the
  magnetic pistol is withdrawn.
- **Standing**: errors every torpedo of that kind has, if there are any. `depth_error` is how
  much deeper than set it runs. It never lifts a torpedo above 1 m, so the change can turn out
  smaller; the line after the launch says to what depth it steers. `pattern_drift` is how much
  deeper a FAT or LUT runs in the turns of its pattern, and for a LUT also by how much the
  whole pattern is turned (plus is to port) and how much wider its turns to port are. Only
  the first turn gets a line of its own.
- **speed**: a line after the launch, only if a G7a was switched to or from 44 knots after the
  order and that changed something. It gives the depth error and says whether the magnetic
  pistol is withdrawn, which then count instead of what stands above. The rolls stay the same.
- **Launch**: one roll, and the share of it that each fault has. A fault that can't happen to
  this type is left out. `off` means its group is switched off in APE.
- **Rolls**: made in advance. They only show if the case arises, for instance a hit.
- Then what happened, in seconds since the launch. `end_of_run` and `wake_explosion` are rolled
  only when the torpedo gets that far, so their chance and roll stand here. No line: it never did.
- A premature in a salvo lists the salvo's other torpedoes with their distance, and says which
  are in reach. Each of those has its own chance and roll in its own block. Only a salvo's first
  premature does that; a torpedo that was set off never sets off others.
- **RESULT**: the faults that came about, and how the torpedo ended. A planned premature that hit
  a ship first isn't named.

After a `launch_failure` that torpedo is blocked for a while. Each order during that time only
gets a note, between the blocks and with 0 as its shot in the table:

```
--- blocked: tube 1: order refused, this torpedo can't be fired for another 95 s of game time
```

### Outside single player

An order in multiplayer or in a replay is left to the game. It gets only a note, with 0 as
its shot in the table:

```
--- game_mode: order left alone: multiplayer
```

### Torpedoes from a save

A torpedo that was in the water when the player saved gets no shot number, no new roll and
no check. The trace has a note instead (in the table a `note` row, `loaded_torpedo`, with 0
as its shot):

```
--- loaded_torpedo: T II from a save, run 253.0 m, depth 3.2 m, 30.0 kn: the game's own failures are off, no new roll
```

- A run of 0.0 m means that it was saved after the order, but before it left its tube.
- What the save itself keeps goes on: a circling torpedo keeps circling. A fault that hadn't
  begun is gone.
- The game gives such a torpedo a new magnetic pistol, and a FAT or LUT its standard pattern,
  whatever the player had set. It does that without APE, too.
- A torpedo that was still in its tube is fired as usual afterwards, with a roll.
- Shot numbers start at 1 with each start of the game, not with each loaded save.

### `check: ok` and `MISMATCH`

Each shot checks itself: did the torpedo do what was planned, and nothing else? It compares
the real depth, course, range and ending with the plan. **Report every `MISMATCH`**, with both
trace files and `ape_act.log`. Typical ones:

| It says | It means |
|---|---|
| `... m deep after ..., 4.0 m was planned` | The wrong depth. At 25 m it is h.sie's own failure, which should be off |
| `reached its range, but planned leaps still to come` | A leaping surface runner that didn't leave the water |
| `exploded early with no ship near` | The game's own early explosion, which should be off. The coast and the sea bed can also cause it |
| `was to explode at` | A premature that didn't go off |
| `its magnetic pistol is on` | It was withdrawn or had no keel explosion, but isn't switched off |
| `hit and didn't explode, but no dud was planned` | The game's own Dud, which should be off |
| `off its planned course`, `off its planned circle`, `but swings of ... were planned`, `still running after`, `stopped after` | A fault that didn't work, or that nobody planned |

The check doesn't see everything:

- A homing torpedo steers by itself, so its course isn't checked until a fault takes over the
  steering. From then on it is. A FAT or LUT is checked against its pattern, but not for how
  wide its turns are.
- An explosion within 40 m of a ship's hull always counts as a hit.
- The trace doesn't know the angle of a hit. It gives the angle below which that torpedo
  fails.
- A torpedo that passes under a ship without its keel explosion looks like a miss. The trace
  says at the launch that the magnetic part was switched off.
