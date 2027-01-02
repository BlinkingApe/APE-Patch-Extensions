# APE (Ape's Patch Extensions)

APE is a workflow and tool suite for developing and maintaining runtime engine hacks for a specific, heavily-modified Silent Hunter 3 executable. It works by running its own logic *alongside* the game — reading and writing game memory from an injected module — rather than intercepting, replacing, or routing through stock game functions, and without shipping a rewritten engine or a fully replaced executable. One feature is the exception: torpedo faults hooks the game's calls that fire a torpedo, and the per-step and destructor functions of the torpedo classes (see the status note in ADR-0001).

## Language

**OAE sh3.exe**:
An already-modified `sh3.exe` binary bundling h.sie's hardcode patches — OneAlex Extended (OAE) is the primary reference bundle APE's RE work is derived against, but APE does not target one specific build or distribution. The GUI patcher accepts any `sh3.exe` with a readable `hsie.ini` and h.sie version stamp — OAE and KC (Kriegsmarine Command) are two known bundles that qualify — and never gates on a whole-file identity or version allowlist (ADR-0009); it trusts that h.sie's own installer already refused to run against an `sh3.exe` it doesn't support. The underlying `sh3.exe` is the stock Ubisoft image and is never recompiled; OAE/KC and their upstream mods are byte-level patches reapplied over it (new default values, inserted call sites) as they update. APE's runtime resolution (`ape.act`, following pointer chains to live values in a running process, not yet shipped) still resolves its value anchors dynamically rather than trusting fixed addresses, so a patch update that shifts an anchor is detected rather than silently misread. The GUI patcher's static edits to files on disk are a separate case with a different, legitimate fixed-offset-per-site model, verified at write time rather than by build identity — see ADR-0007, narrowed by ADR-0009.
_Avoid_: "the game", "stock sh3.exe" (stock refers to the unmodified Ubisoft release — a different binary with different code layout)

**.act module**:
A plain PE32 DLL, under the `.act` file extension. `sh3.exe` itself loads every `*.act` in the game folder with `LoadLibraryA` (not via its PE import table), so no exe patch or hook is needed (ADR-0002). Distinct from unrelated `.act` palette/color-table data files that also exist elsewhere in the install (e.g. terrain palettes) — same extension, unrelated format.
_Avoid_: "plugin", "act file" (ambiguous with the palette data files)

**crush depth**:
The depth at which stock SH3 begins taking hull damage from pressure, right now. It is 70% of the rated crush depth at full hull and gets shallower as the hull is damaged, so a damaged boat starts crushing higher up. It is the floor of tier 2; below it is tier 3 (ADR-0011).
_Avoid_: "CDT" as something APE owns (only the abandoned model did); "crush depth" for the per-class `.zon` figure (that is the **rated crush depth**).

**rated crush depth**:
A boat class's crush depth as its data states it (the `CrashDepth` value in each boat's `.zon` data). Not where damage begins: the live crush depth is shallower, 70% of it at full hull.

**crush speed**:
Stock's per-boat-class scale for hull damage below crush depth (the `CrashSpeed` value in each boat's `.zon` data). Damage isn't flat: it grows the deeper the boat sits below crush depth and the more damaged its hull, and equals the crush speed in HP per second only at the rated crush depth at full hull (ADR-0011).

**crush time**:
The player's chosen nominal number of seconds a boat survives below crush depth from full hull. APE turns it into each U-boat class's crush speed (`Hit_Points ÷ crush time`), so every class crushes on the same scale. Nominal: just past crush depth a boat lasts somewhat longer, at its rated crush depth about a third as long. Not affected by the hull multiplier.

**depth tier**:
One of APE's absolute-depth bands of depth stress. Tier 1 runs from 100 m to the tier-2 depth; tier 2 from the player's tier-2 depth to crush depth. Each carries its own **hull multiplier** and **seepage** rate. (**Motor flooding damage** is not tied to a tier.) Crossing a boundary is a step change. Tier 3 (below crush depth, wherever damage has lifted it, even above tier 1 or 2) adds stock's crush damage, at the crush speed APE sets; seepage and the hull multiplier carry on at tier-2 values, except that crush damage itself is never multiplied. See `.scratch/depth-pressure-stress/map.md`.
_Avoid_: "damage window", "band" (terminology from the abandoned three-band, fraction-of-crush-depth model)

**hull multiplier**:
A depth tier's amplification of hull damage: APE notices hull HP fell by N since its last look and takes a further `(mult−1)·N`, whatever the cause — except crush damage below crush depth, which is never multiplied.

**seepage**:
Water APE adds to the electric engine room while the boat is in a depth tier, on every U-boat class, which the crew must pump out. Shown to players as "Leakage".
_Avoid_: "leak rate", "flooding" (flooding is stock's own, from hull breaches)

**motor flooding damage**:
Damage APE adds to both electric engines, at a steady rate per game-second, while the water in their room is at or above the player's flooding threshold and the machine telegraph is not at stop, at any depth and whatever flooded the room. Never pushed past the point where the crew can still repair it. Ordering stop, or pumping the room below the threshold, ends it. Shown to players as "Motor damage".
_Avoid_: "electrical engine damage" (damage is stock's, from hits); "electric-engine wear" (the superseded random-hit model)

**flooding warning**:
The chief engineer's message, spoken once when the electric engine room's water reaches 5 points below the player's flooding threshold (15 % by default) while the machine telegraph is not at stop. APE borrows stock's own flooding report for it and puts the original text back. The player may write it in their own language; APE's default is "Water in the motor room, sir! Pump it out or stop the motors!" Off when motor damage is 0. Shown to players as "Message in the game", like the **diesel report**. See tickets 35 and 37.
_Avoid_: "alarm" (stock's "We have flooding, sir!" is the report it borrows)

**Silent Running Fix**:
Stiebler's fix that makes a boat sink slowly in silent running below 100 m, by pulling the ordered depth down instead of letting in water. **Seepage** replaces it with real water, and with both on the boat sinks faster, so APE switches it off with depth stress, and on again without it if APE had switched it off. OAE ships it on, GWX-KC off. See ticket 37.
_Avoid_: "h.sie's" (it is Stiebler's); "silent running" for the fix (that is the boat's state, with the pumps off)

**diesel report**:
The one line the crew says after a diesel has taken damage. The player may write it in their own language; whatever text the install already has counts as theirs, and stays when diesel damage is taken out. APE's default is "Diesel trouble, Kaleun - normal wear and tear." Shown to players as "Message in the game".
_Avoid_: "warning" (that is h.sie's original text, "If we don't cut power now, we're risking a breakdown!", which speaks before the damage)

**Torpedo Fault**:
Any way a fired torpedo departs from its orders. A miss from bad aim is not one. The feature that adds them is shown to players as "Torpedo faults". See `.scratch/torpedo-faults/PRD.md`.
_Avoid_: "dud" for faults in general, although the game's "Dud torpedoes" option uses it that way

**Dud**:
A torpedo that hits its target and does not explode. Only that, so it is one kind of Torpedo Fault.

**Standing Error**:
A Torpedo Fault that every torpedo it applies to has, in some measure, such as running deeper than set.

**Launch Fault**:
A Torpedo Fault settled when the shot is ordered. A torpedo has at most one. It may show later in the run.

**Situational Fault**:
A Torpedo Fault that can only happen once the torpedo reaches a certain point, such as a hit or the end of its range. A Dud is one.

**Fault Trace**:
The testing record of one shot: every chance, roll and outcome. Off by default.
_Avoid_: "log" (that is `ape_act.log`)

**Real Hydrophones**:
The feature that decides how far the player's own boat hears, at the wheel and through the crew. Shown to players under this name. A separate mod of the same name exists (`real-hydrophones.act`); APE stands aside for it.
_Avoid_: "Hydrophone Fix" (h.sie's, a different thing)

**Beat chart**:
The pull-down sheet at the hydrophone station that gives a ship's speed by its propeller beats, with one table for merchants and one for warships. It takes the place of the game's notepad, and is part of Real Hydrophones. There is a sheet for OAE's propeller recordings and one for GWX-KC's, each with its own figures and way of counting; other games get none.
_Avoid_: "notepad" (the game's own)

**Real High Tones**:
The high tones of real ships that the volume knob, turned right, adds to the propellers' sounds at the hydrophone station. Nothing is filtered out. Part of Real Hydrophones, with tracks for OAE's propeller recordings and for GWX-KC's; in KC's every fourth beat is heavier, the one its beat chart counts. Other games get none.
_Avoid_: "3 kHz filter", "hiss"

**Set**:
One of the boat's listening devices: GHG, KDB or Balkongerät.
_Avoid_: "sensor" for players (the game's word for sets, radar and lookouts alike)

**The wheel** and **the crew**:
The two ways to listen. The wheel is the player turning the dial at the hydrophone station; the crew is the sound man searching by himself while nobody is there.

**Deaf sector**:
The bearings, by the boat's bow or stern, on which a set hears no ships.

**Contact Prompt**:
The box stock shows when the crew first sights a unit that one of the boat's guns could engage: "MERCHANT SPOTTED!" and so on, with Engage target, Maintain current orders, Dive to periscope depth, and a tick box that saves the answer as the default for that type of unit. Separate from the crew's sighting report. APE's "No contact prompt" removes the box and ignores saved defaults.
_Avoid_: "popup", "contact message"

**AOB pattern scan** (array-of-bytes scan):
Resolving an address at runtime by searching loaded process memory for a byte signature (with wildcards for bytes expected to vary), rather than trusting a fixed offset found once and hardcoded. `ape.act` uses it to anchor the pointer chains it follows to the live values it reads/writes (player boat, depth, hull HP, mission clock, and per-feature values like the diesel/electric-engine damage floats). Since stock sh3.exe never moves, the payoff is self-verification: a patch that shifts an anchor makes the scan miss, and APE fails inert rather than misreading.
_Avoid_: "hardcoded offset" for `ape.act`'s runtime anchors — the alternative it deliberately avoids. Not a project-wide rule: the GUI patcher's static file edits legitimately use fixed offsets, verified per-site by context bytes at write time rather than a whole-file identity check (ADR-0007, narrowed by ADR-0009).

**JSGME**:
Generic Mod Enabler — the mod installation tool already standard in this modding ecosystem. APE packages its end-user deliverable as a JSGME-installable folder.
