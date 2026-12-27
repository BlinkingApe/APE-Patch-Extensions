#ifndef APE_MODS_TORPEDO_FAULTS_CHAIN_EXPLOSION_HPP
#define APE_MODS_TORPEDO_FAULTS_CHAIN_EXPLOSION_HPP

// A premature can set off armed torpedoes of its salvo that run close to it.
//
// It only marks them. Each rolls and explodes in its own next step(), so that the game
// destroys a torpedo only inside that torpedo's own step, and only once.

#include <functional>
#include <optional>
#include <vector>

#include "mods/torpedo_faults/launch_faults/launch_fault.hpp"
#include "mods/torpedo_faults/shot_table.hpp"

namespace ape {
namespace torpedo_faults {

constexpr char kChainName[] = "chain_explosion";

void order_chain(const Settings& settings, const Forced* forced, const Rates& rates, Plan& plan);

// Where a torpedo is at this moment. Not where it was at its last step: the game's zero
// point can have moved since.
using PositionOf = std::function<std::optional<Point>(const void* torpedo)>;

// To be called after every step() of a shot in the table. Does something only when that
// step was its salvo's first premature. Returns the rows for that shot's trace.
std::vector<TraceRow> start_chain(Shot& shot, ShotTable& shots, const PositionOf& position_of);

// Every step but the first, before the Launch Fault's own.
void step_chain(Moment& m);

}  // namespace torpedo_faults
}  // namespace ape

#endif  // APE_MODS_TORPEDO_FAULTS_CHAIN_EXPLOSION_HPP
