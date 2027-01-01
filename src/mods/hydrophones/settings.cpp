#include "mods/hydrophones/settings.hpp"

#include <cstring>

namespace ape {
namespace hydrophones {

const char* rejected(const Settings& s) {
  if (std::memcmp(s.magic, kSettingsMagic, sizeof(kSettingsMagic)) != 0)
    return "marker mismatch";
  if (s.version != kSettingsVersion) return "version mismatch";
  return nullptr;
}

}  // namespace hydrophones
}  // namespace ape
