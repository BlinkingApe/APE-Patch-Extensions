#ifndef APE_MODS_DEPTH_STRESS_EXTRAS_HPP
#define APE_MODS_DEPTH_STRESS_EXTRAS_HPP

// What depth stress keeps in ape.act beside its constants (ADR-0006, ticket 37):
// the player's own flooding warning, and a note the patcher leaves for itself.
//
// A struct of its own, because a new field in constants.hpp would need a new
// version there, and then the settings in an ape.act from v1.16 could no longer be
// read. The layout is a contract with the patcher: change it only together with
// kExtrasVersion.

#include <cstddef>
#include <cstdint>

namespace ape {
namespace depth_stress {

constexpr char kExtrasMagic[8] = {'A', 'P', 'E', 'D', 'P', 'T', 'X', '1'};
constexpr std::uint32_t kExtrasVersion = 1;

struct Extras {
  char magic[8];
  std::uint32_t version;
  // The patcher switched Stiebler's Silent Running Fix off, so it may switch it on
  // again. Nothing in the game reads this.
  std::uint32_t silent_fix_by_ape;
  // The flooding warning in the alphabet of the game's texts, NUL-terminated: at
  // most 120 characters of one or two bytes.
  char warning[244];
};

// The layout gen_manifest.py records for the patcher (DEPTH_EXTRAS_FIELDS).
static_assert(sizeof(Extras) == 260, "patcher contract: struct is 260 bytes");
static_assert(offsetof(Extras, version) == 8, "patcher contract");
static_assert(offsetof(Extras, silent_fix_by_ape) == 12, "patcher contract");
static_assert(offsetof(Extras, warning) == 16, "patcher contract");

// A macro, because the struct and the text on its own both need it, and a second
// whole struct in ape.act would be taken for the one the patcher writes.
#define APE_DEFAULT_WARNING \
  "Water in the motor room, sir! Pump it out or stop the motors!"
constexpr char kDefaultWarning[] = APE_DEFAULT_WARNING;

constexpr Extras kDefaultExtras = {
    {'A', 'P', 'E', 'D', 'P', 'T', 'X', '1'},
    kExtrasVersion,
    0,
    APE_DEFAULT_WARNING};

// The text to hand the game: `e`'s own, or APE's default when `e` can't be trusted
// or its text is empty, not terminated, or holds a '%', which the game's sprintf
// would take for a value. Points into `e` or to static text.
const char* warning_text(const Extras& e);

}  // namespace depth_stress
}  // namespace ape

#endif  // APE_MODS_DEPTH_STRESS_EXTRAS_HPP
