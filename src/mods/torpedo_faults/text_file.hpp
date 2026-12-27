#ifndef APE_MODS_TORPEDO_FAULTS_TEXT_FILE_HPP
#define APE_MODS_TORPEDO_FAULTS_TEXT_FILE_HPP

// ape-torpedoes.ini, the optional text file for modders and testers (ADR-0006's
// exception). Pure: its text in, options out.

#include <cstdint>
#include <string>
#include <vector>

#include "mods/torpedo_faults/rates.hpp"
#include "mods/torpedo_faults/rules.hpp"

namespace ape {
namespace torpedo_faults {

constexpr char kTextFileName[] = "ape-torpedoes.ini";

struct TextOptions {
  bool trace = false;
  std::uint32_t seed = 0;  // 0 = random
  // One per shot, in firing order; the last repeats. Empty = every shot rolls.
  std::vector<Forced> force;
  std::string force_text;  // as it stands in the file
  Rates rates;             // these count whether or not the trace is on

  // The faults forced on shot `number` (from 1), or null. Forcing works only
  // while the trace is on.
  const Forced* forced(int number) const;
};

struct ParsedText {
  TextOptions options;
  // What was ignored and why, one line each, for ape_act.log.
  std::vector<std::string> notes;
};

// Anything missing, unknown or wrong keeps the built-in value.
ParsedText parse_text_file(const std::string& content);

}  // namespace torpedo_faults
}  // namespace ape

#endif  // APE_MODS_TORPEDO_FAULTS_TEXT_FILE_HPP
