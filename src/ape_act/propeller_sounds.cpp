#include "ape_act/propeller_sounds.hpp"

#include <windows.h>

#include <cstdio>
#include <mutex>

#include "ape_act/code_lock.hpp"

namespace ape {
namespace propeller_sounds {

typedef unsigned char u8;

static std::uint64_t fnv1a(const std::vector<u8>& bytes) {
  std::uint64_t h = 0xcbf29ce484222325ull;
  for (u8 b : bytes) h = (h ^ b) * 0x100000001b3ull;
  return h;
}

bool read_file(const std::string& path, std::vector<u8>& out) {
  std::FILE* f = std::fopen(path.c_str(), "rb");
  if (!f) return false;
  out.clear();
  u8 part[16384];
  for (std::size_t n; (n = std::fread(part, 1, sizeof part, f)) > 0;) out.insert(out.end(), part, part + n);
  const bool ok = !std::ferror(f);
  std::fclose(f);
  return ok;
}

bool read(const std::string& root, const Recording& r, std::vector<u8>& out) {
  return read_file(root + r.file, out) && out.size() == r.size && fnv1a(out) == r.hash;
}

bool has(const std::string& root, const Recording (&recordings)[kCount]) {
  std::vector<u8> sound;
  for (const Recording& r : recordings)
    if (!read(root, r, sound)) return false;
  return true;
}

std::vector<u8> built_in(const char* name) {
  HMODULE self = nullptr;
  if (!GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                          reinterpret_cast<LPCSTR>(&kRecordings), &self)) return {};
  HRSRC found = FindResourceA(self, name, reinterpret_cast<LPCSTR>(RT_RCDATA));
  HGLOBAL loaded = found ? LoadResource(self, found) : nullptr;
  const u8* bytes = loaded ? static_cast<const u8*>(LockResource(loaded)) : nullptr;
  return bytes ? std::vector<u8>(bytes, bytes + SizeofResource(self, found)) : std::vector<u8>();
}

}  // namespace propeller_sounds

bool readable(const void* p, std::size_t n) {
  MEMORY_BASIC_INFORMATION m;
  if (!p || !VirtualQuery(p, &m, sizeof m) || m.State != MEM_COMMIT || (m.Protect & (PAGE_NOACCESS | PAGE_GUARD))) return false;
  const unsigned char* end = static_cast<unsigned char*>(m.BaseAddress) + m.RegionSize;
  return static_cast<const unsigned char*>(p) + n <= end;
}

bool turn_call(std::uintptr_t call, std::uintptr_t from, std::uintptr_t to) {
  volatile LONG* target = reinterpret_cast<volatile LONG*>(call + 1);
  const LONG was = static_cast<LONG>(from - (call + 5)), now = static_cast<LONG>(to - (call + 5));
  std::lock_guard<std::mutex> lock(g_code_lock);
  DWORD old;
  if (!VirtualProtect(const_cast<LONG*>(target), 4, PAGE_EXECUTE_READWRITE, &old)) return false;
  const bool done = InterlockedCompareExchange(target, now, was) == was;
  VirtualProtect(const_cast<LONG*>(target), 4, old, &old);
  FlushInstructionCache(GetCurrentProcess(), const_cast<LONG*>(target), 4);
  return done;
}

}  // namespace ape
