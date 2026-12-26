#ifndef APE_MODS_TORPEDO_FAULTS_LOADED_TORPEDO_HPP
#define APE_MODS_TORPEDO_FAULTS_LOADED_TORPEDO_HPP

// Torpedoes that were in the water when the player saved (.scratch/torpedo-faults/PRD.md,
// "Saves"). Loading gives each of them a new pistol, with the game's own failures in it.
// They lose those again and otherwise stay as the save has them: no new roll. Pure, like
// rules.hpp.

#include <cstdint>

#include "mods/torpedo_faults/rules.hpp"

namespace ape {
namespace torpedo_faults {

enum class Owner { None, Player, Other };

// Whether a torpedo that runs without an order seen by APE came from a save. One saved
// between order and launch comes back without an owner. `game_mode` is as in hsie_fix.hpp.
bool is_loaded(std::int32_t game_mode, Owner owner, float run_m);

// Its first step: what to write, and the trace's note.
StepResult meet_loaded(TorpedoType type, const TorpedoState& now);

}  // namespace torpedo_faults
}  // namespace ape

#endif  // APE_MODS_TORPEDO_FAULTS_LOADED_TORPEDO_HPP
