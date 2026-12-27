#ifndef APE_CORE_FEATURE_FLAGS_HPP
#define APE_CORE_FEATURE_FLAGS_HPP

// ape.act's feature flags struct (ADR-0006): which runtime features are on.
//
// ape.act serves more than one feature, so its being deployed doesn't say which
// of them the player wants. One instance lives in ape.act's own .data
// (src/ape_act/feature_flags.cpp), marked, recorded in the manifest and written
// by the patcher like every other struct there. It holds nothing but the
// flags; each feature's settings stay in that feature's own struct.
//
// An ape.act from before this struct (v1.15 and earlier) has depth stress only,
// and the patcher reads it back as that. The layout is a contract with the
// patcher: change it only together with kFeatureFlagsVersion.

#include <cstddef>
#include <cstdint>
#include <cstring>

namespace ape {

// The marker: 8 bytes, then a version. gen_manifest.py requires the two together
// to occur exactly once in the built ape.act.
constexpr char kFeatureFlagsMagic[8] = {'A', 'P', 'E', 'F', 'E', 'A', 'T', '1'};
constexpr std::uint32_t kFeatureFlagsVersion = 1;

struct FeatureFlags {
  char magic[8];
  std::uint32_t version;
  std::uint32_t depth_stress;    // 0 = off, anything else = on
  std::uint32_t torpedo_faults;
};

// The layout gen_manifest.py records for the patcher (FEATURE_FLAGS_FIELDS).
static_assert(sizeof(FeatureFlags) == 20, "patcher contract: struct is 20 bytes");
static_assert(offsetof(FeatureFlags, version) == 8, "patcher contract");
static_assert(offsetof(FeatureFlags, depth_stress) == 12, "patcher contract");
static_assert(offsetof(FeatureFlags, torpedo_faults) == 16, "patcher contract");

// As built, ape.act runs what it ran before it had flags: depth stress alone.
constexpr FeatureFlags kDefaultFeatureFlags = {
    {'A', 'P', 'E', 'F', 'E', 'A', 'T', '1'}, kFeatureFlagsVersion, 1, 0};

// Why a flags struct read out of ape.act can't be trusted (static text), or
// null when it can. Rejected flags mean no feature starts.
inline const char* rejected(const FeatureFlags& f) {
  if (std::memcmp(f.magic, kFeatureFlagsMagic, sizeof(kFeatureFlagsMagic)) != 0)
    return "marker mismatch";
  if (f.version != kFeatureFlagsVersion) return "version mismatch";
  return nullptr;
}

}  // namespace ape

#endif  // APE_CORE_FEATURE_FLAGS_HPP
