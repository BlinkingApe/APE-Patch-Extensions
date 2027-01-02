// Real hydrophones' settings struct (ADR-0006): what the built ape.act carries,
// and when it is refused.

#include "doctest.h"

#include "mods/hydrophones/settings.hpp"

namespace hy = ape::hydrophones;

TEST_CASE("as built, real hydrophones are off, with the beat chart and no detailed log") {
  const hy::Settings s = hy::kDefaultSettings;
  CHECK(hy::rejected(s) == nullptr);
  CHECK(s.on == 0);
  CHECK(s.notepad == hy::kChart);
  CHECK(s.log == 0);
}

TEST_CASE("real hydrophones settings with a corrupted marker are rejected") {
  for (int i = 0; i < 8; ++i) {
    hy::Settings s = hy::kDefaultSettings;
    s.magic[i] ^= 0x20;
    CAPTURE(i);
    CHECK(hy::rejected(s) != nullptr);
  }
}

TEST_CASE("real hydrophones settings of another version are rejected") {
  hy::Settings s = hy::kDefaultSettings;
  s.version = hy::kSettingsVersion + 1;
  CHECK(hy::rejected(s) != nullptr);
}
