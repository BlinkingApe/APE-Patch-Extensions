#ifndef APE_APE_ACT_CODE_LOCK_HPP
#define APE_APE_ACT_CODE_LOCK_HPP

// The lock around every change to the game's code. A change lifts the
// protection of a whole page, writes, and puts it back. Torpedo faults and real
// hydrophones both hook calls on one page, from threads of their own: without
// the lock one could put the protection back while the other still writes, and
// the game would crash.

#include <mutex>

namespace ape {

inline std::mutex g_code_lock;

}  // namespace ape

#endif  // APE_APE_ACT_CODE_LOCK_HPP
