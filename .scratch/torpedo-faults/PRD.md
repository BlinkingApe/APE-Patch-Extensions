# Torpedo Faults: spec

Status: ready-for-agent

Written 2026-12-26 by an agent, for whoever builds the feature. It stands alone: the builder needs no other document. The ticket numbers it mentions belong to the design work, which isn't published ([What may go public](#what-may-go-public)).

**Labels**
- **[agent]**: decided by an agent while the user was away. The user can overrule it; the reason is given.
- *est.*: a rate or range with no direct historical source.
- **[user, 2026-12-27]**: decided by the user after feedback on the first test build. It replaces what stood there before.
- **[unseen]**: follows from the code or from a proven part, but nobody has watched it happen in the game.

**Terms**
- **Torpedo Fault**: any way a fired torpedo departs from its orders. A miss from bad aim is not one.
- **Dud**: the torpedo hits its target and does not explode. Only that.
- **Rate Period**: one of three parts of the war that set how often faults happen: Early, Middle and Late.
- **Expected Failure Rate**: the share of well-aimed shots that any fault spoils, for a square hit in calm weather outside winter, at a normal depth setting. The standing depth error is left out.
- **Standing Error**: every torpedo it applies to has it, in some measure.
- **Launch Fault**: settled when the shot is ordered. A torpedo has at most one. It may show later in the run.
- **Situational Fault**: can only happen once the torpedo reaches a certain point, such as a hit or the end of its range.
- **Fault Trace**: the testing record of one shot.
- **Shot**: one torpedo ordered to fire. **Stock**: the game's own behaviour. **h.sie**: the hardcode patch in both supported installs, which has its own torpedo failure fix.

## Problem Statement

Torpedoes in the early war, and later in smaller ways, were unreliable. Silent Hunter 3 shows little of that:

- Stock has two failures only: Duds at glancing angles and magnetic pistols set off by waves. h.sie adds a fake one that sends the torpedo to 25 m. In rough sea that hits nearly every torpedo set shallow, whatever the date.
- Circular runs, surface runners, dead torpedoes, tube failures, deep runners and pattern failures don't exist.
- Turning the game's "Dud torpedoes" option off doesn't switch failures off. It cuts stock's to a quarter and leaves h.sie's alone.
- Failures follow the weather more than the history, so a player can't learn what a commander in 1940 or 1943 would have known.

## Solution

A new feature in APE, **Torpedo faults**, off by default. When it is on, it is the only source of torpedo failures for the player's boat. Stock's and h.sie's are switched off in memory and return when the feature is removed.

- Twenty kinds of fault, by torpedo type, date and sometimes weather. Well-aimed impact shots fail in about 25% of cases up to May 1940 (magnetic 35-39%), 12% up to January 1942 and 5% after that. See [Expected Failure Rate](#expected-failure-rate).
- The player is told nothing in the game. They see what a crew could see: a thud, a torpedo circling back, silence.
- In the APE window: a tick box, a switch for each of five fault groups, and one rate multiplier.
- The game's own "Dud torpedoes" option is the master switch. Off means no faults at all.
- Testers can log every chance and roll, and force faults, through an optional text file.

Supported: **OAE 2.0 TEST_3** and **GWX-KC 2.5**, single player.

## User Stories

### Playing

1. As a player, I want some of my torpedoes to fail in ways that happened historically, so that attacks carry real uncertainty.
2. As a player, I want failure rates to follow the date, so that early war feels different from 1943.
3. As a player, I want rates to depend on the torpedo type, so that choosing a T I, T II or T V matters.
4. As a player, I want a torpedo to be able to circle back at me, so that I have a reason to dive or move after firing.
5. As a player, I want some torpedoes to run on the surface, so that I can see one go wrong and the target may see it too.
6. As a player, I want some torpedoes to run deeper than set, so that shallow targets are a risk.
7. As a player, I want impact pistols to fail more at glancing angles, so that a square hit is worth manoeuvring for.
8. As a player, I want magnetic pistols to explode early at the historical rates, so that using them is a gamble.
9. As a player, I want the magnetic setting to do nothing in the months it was banned, so that the ban matters even if I forget it.
10. As a player, I want one premature in a salvo to be able to set off its neighbours, so that a tight salvo has a drawback.
11. As a player, I want a shot to fail to leave the tube now and then, so that I need a second plan.
12. As a player, I want the other tubes to keep working when one fails, so that a failure costs one torpedo and not the attack.
13. As a player, I want FAT and LUT torpedoes to go wrong in their pattern, so that they aren't perfect weapons.
14. As a player, I want a T V to be able to turn on my own boat, so that diving after firing is a sensible habit.
15. As a player, I want to escape a T V homing on me by diving deep, so that the danger can be survived.
16. As a player, I want a Dud to keep its thud and splash, so that I can tell a Dud from a miss as a crew would.
17. As a player, I want no message naming a fault, so that I have to work it out.
18. As a player, I want torpedoes without a fault to behave exactly as before, so that my aiming skill still counts.
19. As a player, I want the old failures gone while this is on, so that failures aren't counted twice.
20. As a player, I want to load a save without the old failures creeping back, so that the rates stay right.
21. As a player, I want faults in single missions and in careers, so that it works wherever I play.
22. As a player, I want the "Dud torpedoes" option off to mean no faults, so that I have a switch inside the game.
23. As a multiplayer user, I want the feature to stay out of multiplayer, so that games between players are unaffected.

### Setting it up

24. As a player, I want to tick one box in APE, so that I don't edit files.
25. As a player, I want the feature unticked by default, so that updating APE doesn't change my game.
26. As a player, I want to switch off fault groups I dislike, such as course faults, so that I keep the rest.
27. As a player, I want one multiplier for all rates, so that I can make faults rarer or more common without knowing the numbers.
28. As a player, I want APE to tell me the "Dud torpedoes" option must be on, so that I don't think the feature is broken.
29. As a player, I want APE to say in plain words what will change before I press Apply, so that I know what I'm agreeing to.
30. As a player, I want APE to warn me that a faulty torpedo can sink me, so that losing a career this way isn't a surprise.
31. As a player, I want unticking the box and applying to restore my game fully, so that I can try it without risk.
32. As a player, I want APE to show my current settings when I open it again, so that I can adjust them.
33. As a depth stress user, I want both features to work alone or together, so that I'm not forced into either.
34. As a depth stress user, I want my old settings kept when I update APE, so that I don't enter them again.
35. As a player, I want a readme that explains silent refusals, the blocked tube and the magnetic ban, so that I don't report them as bugs.
36. As a player with an unsupported install, I want the feature to do nothing, rather than break my game.

### Modding and testing

37. As a modder, I want to change individual rates in a text file, so that I can tune them without building APE.
38. As a modder, I want estimates marked as estimates, so that I know which numbers are open to change.
39. As a tester, I want every chance, roll and outcome logged, so that I can tell a fault from a bug.
40. As a tester, I want to force a chosen fault on a chosen shot, so that I don't have to fire hundreds.
41. As a tester, I want to choose which form a fault takes, so that I can see each one.
42. As a tester, I want to fix the seed, so that I can repeat a run's rolls.
43. As a tester, I want each shot to check itself, so that a mismatch between plan and behaviour stands out.
44. As a tester, I want a table that scripts can read, so that many runs can be checked at once.

### Maintaining

45. As the APE maintainer, I want all rules and rolls in a part that needs no running game, so that they can be unit tested.
46. As the APE maintainer, I want nothing hooked unless the feature is ticked, so that other users carry no risk.
47. As the APE maintainer, I want the feature to check the game's bytes first and log what didn't match, so that an unknown build is safe.
48. As the APE maintainer, I want the torpedo code kept separate, so that the OAE team could adopt it later.

## Implementation Decisions

### Where it lives

- A feature inside `ape.act`, with its own source folder and its own marked settings block. No second module.
- `ape.act` is deployed when depth stress **or** torpedo faults is on, and deleted when neither is. The patcher currently treats "`ape.act` exists" as "depth stress is on", so deploying, reading back and deleting must learn about two features.
- **[agent]** Whether each feature is on needs an explicit flag. An `ape.act` from before this feature has none, and must read back as depth stress on, torpedo faults off, with the player's depth values kept. Suggested: a new small block with both flags, leaving the depth stress block and its version alone. Raising that version would make older files unreadable.
- h.sie's clock code stays tied to depth stress. Torpedo faults doesn't need it.
- The feature hooks game functions, which APE otherwise never does, and reads an optional config file, which APE otherwise doesn't have. **Record both exceptions in APE's decision records** (0001 and 0006) when the build starts.
- Settings are read once, at game start.

### Three parts

1. **The rules (pure)**. No Windows calls, no game memory, no files. It has two entry points:
   - *Shot ordered*: takes the settings, the seed and the shot's inputs; returns "fire" or "refuse" and the shot's plan.
   - *Step*: takes the plan and what the torpedo is doing now, including nearby ships' wakes; returns the values to write, whether the game's own steering should run, which neighbours to mark, and the trace rows.
   It also parses the text file and formats both trace files, as text in and text out.
2. **The game side**. Hooks, byte checks, reading and writing memory, the shot table. No rules.
3. **The patcher**. Deploys, reads back, reviews.

### When a shot is ordered

The two places in the game that call its fire function are redirected to a wrapper. For each shot the wrapper:

1. Passes straight through if the game mode isn't single player, or the shot isn't the player's. **[agent]** For the game mode the trace gets one note, without a shot number, so that a tester can see the feature staying out (ticket 33).
2. If the torpedo is still blocked by an earlier failure to launch, refuses silently. This doesn't count as a shot.
3. Discards any table entry for this torpedo and starts a new one. Addresses are reused, so an old entry must never survive.
4. Gives it a shot number and a salvo number. All shots of one salvo share a number.
5. If "Dud torpedoes" is on, rolls the Launch Fault and everything else it can, from the values at the order.
6. For a failure to launch: refuses, drops the entry, starts the block.
7. Otherwise **calls** the original and reads its answer. Any answer but 0 is a refusal by the game: drop the entry.

Refusing one shot of a salvo doesn't stop the others. The next torpedo takes the refused one's place in the fan, and the last place stays empty. That is accepted. A refusal by the game for a damaged torpedo room (answer 9) does end the salvo; that is the game's own behaviour.

**[agent]** A blocked or failed shot from a damaged room gives silence instead of "Too much damage". Accepted: it is rare, lasts minutes, and avoiding it means reading more of the game's memory.

### When a torpedo runs

One hook on the game's own per-step steering call covers everything after the order. The game splits time into steps of at most 0.05 s, also under time compression.

- **First step, torpedo in the table**: switch stock's failures off, then read the torpedo again and apply the plan to what is really there. Depth, speed, pistol and pattern can change between order and launch.
- **Speed switched after the order**: a G7a's 44 knots have a depth error range and a withdrawal of their own. **[agent]** Both follow the speed at the first step, by the same rolls. A magnetic premature is dropped if the pistol is withdrawn at the new speed, unless a tester forced it; switching from a withdrawn speed adds none. Reason: the plan has to fit the torpedo that is really there (ticket 33).
- **First step, not in the table**: see [Saves](#saves).
- **Later steps**: carry out the plan.
- **Pistol switched to impact after the order**: a magnetic premature is dropped, with no new roll. Switching to magnetic adds none. **[agent]** This is for the G7a and G7e; a homing torpedo's premature doesn't depend on the setting.
- Table entries are dropped in the torpedo's destructor, not only when it explodes.

### Switching the old failures off

- **Stock**: at each player torpedo's first step, overwrite its Dud chances and set its wave sensitivity to 0. This happens **whether "Dud torpedoes" is on or off**, so that off really means none. Nothing needs undoing.
- **Never read or scale stock's Dud chances.** On a T V the last one is uninitialised memory (44, -41 and 1.8e31 were seen). Always overwrite.
- **h.sie**: one byte in memory, set to 0 after our hooks are in, so a failed start leaves its fix working. Setting its ini rates to 0 isn't enough: very shallow settings would still fail 98% of the time. APE never changes h.sie's switches on disk. In GWX-KC the byte is already 0.
- **[agent]** That byte applies to the whole game, multiplayer included. So an order in any other mode puts the original value back first, and a single-player order sets it to 0 again. Otherwise the feature would change multiplayer after all. [unseen]
- **Keep**: hits inside the arming distance, sea-bed contact and the gyro angle limit. They are rules, not failures.
- The torpedoes of other boats are never touched.

### Torpedo types

| Family | Types |
|---|---|
| G7a | T I, FAT I, LUT I |
| G7e | T II, T III, FAT II, LUT II |
| Contact homing | T IV |
| Homing | T V, T XI (the T XI never saw combat; it behaves like a T V) |
| Walter | T VII |

**[user, 2026-12-27]** Three Rate Periods: **Early** up to 31 May 1940, **Middle** from 1 June 1940 to 31 January 1942, **Late** from 1 February 1942. The T VII always counts as Late. "Rough" is wind above 10 m/s.

### Launch Faults: one roll, at most one fault

Chance in percent per torpedo. The first column is the name used in the trace and the text file.

| Name | Fault | Group | Early | Middle | Late | T V, T XI | T IV |
|---|---|---|---|---|---|---|---|
| `circular_run` | Circular run, *est.* | Course | 1.5 | 1 | 0.5 | - | - |
| `turns_back` | Turns back, *est.* | Course | 0.75 | 0.5 | 0.25 | - | - |
| `veers_off` | Veers off course, *est.* | Course | 0.75 | 0.5 | 0.25 | - | - |
| `homing_failure` | Homing steering failure, *est.* | Course | - | - | - | 1.2 | 1.2 |
| `erratic_run` | Erratic run, *est.* | Depth | G7a 7, G7e 3 | 1 | 0.5 | - | - |
| `surface_runner` | Surface runner | Depth | 4 *est.* | 2 *est.* | 1 *est.* | 0.3 | 0.3 |
| `too_deep` | Runs far too deep, *est.* | Depth | - | 4 | 0.5 | - | - |
| `premature` | Premature | Pistol | 14 *est.* if magnetic | - (withdrawn) | see below | 2 | - |
| `program_failure` | Program failure, FAT and LUT, *est.* | Pattern | - | - | 1 | - | - |
| `dead_torpedo` | Dead torpedo | Propulsion and launch | 3 *est.* | 2 *est.* | 0.75 *est.* | 0.9 | 0.9 |
| `launch_failure` | Failure to launch | Propulsion and launch | 1 *est.* | 1 *est.* | 0.5 *est.* | 5.2 | 5.2 |
| `stops_early` | Stops early, T VII, *est.* | Propulsion and launch | - | - | 5 | - | - |

- **Magnetic premature, Late**: G7e 1% from December 1942, and 6% in rough weather until 31 July 1943. G7a 2% *est.* from August 1943. Only if set to magnetic and not withdrawn.
- **Surface runner, G7a and G7e**: 1.5 times the period's own chance from December to March north of 55 N. Then doubled if set shallower than 3 m, or shallower than 4 m in rough weather. At most 12% before the multiplier.
- **[agent]** A torpedo set to impact shows its premature at 0%, not as impossible, so that a tester can still force it. The torpedo then drops it at the launch, by the rule in [When a torpedo runs](#when-a-torpedo-runs).
- **T VII**: the Late rates for circular run to dead torpedo and failure to launch, too deep included, plus stops early. **[agent]** No premature, no Dud, and a flat 1% for surface running: the decisions give those rules to the G7a and G7e only.
- **Totals of the Launch Faults**, in calm weather outside winter: Early G7a 18% (32% if magnetic), G7e 14% (28%); Middle 12%; Late 4.25% (FAT and LUT 5.25%), plus the late premature if magnetic; T V and T XI 9.6%; T IV 7.6%; T VII 9.25%.
- **[agent]** The groups follow the design reference, so erratic runs belong to Depth and homing failures to Course. Stops early joined Propulsion and launch.

### What each Launch Fault does

Ranges are spread evenly and sides are 50:50 unless stated. These ranges are built in; only the chances can be edited.

| Fault | Starts | Then |
|---|---|---|
| Circular run | Half at 10 m of run, half at 50-500 m | Circles to the end of its range, radius 95-170 m |
| Turns back | 100-1500 m | One swing of 120-200 degrees, then straight |
| Veers off course | 100-1500 m | One turn of 10-60 degrees, then straight |
| Erratic run | 50 m, once the first turn is finished | A third hunt in depth by 1-2.5 m either side; a third snake by 5-15 degrees either side, 8-20 s per leg; a third do both |
| Surface runner | At launch | Half steer for depth 0 (`flat`): they stay about 0-2 m deep, deeper in rough sea, and can still hit. Half leap (`leap`) out of the water 1-3 times, then dive to 10-15 m for good |
| Runs far too deep | At launch | 1-3 m deeper, on top of the normal depth error |
| Dead torpedo | At launch | Coasts about 17 m and sinks |
| Stops early | At 20-90% of its range | Stops and sinks; no end-of-run explosion |
| Failure to launch | At the order | Refused silently. That torpedo is blocked for 2-5 minutes of game time, then can be fired again with a fresh roll |
| Premature | Between arming and 90% of the way to the target | Explodes. No usable time to target: up to 60% of the range. Target nearer than the arming distance: just after arming |
| Homing failure, depth half | At launch | 2-4 m off, up or down; always down if up would rise above 1 m |
| Homing failure, steering half | At 400 m, where homing begins | A third circle (95-170 m), a third veer 10-60 degrees, a third home on the own boat |
| Program failure | When the pattern would begin | A third circle (95-170 m), a third mirror the pattern, a third run straight on |

Details that matter:

- **Dive angle**: TEST_3 limits torpedoes to 3 degrees, so depth changes slowly. Keep that, except for a leaping surface runner, which gets **12 degrees**.
- **Hunting**: aim 10 m past the wanted depth and turn round on reaching the swing. That gave the wanted swing at about 13 s each. Keep the centre at least the swing plus 0.5 m deep, so it doesn't break the surface.
- **Snaking**: make the first leg half as long as the rest, or the whole snake lies to one side of the course.
- **Leaping**: aim 8 m above the water until it is out, then down to 5 m, then up again. It left the water every 7-9 s and stayed stable, also in rough sea. **[agent]** It starts by going down to 5 m: in rough sea the tube itself can be out of the water, which counted as a leap.
- **[user, 2026-12-27]** Both forms stay as built. The leaper's final dive is our own choice; no source describes it.
- **FAT and LUT**: when a steering fault starts, the pattern stops. An erratic FAT or LUT only hunts in depth, because the pattern waits for an exact course and snaking would upset it. **[agent]** Forced to snake, it hunts and the trace says so. Neither it nor a surface runner goes deeper in the turns: both already keep to a depth of their own.
- **Mirrored pattern**: both the turn angle and the leg heading must be mirrored. Changing the turn alone only makes the first turn come earlier.
- **Homing torpedoes**: a steering fault must replace the game's homing code, which otherwise sets the course again every 2 s.
- **Homing on the own boat**: aim at the boat every 2 s and keep the torpedo's depth, so that diving deep escapes it.
- **Premature**: the game's time to the target means something only while the player has a target locked. Without one it is whatever the dials were left at (31 s in an empty sea at 30 knots), so the lock is read at the order. **[agent]** A target beyond the torpedo's range counts as no usable time, or the premature would never happen.
- **The block** belongs to the torpedo, not the tube, and is kept apart from the shot table, which is cleared at every order. Time it with the game's date and clock, so that it survives midnight and follows time compression.

### Standing Errors

| Name | Group | Size |
|---|---|---|
| `depth_error` | Depth | One value for the whole run. Early: 0-2.7 m too deep, evenly spread; G7a on its fast setting 0-1.9 m. Middle and Late: up to 1.5 m either way, triangular around 0. Never lifts a torpedo above 1 m. A surface runner ignores it |
| `pattern_drift` | Pattern | FAT and LUT: 0.3-1.5 m deeper, during turns only. LUT also: angle off by up to 2.75 degrees either way, and port loops 0-15% wider. One set of values per torpedo. **[agent]** The angle turns the whole pattern |

### Situational Faults: rolled only if the torpedo gets that far

| Name | Applies to | Chance |
|---|---|---|
| `dud` | G7a, G7e, on hitting | By impact angle, below |
| `no_keel_explosion`, *est.* | G7a and G7e set to magnetic | Early 10%, Late 1%; the pistol is withdrawn for the whole Middle period. Still explodes on contact |
| `wake_explosion` | T V, T XI | 20%, once, on first entering a ship's wake |
| `end_of_run` | Any torpedo that reaches its range | T V, T XI 50%. Others 10% if magnetic, 2% if impact, both *est.* The T IV and a withdrawn magnetic pistol count as impact |
| `chain_explosion`, *est.* | Any type and pistol setting | 50% for each armed torpedo of the same salvo within 100 m of a premature |

**Dud chance** (90 degrees is a square hit):

| Early | Chance | Middle and Late | Chance |
|---|---|---|---|
| Below 10 degrees | 100% | Below 6 degrees | 100% |
| 10-21 | 75% *est.* | 6-10 | 50% *est.* |
| 21-50 | 33% *est.* | Above 10 | 0.5% |
| Above 50 | 10% *est.* | | |

- All of these belong to the **Pistol** group. The rolls for Duds and keel explosions are made in advance and take effect only if the case arises.
- **Dud**: one roll per torpedo, compared with the chance for the angle it hits at. A torpedo that has failed once fails at every later contact. The chance never rises with the angle, so the roll gives one limit, below which this torpedo fails; that limit is written into the game's value pairs, and the game decides on contact. Seen in the game on both sides of the 21 degree limit, and from 2 to 82 degrees.
- **[agent]** A magnetic torpedo's magnetic part stays on, because the angle isn't known before contact. **It doesn't explode after a failed contact**: 0 of 29 in the game. A contact above about 1.5 degrees takes the whole pistol away in the same step. After a softer one the torpedo slides along the hull with its pistol live, and could still explode magnetically [unseen]. A torpedo that would be a Dud can also pass close to or under the hull without touching it and explode there. That isn't a Dud, and is left alone.
- **Keel explosion**: the magnetic part is switched off at the first step. **[agent]** Such a torpedo still counts as magnetic for the end of its run, because it is set to that.
- **Wake**: a straight strip from the stern, 150 m long and 30 m wide, behind ships making 4 knots or more. The torpedo must be armed. **[agent]** The firing boat's own wake doesn't count. The ship's speed wasn't located in memory; work it out from its movement. The game moves ships once per frame, but torpedoes in steps of 0.05 s, and at times moves its zero point: measure from one move of the ship to another, at least 10 s apart, as those frames vary in length, with the zero point added.
- **End of run**: rolled just before the range is up, because the pistol is gone after that. **[agent]** None for a torpedo whose range a fault has shortened, nor for one that was a Dud: its pistol has failed. A torpedo with another Launch Fault, such as a circular run, can have one.
- **Chain**: only the first premature sets off others, never a chained one. At 30 knots the 100 m rule can reach **two** neighbours on each side; at higher speeds usually one. The exploding torpedo only *marks* its neighbours; each rolls and explodes in its own next step. Never trigger the game's explosion on another torpedo directly, or it can explode twice.
- **[agent]** A salvo has one chain at most: a second premature in the same salvo starts none, even if the first one's chain reached nobody. A torpedo that has stopped is not set off, although it still has its pistol for a moment; one that slides along a hull as a Dud with its pistol live is. Reason: ticket 25 had to settle what "the first" and "armed" mean there.
- A torpedo with a Launch Fault can still have Situational ones. A circling torpedo can be a Dud.

### Magnetic pistol withdrawn

A date rule in the **Pistol** group, not a chance. A torpedo set to magnetic silently works as impact only.

| | Withdrawn |
|---|---|
| G7a | 2 October to 7 November 1939; 1 June 1940 to 31 July 1943. Its 44-knot setting also from 8 November 1939 to 31 May 1940 |
| G7e | 18 October to 7 November 1939 (simplified); 1 June 1940 to 30 November 1942 |

**[agent]** It doesn't hold with the Pistol group or "Dud torpedoes" off. `ForceFaults` doesn't lift it, not even with `none`; only a forced premature still explodes. Reason: it is a rule of the date and not a fault, and a tester must be able to see a premature on any date.

### Expected Failure Rate

**[user, 2026-12-27]** What the chances above add up to, at multiplier 1.0:

| | Impact | Magnetic |
|---|---|---|
| Early, G7a | 26% | 39% |
| Early, G7e | 23% | 35% |
| Middle | 12% | works as impact |
| Late | 5% (FAT, LUT 6%) | 6-7% (FAT, LUT 7-8%); a G7e in rough weather until 31 July 1943 about 11% |

While the magnetic pistol is withdrawn in the Late period, it works as impact there too. T V and T XI: 9.6%, and they can also explode in a wake (20%). T IV: 7.6%. T VII: about 9%.

Why these figures:

- **Early**: a historian who gave feedback expects early torpedoes to fail more, about 25% on impact and 35-40% on magnetic. Rössler gives 26.1% reported failures for September 1939 to April 1940.
- **Middle**: Rössler's 12.9% for June to December 1940.
- **Late**: failures should be rare. The 5% is a judgement, not a sourced figure.
- **T V, T XI**: Rössler's 33 failures in 345 shots (9.6%).
- **T IV**: no evidence of its own; it borrows from the T V.
- **FAT and LUT**: one LUT failure in roughly 108 zeroing shots, about 1%, on top of the ordinary faults.
- **T VII**: 31% of the 1944 trial shots fell short, but it was never cleared for service. An issued torpedo would presumably have had most of that fixed, so the 5% for stopping early is a judgement.

### Multiplier and groups

- The multiplier multiplies every chance, capped at 100%. If the Launch Faults add up to more than 100%, they shrink in proportion.
- **[user, 2026-12-27]** A Dud chance of 100% stays 100% when the multiplier is below 1: at that angle the pistol can't work. Switching off the Pistol group still removes it.
- For Standing Errors, a multiplier below 1 shrinks the size; above 1 it changes nothing.
- It doesn't touch the magnetic withdrawal.
- A switched-off group rolls nothing and applies no Standing Error. The old failures stay off regardless.
- **Own boat**: a faulty torpedo can hit and sink the player. The only protection is the arming distance. Switching off Course removes most of that, but a FAT or LUT can also circle through a program failure, so **Pattern must be off too**. (Ticket 06 named only Course; this corrects it.)

### Random numbers

The feature uses its own, so the game's aren't disturbed. Each value is derived from the seed, the shot number and what it is for, so that torpedoes running at the same time, or a new roll added later, don't change each other's results. Every shot fired is a fresh roll, also after reloading a save from before it.

### Saves

The save keeps a torpedo's position, course, turn rate, depth, speed, range and run. It loses the pistol, the pattern and our table, and the game builds a new magnetic pistol with stock's failures on.

- **A loaded torpedo** is one with no table entry at its first step, in single player, that belongs to the player, or has no owner and a run of 0. The second case is a torpedo saved between order and launch.
- **[agent]** Switch its stock failures off, note it in the trace, and do nothing else. No new roll. Reason: otherwise the old failures return after every load.
- **[agent]** Accepted: saving and loading removes a fault that hasn't started, and ends a tube block. Keeping them would mean changing the save format.
- Any other torpedo without an entry belongs to someone else. Leave it alone.
- Loading also resets the player's own pistol and pattern settings for running torpedoes. The game does that without the feature too; it isn't corrected.

### Unknown game files

- Before hooking anything, check that every hook site holds what is expected: the four steering slots, the four destructor slots, both fire calls and h.sie's code. Also check, by short byte signatures, the instructions that use the torpedo and pistol fields, in line with APE's rule for memory anchors.
- One mismatch means the whole feature does nothing and `ape_act.log` says which site failed. **[agent]** That includes h.sie's code: without switching it off, the feature wouldn't be the only source of failures.
- Depth stress must keep working when torpedo faults refuses to start, and the other way round.
- Nothing is built for possible future game versions.

### The APE window

**[agent]** for the layout and wording; the settings themselves were decided by the user.

- A new section, **Torpedo faults**, in the left column after Depth stress and before the starboard motor fix, built like the others: tick box, one status line, fields, a warning line.
- Fields, greyed out while the box is unticked:
  - Five tick boxes, all on by default: **Course** (circular runs, turning back, veering off, homing failures), **Depth** (depth errors, deep and surface runners, erratic runs), **Pistol** (Duds, early and late explosions, magnetic ban), **Pattern** (FAT and LUT), **Propulsion and launch** (dead torpedoes, tube failures).
  - **Fault rate ×**, 0.1 to 3.0 in steps of 0.1, default 1.0.
- Always visible under the title while ticked: "Needs the game's 'Dud torpedoes' realism option. With it off, no torpedo fails."
- The tooltip on Course and Pattern says that these are the faults that can bring a torpedo back to your own boat.
- **What will change** lists, in game terms: that the game's and h.sie's torpedo failures are replaced; which groups are on; the rate if it isn't 1.0; and, as a warning, that a faulty torpedo can hit and sink your own boat while Course or Pattern is on.
- With all five groups off, it says: "No torpedo will fail." That is a valid choice.
- Like depth stress, changes take effect at the next game launch, and the tooltip says so.
- APE doesn't create, read or mention the text file.

### The text file: `ape-torpedoes.ini`

Optional, in the game folder, for modders and testers. Missing file or key: the built-in value. Unknown key or bad value: ignored, and noted in `ape_act.log`. Numbers use a point whatever the Windows language.

- **Trace section**: `FaultTrace` (0 or 1, default 0), `Seed` (0 = random), `ForceFaults`.
- **Rates section**: one key per number in the tables above, named after the fault with a suffix where it has several (for example `erratic_run_early_g7a`): `_early`, `_middle` and `_late` for the Rate Periods, `_homing` for the T V and T XI, `_t4`, `_t7`, and the angles for Duds. `premature` and `no_keel_explosion` have no `_middle` key, as the pistol is withdrawn then, and `program_failure` has none, as it doesn't happen before the Late period. The 1.5 times in winter can't be edited; the 12% limit holds for edited surface runner chances too. `premature_late_g7a`, `premature_late_g7e` and `premature_late_g7e_rough` are the late premature chances. Values in percent. **[agent]** A Dud chance higher than the one at a smaller angle is held to that one, because one roll decides for every angle. Dates, weather limits, distances and Standing Error sizes can't be edited.
- **`ForceFaults`** lists one entry per shot, in firing order; the last repeats. `+` joins a Launch Fault with Situational ones: `circular_run, none, premature+chain_explosion, dud`. It works only while the trace is on, and ignores chance, date, weather and group switches. A fault impossible for that type is refused and noted.
- **[agent]** A colon picks the form: `surface_runner:leap`, `homing_failure:own_boat`, `program_failure:circle` (`:mirror`, `:straight`). Without it the form is rolled. Reason: the final check has to see each form.
- **[agent]** An entry gives exactly the faults it names: no other Launch or Situational Fault happens to that shot. Standing Errors still apply unless their group is off. `chain_explosion` stands on the shot that explodes first and then sets off every armed neighbour in range. With "Dud torpedoes" off, nothing is forced either. Reason: found while splitting the spec, as the final check needs one clear meaning.

### Fault Trace

Off by default, and then nothing is written. No overlay. Each game start makes a new dated pair of files:

- **Table**, for scripts: tab-separated, one row per check or event, written as it happens so it survives a crash. Columns `shot, t_s, kind, name, chance_pct, rolled, happened, detail`; kinds `input, note, standing, launch, roll, did, result`.
- **Report**, for people: one block per shot, written when that torpedo is finished.

```
=== SHOT 4  T I, tube 3, salvo 3, 1939-12-09 ====================
  Inputs    impact pistol, set 3.5 m, 44 kn, wind 12.0 m/s, 58.3 N, multiplier 1.0
            surface_runner: winter north of 55 N 6%, doubled (set 3.5 m, rough) = 12%
  Standing  depth_error +2.1 m (range 0 to +2.7)
  Launch    rolled 1.12, faults cover 0 to 26.00 -> circular_run
            circular_run      1.50%    0.00 -  1.50   <<<
            turns_back        0.75%    1.50 -  2.25
            ... (every other Launch Fault)
  Rolls     dud: rolled 28.90 -> fails if it hits below 50 degrees (below 10: 100.00%, 21: 75.00%, ...)
    14.0 s  circular_run: to port, radius 160 m, from 317 m of run
    71.3 s  dud: run 1100.0 m, depth 5.5 m, 0.0 kn
  RESULT    circular run, then dud: sank: run 1110.2 m, depth 300.0 m, 0.0 kn [check: ok]
```

- **[agent]** The Dud's roll stands under *Rolls*, with the angle below which this torpedo fails. Reason: the roll is made at the order, and the game doesn't tell the module the angle of a hit.
- **[agent]** The keel explosion's roll stands there too. A premature says at the launch where it will explode and why there. A withdrawn magnetic pistol gets a line under *Inputs*, and one at the launch when it is switched off.
- **[agent]** A course fault or an erratic run also says at what run it started. Reason: a tester can then compare it with the planned distances.
- Both start with the version, all settings and the seed used.
- Faults that can't apply to the type are left out. Those in a switched-off group are listed as "off".
- **Self-check**: each shot ends with `ok` or `MISMATCH` and why, comparing the plan with the torpedo's real movement and ending. Also a mismatch: stock or h.sie failing a torpedo, seen as an unplanned 25 m depth or an unplanned early explosion. **[agent]** An explosion is early when no ship's hull is within 40 m; the game doesn't say why a torpedo exploded. A FAT or LUT is checked against its pattern, mirrored or not, but not for how wide its turns are; ticket 28 added that, as it shows whether a program failure really came. A homing torpedo's course isn't checked while it steers by itself.
- **[agent]** The result names only what came about: a Launch Fault that waits for a point in the run isn't named if the torpedo was gone before that, for instance a premature that hit a ship first. A Situational Fault that made the torpedo explode is joined with `+`, like a Dud.
- Refused orders during a block, and loaded torpedoes, get a note but no shot number.
- **[agent]** The files go to a subfolder of the game folder, `ape-torpedo-trace`. APE already logs to the game folder, and new pairs at every start would clutter it. Ticket 07 left this open.
- **[agent]** Instead of the optional `.bat` that follows the table live, the tester notes give the one-line command. APE has had false virus alarms, and shipping a script invites more.

### What the readme must explain

1. The "Dud torpedoes" option must be on.
2. The feature replaces the game's and h.sie's torpedo failures.
3. A shot that silently doesn't fire is a fault, not a bug. That torpedo won't fire for 2-5 minutes; use another tube.
4. The magnetic setting does nothing in the banned periods, with the dates.
5. A faulty torpedo can sink you: move or dive after firing, or switch off Course and Pattern.
6. A Dud gives a thud and no message. "Torpedo missed" may follow.
7. Saving with torpedoes in the water drops faults that haven't started. The game itself resets the pistol and pattern.
8. Which rates are estimates, and the sources: Rössler, Wright (*Wolves Without Teeth*) and the BdU war diary. **[user, 2026-12-27]** Wright is named after all. No single number was checked against him, so rates that rest only on him stay marked as estimates.
9. Single player only; the supported installs.
10. **[user, 2026-12-27]** Credits: Rössler and Wright as the sources, and a sentence added to Stoss's existing credit: "He also consulted for Torpedo Faults - double thanks!"

### What may go public

APE's repo, its tracker included, is public. Most of this repo's findings are not to be published. **Approved by the user, 2026-12-26.** Anything not in the left column needs a new approval, because publishing can't be undone.

| May go public | Stays private |
|---|---|
| This spec above Private sources, including the reference below | The research reports, tickets and map |
| The addresses, field offsets and short byte signatures that the shipped code itself needs | Any other address or structure layout |
| The rates, their sources and the reasoning in plain words | Decompiled code and the Binary Map notes |
| New code written for APE | The prototypes' source, the hidden-run tools and the Test Installs |

### Reference: hooks and fields

Checked in OAE 2.0 TEST_3 and byte-identical in GWX-KC 2.5. `sh3.exe` addresses are absolute. Addresses in the `.act` files are given as offsets from the module's load address, which must be added.

**Hooks**

| What | Where |
|---|---|
| Steering slot, once per step (`thiscall`, one float; `ret 4`) | `sh3sim.act`: straight runners `+0x37724`, LUT `+0x3768c`, FAT `+0x37934`, homing `+0x377c4` |
| What those slots hold | `+0x2f190` (empty function; 25 other slots share it, so never patch it), `+0x231a0`, `+0x231a0`, `+0x236b0` |
| Destructor slot (`thiscall`, one argument, `ret 4`) | `sh3sim.act`, same order: `+0x376b0`, `+0x37618`, `+0x378c0`, `+0x37750` |
| What those slots hold | A function inside `sh3sim.act` that starts with `56 8b f1`. Check that, not its address |
| Fire calls | `sh3.exe` `0x511f1c` (single), `0x512297` (salvo). Both call `0x510a90`, `stdcall`: owner, tube, speed (kn), depth (m), gyro angle, run time, spread. Redirect the calls; the function's start belongs to h.sie. Preserve all registers for it |
| Answers | 0 fired; 1 refused with no message (use this); 9 too damaged |
| New salvo | On entry from the salvo call, the count of shots already fired is at `[esp+0x3c]`; 0 means a new salvo |
| h.sie's fix | Byte `0x63cf12`, on a read-only page. First check that `0x63404a` holds `80 3d 12 cf 63 00 ff`. Remember the old value |
| Locked target | `sh3.exe` `0x5547ec`: an object, or null without a lock. Read it at the order. First check that `0x511c32` holds `8b 0d ec 47 55 00` |
| Game mode | `Multiplayer.act` `+0x59854`, 32-bit: 0 single player, 1 multiplayer, 2 replay, 3 loading. Read it at the order. It is `+0x44` in the object at `+0x59810`, whose interface is at `+0x40` |

sh-modloader hooks `sh3sim.act` `+0x21ca3` and `sh3.exe` `0x511ec5` and `0x512241`. None overlaps. `sh3sim.act` may load after `ape.act`, so wait for it on APE's own thread.

**The torpedo**. Before launch, distances are in metres and angles in degrees. **From the first step on, distances are in units of 10 m, angles in radians, speed in units per second.**

| Field | Offset | Field | Offset |
|---|---|---|---|
| Scene object (position at `+0x5c`, `+0x60`, `+0x64`; `+0x60` is height) | `+0x2c` | Course | `+0xf4` |
| World | `+0x48` | Time to target in s, counts down; meaningless without a locked target | `+0xf8` |
| Realism settings ("Dud torpedoes" at `+0x28`) | `+0x4c` | Speed | `+0xfc` |
| Owner; not set yet at the order | `+0x84` | Range | `+0x100` |
| Type | `+0xa8` | Run | `+0x104` |
| Blast effect; cleared when it explodes, sinks or runs aground | `+0xd8` | | |
| Set depth | `+0xbc` | Yaw; port is positive | `+0x108` |
| Dive angle limit | `+0xc0` | Turn rate | `+0x110` |
| Speed setting: count, index, table (knots, metres) | `+0xc4`, `+0xc8`, `+0xcc` | Pistol; 0 once out of range | `+0xe8` |

Types: 0 T I, 1 FAT I, 2 T II, 3 T III, 4 FAT II, 5 T IV, 6 T V, 7 LUT I, 8 LUT II, 9 T XI, 10 T VII.

- **Pattern** (FAT, LUT): state `+0x134` (0 first run, 1 first turn, 2 turn, 3 leg), radius `+0x120`, first run `+0x124`, leg heading `+0x128`, leg `+0x12c`, turn angle `+0x130`. States 1 and 2 end only when yaw equals course exactly, so leave yaw alone.
- **Pistol**: arming distance `+0x00`; four pairs of cosine and Dud chance from `+0x04` to `+0x20`, tried in order; magnetic on `+0x24`; peak `+0x28`; wave sensitivity `+0x2c`. Stock's failures are the chances at `+0x10`, `+0x18`, `+0x20` and the sensitivity. The first pair covers contact without closing speed and is normally 0 and 1.
- **Dud bands**: the cosine is measured against the square-on direction, so a band's limit is the sine of our angle.
- **World**: year, month, day `+0x82c`, `+0x82e`, `+0x832` and hour, minute, second `+0x834`, `+0x836`, `+0x838` (16-bit); wind in m/s `+0x3d0`; the player's object `+0x7f8`.
- **At the order**: tube system `[owner+0x494]`; its tubes `+0xac`, 0x38 bytes each, the torpedo first; its boat `+0x84`. Take the set depth from the call's fourth argument, as the torpedo still holds the old one.
- **Player's torpedo**: at the order `[boat+0x2c] == [world+0x7f8]`; in the water the same with the torpedo's owner.
- **Latitude**: (`[[world+0xc4]+0x2240]+0x64` + `[world+0x7f8]+0x64`) x 10 / 120,000 degrees. Use the boat; a torpedo in its tube has local coordinates.
- **Ships, for the wake and the self-check**: list head at `sh3sim.act` `+0x44980`; next `+4`, ship `+0xc`. Position `+0xb0` to `+0xb8` in metres, heading `+0x94`/`+0xac`, length `+0x188`. The player's own boat is in the list; its `+0x2c` is the world's player object. The zero point of all positions is the object at `[[world+0xc4]+0x2240]`, `+0x5c` and `+0x64`, in units of 10 m.

**Recipes proven in the game**

| Effect | How |
|---|---|
| Explode now | Pistol: arming 0, magnetic 1, peak 2. The game does the rest in the same step |
| End of run | The same, one step before run reaches range; after that the pistol is gone |
| Circle | Once: course = yaw ± 1000, turn rate = speed / radius. The game doesn't wrap the difference |
| Turn or veer | Once: add the angle to the course |
| Dead or stops early | Range = 0, or the shorter range |
| No homing, no pattern | Don't call the original steering function |
| Mirrored pattern | Turn angle = its negative; leg heading = 2 x course - leg heading |
| Magnetic off | Magnetic = 0 |

## Testing Decisions

### Seams

**Two seams, both already in APE. No new one.** Confirmed by the user, 2026-12-26.

1. **The rules, as a pure C++ part under doctest.** The same seam as depth stress: feed inputs, assert the results. The game side stays too thin to need tests of its own.
2. **`PatchSession` in the C# patcher.** The same seam as every other patcher feature: open a prepared game folder, apply, and look at the files that came out.

The running game is covered by the final check, not by a seam.

### What makes a good test here

It asserts what comes out for given inputs: a plan, the values to write, the trace text, the bytes of a deployed file. It never checks how the roll is computed, private functions, or control positions in the window.

### Seam 1 cases

- Every number in the rate tables, by type, date, pistol, speed setting, wind, depth and latitude, with the days on both sides of every boundary.
- Many simulated shots per type and period land within tolerance of the totals above, and never give two Launch Faults.
- Multiplier at 0.1, 1 and 3; the cap; shrinking in proportion above 100%; Standing Errors below and above 1.
- Each group off, and all off.
- "Dud torpedoes" off: no faults, old failures still cleared.
- Same seed, same results; a shot's results don't change when other torpedoes are running.
- Each fault's step sequence, form by form: starts in range, writes the right values, ends as described.
- Pistol switched after the order, both ways.
- Dud bands at 6, 10, 21 and 50 degrees; a second contact; a T V whose stored chances are nonsense.
- Chain: armed and unarmed neighbours, two on one side, one still in its tube, another salvo, no chain from a chained one.
- The block: 2-5 minutes, across midnight, for one torpedo only, not counted as a shot.
- Loaded torpedoes: the player's, one without an owner at run 0, someone else's, multiplayer.
- The text file: missing, partial, wrong values, comma-decimal Windows; forced faults with `+`, `:`, repeats, and impossible ones.
- Both trace files, against sample shots like the one above, and the self-check's `MISMATCH`.

Prior art: the depth stress step tests and the flooding warning tests.

### Seam 2 cases

- Torpedo faults alone, depth stress alone, both, neither: the right `ape.act`, or none.
- Switching one feature off leaves the other's settings alone.
- Reading back every torpedo setting; reading back an `ape.act` from the previous APE version keeps the depth settings.
- Only the settings fields differ from the template.
- Clock code in `sh3.exe` follows depth stress only.
- A failed write restores everything.
- The review text: groups, rate, the own-boat warning, all groups off.
- The existing second pass under a German locale stays green.

Prior art: the depth stress patcher tests, the session tests and the review tests.

### Final check

The feature is done when all of this passes with the **finished `ape.act`**, not a prototype. The hidden-run tools and Test Installs are in the private repo, so parts A and B are run from there. Pin the weather in every run.

Two facts from earlier runs: TEST_3's hidden runs used a **Type IIA** (three bow tubes), because the menu's choice of boat overrides the mission's; the GWX-KC runs used a VIIC. And careers need the real base file.

**A. Both installs, hidden runs**

| # | Run | Passes if |
|---|---|---|
| 1 | Feature off, depth stress on | Nothing hooked, h.sie's byte untouched, depth stress works |
| 2 | Eight T II, magnetic, 4 m, wind 15 m/s, empty sea, no fault forced | None fails; each runs to its range. (With the old failures: most fail) |
| 3 | One forced fault per mechanism: Dud, circular run, surface runner, premature, mirrored FAT, dead torpedo, failure to launch | Each does what this spec says; `check: ok` |
| 4 | Salvo of three, first forced to explode, chain forced | Armed neighbours within 100 m explode once each |
| 5 | Both features on, a career patrol with saves | No crash; both logs clean |
| 6 | "Dud torpedoes" off | No fault, and no old failure either |
| 7 | A changed byte at one hook site | Feature does nothing, the log names the site, depth stress still works |

**B. TEST_3, hidden runs: everything not yet seen**

| # | Never seen so far | Passes if |
|---|---|---|
| 8 | Every remaining fault and form, forced once | `check: ok` |
| 9 | The tube block | Refused for 2-5 minutes, also across time compression; fires afterwards; other tubes work |
| 10 | Wake explosion behind a moving ship | Explodes in the strip, armed only, not in the own wake |
| 11 | T V homing on the own boat | Follows it, and passes over when the boat dives |
| 12 | A leaper's final dive | Ends at 10-15 m |
| 13 | A program failure that circles | Circles from where the pattern would begin |
| 14 | A premature with no target locked | Explodes by the 60% rule |
| 15 | Duds at glancing and square angles, impact and magnetic | Follows the bands. If magnetic ones explode beside the hull, note how often |
| 16 | A fault-free torpedo (forced `none`, Depth and Pattern off, so no Standing Error), compared with a run without APE | Same speed, course, depth, range and arming |
| 17 | Saves in mid-run and between order and launch, single and career | Old failures stay off; the trace notes a loaded torpedo |
| 18 | Natural rolls with a fixed seed, about 20 shots | The trace matches what seam 1 predicts for that seed |

Repeat 17 once on GWX-KC, where saves were never tried. There, use a ship the install has: a missing ship class crashes the mission load.

**C. By hand, by the user, in an install they choose**

19. Tick the feature in the APE window, apply, reopen: settings are as left. Untick, apply: `ape.act` is gone, or holds only depth stress.
20. **Look at a surface runner and a leaper from the outside camera**, in calm and rough sea. Does it look believable? Nobody has seen one close up.
21. Fire a salvo of four from a VIIC or larger, and a stern tube.
22. A failed launch: is the silence acceptable, or does it feel like a bug?
23. Play a normal patrol or two with default settings. Is it fun, and is the rate right?
24. If a multiplayer game can be hosted: fire once. The trace must show the feature staying out.

**May ship untested, listed as known limits**: another submarine's torpedo, multiplayer if 24 isn't possible, and a tube room damaged in real battle. The code for all three does nothing or leaves the game's own behaviour alone.

## Out of Scope

- Multiplayer, and torpedoes of other boats.
- OAE 1.5.2 (untested, not promised) and future game versions.
- Any message, overlay or log entry in the game that names a fault.
- "Damaged until the crew repairs it" for a failed tube. The game's tube damage is unsafe to write, and its message would name the wrong cause.
- Keeping faults, blocks or the player's own pistol and pattern settings across saves.
- Correcting the empty last place in a salvo's fan.
- Range loss from cold batteries, magnetic failures at sharp track angles, and the early pistol's limited area.
- A version for sh-modloader or a standalone module.

## Further Notes

### Where the decisions disagree

The later ticket wins. These differ from what an earlier one, or the original fault table, says:

| Topic | Superseded | In this spec |
|---|---|---|
| Rates | The fault table, v0.1; then ticket 06, with two periods | The tables above, with three Rate Periods (ticket 36) |
| Certain Duds | Lowered by the multiplier like any chance | Stay at 100% (ticket 36) |
| T XI, T IV | Same as the T V in the fault table | T IV: no premature or wake explosion |
| Failed tube | "Damaged until repaired" | Blocked 2-5 minutes (ticket 11) |
| Chain at 30 knots | One neighbour on each side (ticket 10) | Up to two (tickets 11 and 12) |
| Test boat on TEST_3 | Type VIIC (ticket 05) | Type IIA (ticket 12) |
| Changed h.sie code | Leave h.sie alone and go on (ticket 04) | The whole feature stays off (from ticket 07) |
| Avoiding self-hits | Course group off (ticket 06) | Course **and** Pattern off |
| Fault name | `failure_to_launch` in the prototypes | `launch_failure`, as in the trace the user approved |

### Still needed from the user

Nothing on rates or credits: both were settled on 2026-12-27. The word to publish is still the user's.

Decisions marked [agent] here, and those in tickets 11 and 12, can be reviewed at any time. The ones that shape play most are the silent 2-5 minute block, no new roll for loaded torpedoes, and half of the surface runners diving away.
