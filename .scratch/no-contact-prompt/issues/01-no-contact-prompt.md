# An option that removes the Contact Prompt

Status: ready-for-human

## Decided with the user (2026-12-27)

- An option in the patcher, "No contact prompt", off by default, for OAE and KC alike.
- It always acts as "Maintain current orders". A saved Engage or Dive no longer runs: without the prompt the player
  could neither see nor change it.
- Only the prompt goes. Crew reports, sounds and time compression stay as they are.
- Built on its own branch from `main`, to be merged later, independent of torpedo faults.

## Done

One `sh3.exe` site, `contact-prompt-skip`. Evidence: `docs/re-notes/13-contact-prompt.md`.

## Left

- Play it in a career, and meet a submarine on the surface.
- When merging with `torpedo-faults`: both change `MainForm.cs`, `PatchSession.cs`, `PatchState.cs`, `Review.cs` and
  `gen_manifest.py`. Rebuild x86-release and re-run `gen_manifest.py`; don't merge the manifest by hand.
