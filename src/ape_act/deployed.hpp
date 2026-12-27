#ifndef APE_APE_ACT_DEPLOYED_HPP
#define APE_APE_ACT_DEPLOYED_HPP

// Reading the marked structs the patcher rewrites in the deployed file (ADR-0006).

#include <cstddef>

namespace ape {

// A copy of `s` as it sits in this ape.act's .data, i.e. as the patcher left
// it. Read through a volatile pointer, so it is never folded to the build-time
// defaults.
template <typename T>
T read_deployed(const T& s) {
  const volatile unsigned char* src =
      reinterpret_cast<const volatile unsigned char*>(&s);
  T c{};
  unsigned char* dst = reinterpret_cast<unsigned char*>(&c);
  for (std::size_t i = 0; i < sizeof(T); ++i) dst[i] = src[i];
  return c;
}

}  // namespace ape

#endif  // APE_APE_ACT_DEPLOYED_HPP
