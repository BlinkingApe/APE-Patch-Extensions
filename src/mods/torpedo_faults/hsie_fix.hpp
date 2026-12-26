#ifndef APE_MODS_TORPEDO_FAULTS_HSIE_FIX_HPP
#define APE_MODS_TORPEDO_FAULTS_HSIE_FIX_HPP

// h.sie's own torpedo failures (.scratch/torpedo-faults/PRD.md, "Switching the old
// failures off"). One byte in memory switches them on or off for the whole game,
// multiplayer included, and h.sie reads it at every order.

#include <cstdint>

namespace ape {
namespace torpedo_faults {

// The game's own numbers: 0 single player, 1 multiplayer, 2 replay, 3 loading.
constexpr std::int32_t kSinglePlayer = 0;

// What the byte has to hold while the game carries out an order in this mode.
// `original` is what it held before APE touched it.
constexpr std::uint8_t hsie_switch(std::int32_t game_mode, std::uint8_t original) {
  return game_mode == kSinglePlayer ? 0 : original;
}

}  // namespace torpedo_faults
}  // namespace ape

#endif  // APE_MODS_TORPEDO_FAULTS_HSIE_FIX_HPP
