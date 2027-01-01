# Runtime effect via DLL injection + an in-module loop, not an inline hook

> **Status note (2026-12-26): torpedo faults is the exception the last paragraph allows for.**
> That feature (`.scratch/torpedo-faults/PRD.md`) hooks game functions: the two calls that fire
> a torpedo, and the per-step steering and destructor slots of a torpedo's class. A loop that reads
> and writes memory can't do its work: a shot can only be refused, or its fault rolled, at the moment
> it is ordered; a fault has to be steered in every simulation step, which are at most 0.05 s apart
> even under time compression; and a destroyed torpedo's address can be reused, so its entry has to
> go in its destructor. The limits: nothing is hooked unless the player turns the feature on, every
> hook site's bytes are checked first, and one mismatch leaves the whole feature off. Every other
> feature but the one below still runs alongside the game without hooks.
>
> It is also the one exception to "APE never writes h.sie's flag table". h.sie's torpedo failure fix
> would add its own failures to these, and it reads its switch at every shot. So at each order the
> feature sets that one byte in memory: 0 in single player, the value it found in any other mode.
> It does so only after its hooks are in, so a failed start leaves the fix working, and never on disk.
> The sites and signatures are in `docs/re-notes/12-torpedo-faults-hooks.md`.

> **Status note (2026-12-30): Real Hydrophones is the second exception.** The game compares each
> ship's distance with the range of the listening set at one moment, and the range has to be
> another one for every ship. A loop can't be there at that moment. So the feature steps in at the
> start of that comparison, at the end of the set's turn, at the wheel's routine, at the
> station's sea noise and at the range order, and replaces the one call that runs the station
> once per frame. Unlike torpedo faults it writes jumps into routines, because these places are
> no calls or class slots. The same limits hold: nothing is hooked unless the player turns the
> feature on, every place it uses is compared first, and one mismatch leaves the whole feature
> off, with a line in `ape_act.log`. Three of the hooks are in the middle of a routine, so they save and restore the
> floating-point registers. While it is on, it also hides the hydrophone's notepad by two jumps,
> unless the player keeps it, and it holds three factors of `Sensors.cfg` at zero in memory. A
> lock shared with torpedo faults keeps the two from changing code at the same time. Nothing
> is written on disk. The places are in `docs/re-notes/14-real-hydrophones-places.md`.

> **Status note (2027-01-01): a second exception to "APE never writes h.sie's flag table", on disk.**
> The patcher switches Stiebler's Silent Running Fix off in `sh3.exe` when depth stress is applied,
> and on again when depth stress is taken out, if APE had switched it off. Its switch is in
> Stiebler's own table, not h.sie's. `ape.act` does nothing about it in the running game. See
> `.scratch/depth-pressure-stress/issues/37-own-flooding-warning-and-silent-running-fix.md`.

APE needs to change existing game behavior (starting with crush-depth damage) at runtime. Considered a static binary patch to a target function's own bytes, an inline hook that replaces a target function via a trampoline (MinHook), and running APE's own logic in-process alongside the game while only reading/writing game memory (trainer-style, but in-process).

Chose **DLL injection plus an in-module loop that only reads and writes game memory** — APE does not hook, replace, or route through any stock SH3 function. `ape.act` is loaded by `sh3.exe`'s own `*.act` folder scan (ADR-0002's 2026-11-25 note); its `DllMain` spawns a background loop thread that resolves live values and applies effects by writing memory directly. This follows the convention experienced developers in this space learned the hard way: never patch, route through, or otherwise interact with stock SH3 functions — write your own that live alongside. It also proved *necessary* here: two RE sessions showed OAE has no crush-depth-specific function to hook (pressure damage is synthesized as a generic impact through the shared collision solver), so there was no clean inline-hook seam to take.

Consequences: MinHook is not used and has no current user in the suite — the "inline hook" half of the original decision is dropped. Loading as a DLL is retained. New hacks follow the same pattern: add a routine inside `ape.act` that reads/writes memory from the loop, rather than statically patching or inline-hooking a target function. Should a future hack genuinely require intercepting a function, inline hooking can be reconsidered then, as a deliberate exception to the alongside principle — not the default.
