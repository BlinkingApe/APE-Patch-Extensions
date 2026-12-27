#ifndef APE_MODS_TORPEDO_FAULTS_SETTINGS_HPP
#define APE_MODS_TORPEDO_FAULTS_SETTINGS_HPP

// Torpedo faults' settings struct (ADR-0006): what the player chose in the
// patcher's window.
//
// One instance lives in ape.act's own .data (src/ape_act/
// torpedo_faults_settings.cpp), marked, recorded in the manifest and written by
// the patcher like depth stress's. Whether the feature is on at all is a flag
// in feature_flags.hpp. The layout is a contract with the patcher: change it
// only together with kSettingsVersion.

#include <cstddef>
#include <cstdint>

namespace ape {
namespace torpedo_faults {

// The marker: 8 bytes, then a version. gen_manifest.py requires the two together
// to occur exactly once in the built ape.act.
constexpr char kSettingsMagic[8] = {'A', 'P', 'E', 'T', 'O', 'R', 'P', '1'};
constexpr std::uint32_t kSettingsVersion = 1;

struct Settings {
  char magic[8];
  std::uint32_t version;
  float multiplier;  // every chance is multiplied by this
  // The fault groups: 0 = off, anything else = on.
  std::uint32_t course;
  std::uint32_t depth;
  std::uint32_t pistol;
  std::uint32_t pattern;
  std::uint32_t propulsion;  // shown as "Propulsion and launch"
};

// The layout gen_manifest.py records for the patcher (TORPEDO_FAULTS_FIELDS).
static_assert(sizeof(Settings) == 36, "patcher contract: struct is 36 bytes");
static_assert(offsetof(Settings, version) == 8, "patcher contract");
static_assert(offsetof(Settings, multiplier) == 12, "patcher contract");
static_assert(offsetof(Settings, course) == 16, "patcher contract");
static_assert(offsetof(Settings, depth) == 20, "patcher contract");
static_assert(offsetof(Settings, pistol) == 24, "patcher contract");
static_assert(offsetof(Settings, pattern) == 28, "patcher contract");
static_assert(offsetof(Settings, propulsion) == 32, "patcher contract");

constexpr Settings kDefaultSettings = {
    {'A', 'P', 'E', 'T', 'O', 'R', 'P', '1'}, kSettingsVersion, 1.0f, 1, 1, 1, 1, 1};

// Why a struct read out of ape.act can't be trusted (static text), or null when
// it can. In a source file of its own, because the compiler puts the marker it
// compares with next to that file's other constants, and one that starts with a 1
// would read as the version.
const char* rejected(const Settings& s);

}  // namespace torpedo_faults
}  // namespace ape

#endif  // APE_MODS_TORPEDO_FAULTS_SETTINGS_HPP
