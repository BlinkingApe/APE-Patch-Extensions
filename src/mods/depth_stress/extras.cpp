#include "mods/depth_stress/extras.hpp"

#include <cstring>

namespace ape {
namespace depth_stress {

const char* warning_text(const Extras& e) {
  if (std::memcmp(e.magic, kExtrasMagic, sizeof(kExtrasMagic)) != 0 ||
      e.version != kExtrasVersion || e.warning[0] == '\0' ||
      !std::memchr(e.warning, '\0', sizeof(e.warning)) ||
      std::strchr(e.warning, '%'))
    return kDefaultWarning;
  return e.warning;
}

}  // namespace depth_stress
}  // namespace ape
