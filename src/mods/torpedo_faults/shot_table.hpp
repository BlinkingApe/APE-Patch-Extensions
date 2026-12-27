#ifndef APE_MODS_TORPEDO_FAULTS_SHOT_TABLE_HPP
#define APE_MODS_TORPEDO_FAULTS_SHOT_TABLE_HPP

// The shots that are ordered or running, by torpedo, and the running torpedoes that came
// from a save.
//
// A torpedo is known by its address, and the game reuses addresses. So an order
// always starts a fresh entry, and an entry goes when the game refuses the shot or
// destroys the torpedo: an old one must never meet a new torpedo.

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

#include "mods/torpedo_faults/rules.hpp"

namespace ape {
namespace torpedo_faults {

struct Shot {
  const void* torpedo = nullptr;
  int number = 0;  // from 1, in firing order; never reused
  int salvo = 0;   // the same for every shot of one salvo
  ShotInputs in;
  Plan plan;
  RunState run;
  // For the trace's report; empty while the trace is off. The rows of the order, and
  // then what happened.
  std::vector<TraceRow> ordered, events;
  // Where the torpedo was steering when its last step's steering was done. Null
  // before that.
  std::optional<float> course;
};

class ShotTable {
 public:
  // A shot has been ordered. The reference holds until the next start().
  Shot& start(const void* torpedo, bool new_salvo) {
    drop(torpedo);
    if (new_salvo || salvos_ == 0) ++salvos_;
    Shot s;
    s.torpedo = torpedo;
    s.number = ++shots_;
    s.salvo = salvos_;
    entries_.push_back(s);
    return entries_.back();
  }

  Shot* find(const void* torpedo) {
    for (Shot& s : entries_)
      if (s.torpedo == torpedo) return &s;
    return nullptr;
  }

  // Whether the game's own steering may run: until a fault takes it over, and always for
  // a torpedo without an entry, from a save or another boat's.
  bool game_steers(const void* torpedo) {
    const Shot* const shot = find(torpedo);
    return !shot || shot->run.game_steers;
  }

  // For a torpedo from a save, which is no shot: true the first time it is seen.
  bool new_loaded(const void* torpedo) {
    if (std::find(loaded_.begin(), loaded_.end(), torpedo) != loaded_.end()) return false;
    loaded_.push_back(torpedo);
    return true;
  }

  // It is gone, or no longer what it was.
  void drop(const void* torpedo) {
    loaded_.erase(std::remove(loaded_.begin(), loaded_.end(), torpedo), loaded_.end());
    for (std::size_t i = 0; i < entries_.size(); ++i)
      if (entries_[i].torpedo == torpedo) {
        entries_.erase(entries_.begin() + static_cast<std::ptrdiff_t>(i));
        return;
      }
  }

  std::vector<Shot>& all() { return entries_; }
  std::size_t size() const { return entries_.size(); }

 private:
  std::vector<Shot> entries_;
  std::vector<const void*> loaded_;
  int shots_ = 0;
  int salvos_ = 0;
};

// Tells which orders belong to one salvo. The game says how many shots of the salvo it
// has fired so far, which stays 0 when the first ones don't leave their tubes.
class Salvos {
 public:
  // Whether this order begins a new salvo; `salvo` is false for a single shot. The game
  // orders a whole salvo at once, tube by tube.
  bool begins(bool salvo, int fired_before, int tube, std::int64_t now_s) {
    const bool goes_on =
        salvo && (fired_before > 0 || (refused_ && tube > tube_ && now_s == now_s_));
    salvo_ = salvo;
    refused_ = false;
    tube_ = tube;
    now_s_ = now_s;
    return !goes_on;
  }
  // The last order's torpedo didn't leave its tube.
  void refused() { refused_ = salvo_; }

 private:
  bool salvo_ = false, refused_ = false;
  int tube_ = 0;
  std::int64_t now_s_ = 0;
};

}  // namespace torpedo_faults
}  // namespace ape

#endif  // APE_MODS_TORPEDO_FAULTS_SHOT_TABLE_HPP
