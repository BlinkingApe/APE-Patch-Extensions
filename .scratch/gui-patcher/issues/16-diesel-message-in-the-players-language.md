# Diesel damage message: the player's own text

Type: task
Status: resolved, built

Map: [v1.1 scope map](../map.md)

## Blocked by

None. Builds on [ticket 10](10-diesel-message-string-source.md) and
[ticket 12](12-diesel-message-reword-shorter.md).

## Question

A player with a translated OAE (Toyota) has to put their own text back into
`data/Menu/en_menu.txt` after every APE update. APE knew two texts for line 4893,
h.sie's English warning and its own, and took any other for a foreign edit: every
Apply, for whatever feature, asked to overwrite it, and declining cancelled everything.

## Answer

Decided with the user 2026-12-30, for v1.17: a field "Message in the game" under Diesel damage.

1. **Default.** The field shows whatever line 4893 holds, unless that is h.sie's
   English line, or empty: then APE's default. A translation of h.sie's warning
   shows too, because APE can't tell it from a player's text.
2. **No warning.** Any text on that line is valid. Hand-edited `hsie.ini` values
   are still refused as before.
3. **Unticking** puts h.sie's English line back only over APE's default. Any other
   text stays, so a translated install never gets an English line.
4. **Empty** means APE's default.
5. **Limits:** one line, at most 120 characters, no `%` or `|`, which the game's texts
   use for inserted values and line breaks. Held only against a text the player edits,
   never against one already in the file.
6. **Alphabet:** the file has one byte per character and names no alphabet. APE uses
   Windows' language for non-Unicode programs and refuses a character it can't store.
   An unedited text is kept byte for byte.
7. **The review** quotes the message when the line is about to change.
8. **Only `en_menu.txt`.** KC's `de_menu.txt` and `fr_menu.txt` already carry h.sie's
   warning translated, and OAE has no other file.

A text on the line no longer makes diesel damage read as applied: only APE's
`sh3.exe` and `hsie.ini` sites do.

Known limit: the text is kept only in `en_menu.txt`, so reinstalling OAE loses it.

## Seen in the game (OAE 2.0 TEST_3, 2026-12-30)

At the test rate, a German text of exactly 120 characters, three times in two runs:
it wraps onto a second line, and its umlauts and sharp s are right. In the control room view the
depth gauge covers a line from about the 55th character on, as it does with any long
message. APE's default text shows whole. Other alphabets were tested in the file only,
not in the game.

The first test runs crashed at `0x6351E0`, with the default text as well. The cause was
the test tool observer.act: its stand-in for Kernel.dll's `Random32` destroys `edx`, which h.sie's
code expects to survive the call. The game's own `Random32` uses only `eax`. With it put
back, three of three runs with damage went through.
