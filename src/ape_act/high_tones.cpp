#include "ape_act/high_tones.hpp"

#include <windows.h>
#include <dsound.h>

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

#include "ape_act/game_root.hpp"
#include "ape_act/propeller_sounds.hpp"

namespace ape {
namespace high_tones {
namespace {

typedef unsigned char u8;

template <typename T>
T& at(void* p, std::size_t offset) { return *reinterpret_cast<T*>(static_cast<u8*>(p) + offset); }

struct Place { std::uintptr_t at; int n; const char* bytes; };

// -- sh3.exe (at 0x400000; the same in OAE and KC) ----------------------------------
// Once per frame of a mission the game copies what its dials show into a table (esi).
// The call comes right after the knob's value.
constexpr std::uintptr_t kDialsCall = 0x4a237d, kDialsRoutine = 0x4b6350;
constexpr std::size_t kKnobDial = 0x10c;  // in the table: -1 = fully left, 1 = fully right
const Place kPlaces[] = {
    {0x4a2367, 24, "\x8b\x15\xc4\x46\x55\x00\x8b\x42\x20\x8b\x48\x2c\x89\x8e\x0c\x01\x00\x00\x8b\xcf\x33\xed\xe8\xce"},
    {0x514a4d, 6, "\xd8\x0d\xe0\x1c\x52\x00"},  // one notch of the knob is 0.01
};
constexpr std::size_t kStation = 0x20, kKnob = 0x2c;  // in the mission; in the station
void** g_mission = reinterpret_cast<void**>(0x5546c4);

// -- SH3Sound.act -------------------------------------------------------------------
constexpr std::size_t kSources = 0xfac4, kPlayer = 0xf964, kVolume = 0xf054;
constexpr int kAtStation = 4;
constexpr struct { std::size_t at, to; } kSoundValues[] = {{0x92d6, kPlayer}, {0x92fb, kSources}, {0x9537, kVolume}};
constexpr std::size_t kNext = 4, kSource = 0xc;  // in the list
constexpr std::size_t kVoice = 0x88;             // in a source

// -- sound.act: what a voice plays ----------------------------------------------------
constexpr std::size_t kPlayed = 0x2bc, kBuffer = 8, kBytes = 0x10, kWhole = 0x150;
const Place kSoundPlaces[] = {
    {0x80d0, 12, "\x51\x56\x8b\xf1\x8b\x86\xbc\x02\x00\x00\x85\xc0"},
    {0x5063, 6, "\x56\x8b\x71\x08\x57\x8b"},
};

// -- The sounds ---------------------------------------------------------------------

struct Sound {
  std::vector<u8> plain, rich;  // the game's recording, and with the tones
  std::size_t probe = 0;        // where the two differ most, to tell them apart
} g_sounds[propeller_sounds::kCount];
constexpr DWORD kProbe = 64;

Logger* g_log = nullptr;
u8* g_game_sound = nullptr;  // SH3Sound.act
enum { kUnchecked, kReady, kOff } g_state = kUnchecked;
bool g_listening = false, g_right = false;
bool g_test = false;  // there is no SH3Sound.act then

// What belongs to one game. `left` and `right` are where its dial shows the knob. KC 2.7's Type VII
// has a scale from 0 to 10, which the game's own lowest and highest volume, 0.8 and 1, span.
struct Game {
  const propeller_sounds::Recording (&recordings)[propeller_sounds::kCount];
  const char* tones[propeller_sounds::kCount];
  float left, right;
};
const Game kGames[] = {
    {propeller_sounds::kRecordings, {"HIGH_TONES_4", "HIGH_TONES_5"}, -1, 1},
    {propeller_sounds::kKcRecordings, {"HIGH_TONES_KC_4", "HIGH_TONES_KC_5"}, 0.8f, 1},
};
float g_dial_left = -1, g_dial_right = 1;
DWORD g_next_look = 0;

// Between two notches the station's own value rests in the middle: a notch moves it
// off, and by which way one sees where the player turned. sh5.act sets it to exactly 1
// once a mission, in OAE and KC, which is no turn.
constexpr float kRest = 0.9f;

bool make(Sound& s, std::vector<u8> wav, const std::vector<u8>& tones) {
  s.plain.assign(wav.begin() + propeller_sounds::kHeader, wav.end());
  if (s.plain.size() != tones.size() || s.plain.size() < kProbe) return false;
  s.rich.resize(s.plain.size());
  int most = 0;
  for (std::size_t i = 0; i + 1 < s.plain.size(); i += 2) {
    std::int16_t a, b;
    std::memcpy(&a, &s.plain[i], 2);
    std::memcpy(&b, &tones[i], 2);
    const std::int16_t sum = static_cast<std::int16_t>((std::max)(-32768, (std::min)(32767, a + b)));
    std::memcpy(&s.rich[i], &sum, 2);
    if (std::abs(b) > most && i + kProbe <= s.plain.size()) { most = std::abs(b); s.probe = i; }
  }
  return most > 0;
}

// Puts the wanted sound into this buffer, unless it is there already. The game's
// buffers of one recording share their memory, so one usually does for all ships.
void put(IDirectSoundBuffer* buffer, const Sound& s, bool rich) {
  const std::vector<u8>&want = rich ? s.rich : s.plain, &other = rich ? s.plain : s.rich;
  void *p = nullptr, *p2 = nullptr;
  DWORD n = 0, n2 = 0;
  if (FAILED(buffer->Lock(static_cast<DWORD>(s.probe), kProbe, &p, &n, &p2, &n2, 0))) return;
  const bool turn = n == kProbe && std::memcmp(p, &other[s.probe], kProbe) == 0;
  buffer->Unlock(p, 0, p2, 0);
  // Neither of the two: not a sound we know, so it is left alone.
  if (!turn || FAILED(buffer->Lock(0, static_cast<DWORD>(want.size()), &p, &n, &p2, &n2, 0))) return;
  const bool whole = n == want.size();
  if (whole) std::memcpy(p, want.data(), n);
  buffer->Unlock(p, whole ? n : 0, p2, 0);
}

void put_everywhere(bool rich) {
  for (u8* node = at<u8*>(g_game_sound, kSources); node; node = at<u8*>(node, kNext)) {
    u8* source = at<u8*>(node, kSource);
    u8* voice = source ? at<u8*>(source, kVoice) : nullptr;
    u8* played = voice ? at<u8*>(voice, kPlayed) : nullptr;
    if (!played || !at<u8>(played, 0) || at<u8>(played, kWhole) != 1) continue;
    IDirectSoundBuffer* buffer = at<IDirectSoundBuffer*>(played, kBuffer);
    for (const Sound& s : g_sounds)
      if (buffer && at<std::uint32_t>(played, kBytes) == s.plain.size()) put(buffer, s, rich);
  }
}

// The other modules are only there once a mission runs.
bool sound_as_expected() {
  u8* sound = reinterpret_cast<u8*>(GetModuleHandleA("SH3Sound.act"));
  u8* player = reinterpret_cast<u8*>(GetModuleHandleA("sound.act"));
  if (!sound || !player) return false;
  for (const auto& v : kSoundValues)
    if (!readable(sound + v.at, 4) || at<u8*>(sound, v.at) != sound + v.to) return false;
  for (const Place& p : kSoundPlaces)
    if (!readable(player + p.at, p.n) || std::memcmp(player + p.at, p.bytes, p.n) != 0) return false;
  g_game_sound = sound;
  return true;
}

void on_frame(void* dials) {
  if (g_state == kReady && !g_test && reinterpret_cast<u8*>(GetModuleHandleA("SH3Sound.act")) != g_game_sound) g_state = kUnchecked;
  if (g_state == kUnchecked) {
    g_state = sound_as_expected() ? kReady : kOff;
    if (g_log) g_log->logf(g_state == kReady ? "[hydrophones] the volume knob switches the real high tones"
                                             : "[hydrophones] no real high tones: the game's sound modules are not as expected");
  }
  if (g_state != kReady) return;
  u8* station = at<u8*>(*g_mission, kStation);  // the game has just read from it
  const bool listening = at<int>(g_game_sound, kPlayer) == kAtStation;
  float& knob = at<float>(station, kKnob);
  bool look = false;
  if (listening != g_listening) {
    g_listening = listening;
    g_right = false;
    knob = kRest;
    look = true;
  } else if (listening && knob != kRest) {
    if (knob < 1) {
      const bool right = knob > kRest;
      look = right != g_right;
      g_right = right;
    }
    knob = kRest;
  }
  at<float>(dials, kKnobDial) = g_right ? g_dial_right : g_dial_left;
  if (listening) at<float>(g_game_sound, kVolume) = 1;
  const DWORD now = GetTickCount();
  // And now and then: ships come, and their sounds may be loaded anew.
  if (look || (listening && static_cast<LONG>(now - g_next_look) >= 0)) {
    g_next_look = now + 250;
    put_everywhere(g_right);
  }
}

std::uintptr_t g_routine = kDialsRoutine;

__declspec(naked) void dials_hook() {
  __asm {
    push ecx
    push esi
    call on_frame
    add esp, 4
    pop ecx
    jmp dword ptr [g_routine]
  }
}

}  // namespace

const char* start(Logger& log) {
  const std::string root = game_root() + "\\";
  const Game* game = nullptr;
  for (const Game& g : kGames)
    if (propeller_sounds::has(root, g.recordings)) game = &g;
  if (!game) return "they are made for the propeller sounds of OAE and GWX-KC, and this game has others";
  for (int i = 0; i < propeller_sounds::kCount; ++i) {
    std::vector<u8> wav;
    if (!propeller_sounds::read(root, game->recordings[i], wav) || !make(g_sounds[i], wav, propeller_sounds::built_in(game->tones[i])))
      return "they are missing from ape.act";
  }
  g_dial_left = game->left;
  g_dial_right = game->right;
  for (const Place& p : kPlaces)
    if (!readable(reinterpret_cast<void*>(p.at), p.n) || std::memcmp(reinterpret_cast<void*>(p.at), p.bytes, p.n) != 0)
      return "the game's code is not as expected";
  g_log = &log;
  if (!turn_call(kDialsCall, kDialsRoutine, reinterpret_cast<std::uintptr_t>(&dials_hook))) return "the game's code cannot be changed";
  return nullptr;
}

}  // namespace high_tones
}  // namespace ape
