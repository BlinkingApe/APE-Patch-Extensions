#include "mods/torpedo_faults/rates.hpp"

#include <charconv>

namespace ape {
namespace torpedo_faults {

std::string changed_rates(const Rates& rates) {
  const Rates built_in;
  std::string out;
  for (const RateKey& k : kRateKeys) {
    if (rates.*k.pct == built_in.*k.pct) continue;
    char number[32];
    const std::to_chars_result r =
        std::to_chars(number, number + sizeof number, rates.*k.pct);
    if (!out.empty()) out += ' ';
    out += std::string(k.key) + "=" + std::string(number, r.ptr);
  }
  return out;
}

}  // namespace torpedo_faults
}  // namespace ape
