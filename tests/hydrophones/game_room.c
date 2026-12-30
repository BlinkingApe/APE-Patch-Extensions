// Takes up the addresses at which the game keeps what the mod reads: game_test is loaded where the game would be. In a file of its own,
// linked first, so that no other data pushes it further up.
unsigned char game_room[0x200000] = {0};  // with a value, or it would count as "common" data and go last
