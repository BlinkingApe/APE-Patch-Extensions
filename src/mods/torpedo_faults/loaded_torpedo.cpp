#include "mods/torpedo_faults/loaded_torpedo.hpp"

#include "mods/torpedo_faults/hsie_fix.hpp"

namespace ape {
namespace torpedo_faults {

bool is_loaded(std::int32_t game_mode, Owner owner, float run_m) {
  if (game_mode != kSinglePlayer) return false;
  return owner == Owner::Player || (owner == Owner::None && run_m == 0);
}

StepResult meet_loaded(TorpedoType type, const TorpedoState& now) {
  StepResult out;
  out.writes = {{Field::FailsBelowDeg, 0}, {Field::StockWaveSensitivity, 0}};
  TraceRow r;
  r.kind = "note";
  r.name = "loaded_torpedo";
  r.detail = std::string(type_name(type)) + " from a save, " + where(now) +
             ": the game's own failures are off, no new roll";
  out.rows.push_back(r);
  return out;
}

}  // namespace torpedo_faults
}  // namespace ape
