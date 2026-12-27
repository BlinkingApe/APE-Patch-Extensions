#ifndef APE_APE_ACT_TORPEDO_FAULTS_SETTINGS_HPP
#define APE_APE_ACT_TORPEDO_FAULTS_SETTINGS_HPP

// ape.act's one instance of the torpedo faults settings struct, which the
// patcher rewrites in the deployed file (ADR-0006).

#include "mods/torpedo_faults/settings.hpp"

namespace ape {
namespace torpedo_faults {

// The struct as the patcher left it.
Settings read_deployed_settings();

}  // namespace torpedo_faults
}  // namespace ape

#endif  // APE_APE_ACT_TORPEDO_FAULTS_SETTINGS_HPP
