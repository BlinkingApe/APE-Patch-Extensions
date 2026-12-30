#ifndef APE_APE_ACT_HYDROPHONES_SETTINGS_HPP
#define APE_APE_ACT_HYDROPHONES_SETTINGS_HPP

// ape.act's one instance of the real hydrophones settings struct, which the
// patcher rewrites in the deployed file (ADR-0006).

#include "mods/hydrophones/settings.hpp"

namespace ape {
namespace hydrophones {

// The struct as the patcher left it.
Settings read_deployed_settings();

}  // namespace hydrophones
}  // namespace ape

#endif  // APE_APE_ACT_HYDROPHONES_SETTINGS_HPP
