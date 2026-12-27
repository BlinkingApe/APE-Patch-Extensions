// The feature flags struct (ADR-0006): what the built ape.act carries, and when
// it is refused.

#include "doctest.h"

#include "core/feature_flags.hpp"

TEST_CASE("as built, depth stress is on and torpedo faults are off") {
  const ape::FeatureFlags f = ape::kDefaultFeatureFlags;
  CHECK(ape::rejected(f) == nullptr);
  CHECK(f.depth_stress == 1);
  CHECK(f.torpedo_faults == 0);
}

TEST_CASE("feature flags with a corrupted marker are rejected") {
  for (int i = 0; i < 8; ++i) {
    ape::FeatureFlags f = ape::kDefaultFeatureFlags;
    f.magic[i] ^= 0x20;
    CAPTURE(i);
    CHECK(ape::rejected(f) != nullptr);
  }
}

TEST_CASE("feature flags of another version are rejected") {
  ape::FeatureFlags f = ape::kDefaultFeatureFlags;
  f.version = ape::kFeatureFlagsVersion + 1;
  CHECK(ape::rejected(f) != nullptr);
}
