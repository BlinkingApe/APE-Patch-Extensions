#ifndef APE_MODS_TORPEDO_FAULTS_TUBE_BLOCKS_HPP
#define APE_MODS_TORPEDO_FAULTS_TUBE_BLOCKS_HPP

// The torpedoes that failed to launch and can't be fired for a while. Apart from the
// shot table, where every order starts afresh.
//
// Timed with the game's date and clock, so a block survives midnight and follows time
// compression. The block belongs to the torpedo, not to the tube it lies in.

#include <algorithm>
#include <cstdint>
#include <vector>

#include "mods/torpedo_faults/rules.hpp"

namespace ape {
namespace torpedo_faults {

// When the order was given, in seconds of game time since some fixed day.
inline std::int64_t game_seconds(const ShotInputs& in) {
  // Days in the Gregorian calendar; the year begins in March, so that a leap day is
  // its last.
  const int y = in.date.month > 2 ? in.date.year : in.date.year - 1;
  const int m = in.date.month > 2 ? in.date.month - 3 : in.date.month + 9;
  const std::int64_t days =
      365LL * y + y / 4 - y / 100 + y / 400 + (153 * m + 2) / 5 + in.date.day;
  return days * 86400 + in.time_of_day_s;
}

class TubeBlocks {
 public:
  void start(const void* torpedo, std::int64_t now_s, float for_s) {
    drop(torpedo);
    blocks_.push_back({torpedo, now_s, now_s + static_cast<std::int64_t>(for_s)});
  }

  // How long this torpedo still can't be fired; 0 = it can. A block from later than
  // now is from a game that is gone, and its torpedo's address is in use again.
  int left_s(const void* torpedo, std::int64_t now_s) const {
    for (const Block& b : blocks_)
      if (b.torpedo == torpedo && b.from_s <= now_s && now_s < b.until_s)
        return static_cast<int>(b.until_s - now_s);
    return 0;
  }

  // The torpedo is gone.
  void drop(const void* torpedo) {
    blocks_.erase(std::remove_if(blocks_.begin(), blocks_.end(),
                                 [&](const Block& b) { return b.torpedo == torpedo; }),
                  blocks_.end());
  }

 private:
  struct Block {
    const void* torpedo;
    std::int64_t from_s, until_s;
  };
  std::vector<Block> blocks_;
};

}  // namespace torpedo_faults
}  // namespace ape

#endif  // APE_MODS_TORPEDO_FAULTS_TUBE_BLOCKS_HPP
