// The game link: where the mod steps into the game, and what it reads there. The only part that knows addresses.
#pragma once
// Checks the game's code and, if all is as expected, waits for a mission. Returns 0, or the reason why nothing was changed.
// notepad: 1 = the game's own notepad at the hydrophone, 0 = none.
const char *game_start(int notepad);
// Asks for everything to be put back. Done at the next frame of a mission, on the game's own thread; it stays off.
void game_ask_off(void);
