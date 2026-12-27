#ifndef APE_APE_ACT_FEATURE_FLAGS_HPP
#define APE_APE_ACT_FEATURE_FLAGS_HPP

// ape.act's one instance of the feature flags struct, which the patcher
// rewrites in the deployed file (ADR-0006).

#include "core/feature_flags.hpp"

namespace ape {

// The struct as the patcher left it.
FeatureFlags read_deployed_feature_flags();

}  // namespace ape

#endif  // APE_APE_ACT_FEATURE_FLAGS_HPP
