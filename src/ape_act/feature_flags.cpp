// The feature flags struct itself (ADR-0006). Non-const and in .data for the
// same reasons as the depth-stress struct (depth_stress_constants.cpp).

#include "ape_act/feature_flags.hpp"

#include "ape_act/deployed.hpp"

namespace ape {

FeatureFlags g_feature_flags = kDefaultFeatureFlags;

FeatureFlags read_deployed_feature_flags() { return read_deployed(g_feature_flags); }

}  // namespace ape
