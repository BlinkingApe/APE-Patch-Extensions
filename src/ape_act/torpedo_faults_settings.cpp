// The torpedo faults settings struct itself (ADR-0006). Non-const and in .data
// for the same reasons as the depth-stress struct (depth_stress_constants.cpp).

#include "ape_act/torpedo_faults_settings.hpp"

#include "ape_act/deployed.hpp"

namespace ape {
namespace torpedo_faults {

Settings g_settings = kDefaultSettings;

Settings read_deployed_settings() { return read_deployed(g_settings); }

}  // namespace torpedo_faults
}  // namespace ape
