#ifndef APE_MODS_HYDROPHONES_SETTINGS_HPP
#define APE_MODS_HYDROPHONES_SETTINGS_HPP

// Real hydrophones' settings struct (ADR-0006): what the player chose in the
// patcher's window.
//
// One instance lives in ape.act's own .data (src/ape_act/
// hydrophones_settings.cpp), marked, recorded in the manifest and written by the
// patcher like the others. Unlike the other two features, this one has its
// on/off switch here and not in feature_flags.hpp: a new flag there would need a
// new version of that struct, and then the settings in an ape.act from v1.16
// could no longer be read. The layout is a contract with the patcher: change it
// only together with kSettingsVersion.

#include <cstddef>
#include <cstdint>

namespace ape {
namespace hydrophones {

// The marker: 8 bytes, then a version. gen_manifest.py requires the two together
// to occur exactly once in the built ape.act.
constexpr char kSettingsMagic[8] = {'A', 'P', 'E', 'H', 'Y', 'D', 'R', '1'};
constexpr std::uint32_t kSettingsVersion = 1;

constexpr std::uint32_t kChart = 0, kNotepad = 1, kNothing = 2;

// For `on` and `log`, 0 = off and anything else = on.
struct Settings {
  char magic[8];
  std::uint32_t version;
  std::uint32_t on;       // the feature itself
  // What lies at the station: 0 the beat chart (or nothing, if the game's propeller
  // sound isn't the one it is made for), 1 the game's notepad, 2 nothing. v1.17 knew
  // only 0 and 1, with 0 for nothing.
  std::uint32_t notepad;
  // The detailed log, for tests: it shows what the crew cannot know. The patcher
  // always writes 0.
  std::uint32_t log;
};

// The layout gen_manifest.py records for the patcher (HYDROPHONES_FIELDS).
static_assert(sizeof(Settings) == 24, "patcher contract: struct is 24 bytes");
static_assert(offsetof(Settings, version) == 8, "patcher contract");
static_assert(offsetof(Settings, on) == 12, "patcher contract");
static_assert(offsetof(Settings, notepad) == 16, "patcher contract");
static_assert(offsetof(Settings, log) == 20, "patcher contract");

constexpr Settings kDefaultSettings = {
    {'A', 'P', 'E', 'H', 'Y', 'D', 'R', '1'}, kSettingsVersion, 0, 0, 0};

// Why a struct read out of ape.act can't be trusted (static text), or null when
// it can. In a source file of its own for the reason given in torpedo faults'
// settings.hpp.
const char* rejected(const Settings& s);

}  // namespace hydrophones
}  // namespace ape

#endif  // APE_MODS_HYDROPHONES_SETTINGS_HPP
