#include "ape_act/code_scan.hpp"

#include <cstddef>

#include "core/aob.hpp"

namespace ape {

const std::uint8_t* find_in_code(HMODULE module, const char* pattern, const char** why) {
  *why = nullptr;
  aob::Compiled c;
  if (!aob::compile(pattern, c)) {
    *why = "malformed pattern";
    return nullptr;
  }
  const auto* base = reinterpret_cast<const std::uint8_t*>(module);
  if (!base) {
    *why = "no host image";
    return nullptr;
  }
  const auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(base);
  const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS32*>(base + dos->e_lfanew);
  const IMAGE_SECTION_HEADER* sec = IMAGE_FIRST_SECTION(nt);
  std::size_t hits = 0;
  const std::uint8_t* match = nullptr;
  for (WORD i = 0; i < nt->FileHeader.NumberOfSections; ++i, ++sec) {
    if (!(sec->Characteristics & IMAGE_SCN_MEM_EXECUTE)) continue;
    const std::uint8_t* start = base + sec->VirtualAddress;
    std::size_t size = sec->Misc.VirtualSize;
    if (sec->SizeOfRawData < size) size = sec->SizeOfRawData;
    std::size_t first = 0;
    const std::size_t n = aob::count(c, start, size, &first);
    if (n && !match) match = start + first;
    hits += n;
  }
  if (hits == 1) return match;
  *why = hits ? "more than one match" : "no match";
  return nullptr;
}

}  // namespace ape
