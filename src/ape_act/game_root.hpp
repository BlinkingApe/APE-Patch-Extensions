#ifndef APE_APE_ACT_GAME_ROOT_HPP
#define APE_APE_ACT_GAME_ROOT_HPP

#include <windows.h>

#include <string>

namespace ape {

// Directory of the host process image (the game root), where the log goes.
inline std::string game_root() {
  char buf[MAX_PATH] = {0};
  const DWORD n = GetModuleFileNameA(nullptr, buf, MAX_PATH);
  std::string path(buf, n);
  const std::size_t slash = path.find_last_of("\\/");
  return slash == std::string::npos ? std::string() : path.substr(0, slash);
}

}  // namespace ape

#endif  // APE_APE_ACT_GAME_ROOT_HPP
