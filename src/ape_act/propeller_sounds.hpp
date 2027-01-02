#ifndef APE_APE_ACT_PROPELLER_SOUNDS_HPP
#define APE_APE_ACT_PROPELLER_SOUNDS_HPP

// The recordings of merchants' and warships' propellers that APE knows. The beat chart
// has a sheet and the high tones have their tracks for OAE's and for GWX-KC's.

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace ape {
namespace propeller_sounds {

struct Recording { const char* file; std::size_t size; std::uint64_t hash; };
constexpr int kCount = 2;
constexpr Recording kRecordings[kCount] = {
    {"data/Sound/Propeller_4_hyd.wav", 162244, 0xdf88453aab1d7b35ull},
    {"data/Sound/Propeller_5_hyd.wav", 170816, 0x89ea999b5d58d755ull},
};
constexpr Recording kKcRecordings[kCount] = {
    {"data/Sound/Propeller_4_hyd.wav", 191770, 0xd27e9b41c6c51697ull},
    {"data/Sound/Propeller_5_hyd.wav", 153426, 0x0064d45a424e9bffull},
};
constexpr std::size_t kHeader = 44;  // the bytes of each file before its sound

bool read_file(const std::string& path, std::vector<unsigned char>& out);

// Reads a recording from the game folder (with its backslash). False if it is missing or another one.
bool read(const std::string& root, const Recording& r, std::vector<unsigned char>& out);

// Whether the game folder has all of these recordings.
bool has(const std::string& root, const Recording (&recordings)[kCount]);

// A piece of data built into ape.act; empty if it isn't there.
std::vector<unsigned char> built_in(const char* name);

}  // namespace propeller_sounds

bool readable(const void* p, std::size_t n);

// Makes the call (5 bytes, e8) at `call` go to `to` instead of `from`, in one step:
// the game may be running. False if it didn't go to `from`.
bool turn_call(std::uintptr_t call, std::uintptr_t from, std::uintptr_t to);

}  // namespace ape

#endif  // APE_APE_ACT_PROPELLER_SOUNDS_HPP
