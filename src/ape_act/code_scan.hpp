#ifndef APE_APE_ACT_CODE_SCAN_HPP
#define APE_APE_ACT_CODE_SCAN_HPP

// Finding a byte signature (core/aob.hpp, ADR-0003) in the code of a loaded module.

#include <windows.h>

#include <cstdint>

namespace ape {

// The one place in the module's executable sections where `pattern` matches. Null,
// with `why`, when it matches nowhere or more than once: then it proves nothing.
const std::uint8_t* find_in_code(HMODULE module, const char* pattern, const char** why);

}  // namespace ape

#endif  // APE_APE_ACT_CODE_SCAN_HPP
