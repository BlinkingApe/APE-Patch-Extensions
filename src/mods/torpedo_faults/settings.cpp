#include "mods/torpedo_faults/settings.hpp"

#include <cstring>

namespace ape {
namespace torpedo_faults {

const char* rejected(const Settings& s) {
  if (std::memcmp(s.magic, kSettingsMagic, sizeof(kSettingsMagic)) != 0)
    return "marker mismatch";
  if (s.version != kSettingsVersion) return "version mismatch";
  return nullptr;
}

}  // namespace torpedo_faults
}  // namespace ape
