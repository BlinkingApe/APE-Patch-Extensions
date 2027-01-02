// Real High Tones on a stand-in for the game's station, its list of sounds and their
// buffers. Takes in the source itself, for what it keeps to itself.

#include "doctest.h"

#include "ape_act/high_tones.cpp"

namespace ht = ape::high_tones;

namespace {

struct Buffer : IDirectSoundBuffer {
  std::vector<unsigned char>* memory = nullptr;
  int writes = 0;
  HRESULT __stdcall QueryInterface(REFIID, void**) override { return E_FAIL; }
  ULONG __stdcall AddRef() override { return 1; }
  ULONG __stdcall Release() override { return 1; }
  HRESULT __stdcall GetCaps(LPDSBCAPS) override { return E_FAIL; }
  HRESULT __stdcall GetCurrentPosition(LPDWORD, LPDWORD) override { return E_FAIL; }
  HRESULT __stdcall GetFormat(LPWAVEFORMATEX, DWORD, LPDWORD) override { return E_FAIL; }
  HRESULT __stdcall GetVolume(LPLONG) override { return E_FAIL; }
  HRESULT __stdcall GetPan(LPLONG) override { return E_FAIL; }
  HRESULT __stdcall GetFrequency(LPDWORD) override { return E_FAIL; }
  HRESULT __stdcall GetStatus(LPDWORD) override { return E_FAIL; }
  HRESULT __stdcall Initialize(LPDIRECTSOUND, LPCDSBUFFERDESC) override { return E_FAIL; }
  HRESULT __stdcall Lock(DWORD from, DWORD size, LPVOID* p, LPDWORD n, LPVOID*, LPDWORD, DWORD) override {
    REQUIRE(from + size <= memory->size());
    *p = memory->data() + from; *n = size;
    return DS_OK;
  }
  HRESULT __stdcall Play(DWORD, DWORD, DWORD) override { return E_FAIL; }
  HRESULT __stdcall SetCurrentPosition(DWORD) override { return E_FAIL; }
  HRESULT __stdcall SetFormat(LPCWAVEFORMATEX) override { return E_FAIL; }
  HRESULT __stdcall SetVolume(LONG) override { return E_FAIL; }
  HRESULT __stdcall SetPan(LONG) override { return E_FAIL; }
  HRESULT __stdcall SetFrequency(DWORD) override { return E_FAIL; }
  HRESULT __stdcall Stop() override { return E_FAIL; }
  HRESULT __stdcall Unlock(LPVOID, DWORD n, LPVOID, DWORD) override { if (n) ++writes; return DS_OK; }
  HRESULT __stdcall Restore() override { return E_FAIL; }
};

alignas(4) unsigned char game_sound[0x10000], station[0x40], mission[0x40], dials[0x200];
alignas(4) unsigned char node[3][0x20], source[3][0x100], voice[3][0x300], played[3][0x200];
Buffer buffer[3];
std::vector<unsigned char> merchants, other;
void* the_mission = mission;

std::vector<unsigned char> samples(std::initializer_list<int> first, int n) {
  std::vector<unsigned char> v(n * 2);
  int i = 0;
  for (int x : first) { const std::int16_t s = static_cast<std::int16_t>(x); std::memcpy(&v[2 * i++], &s, 2); }
  return v;
}

void frame() { ht::g_next_look = GetTickCount(); ht::on_frame(dials); }
float knob() { return ht::at<float>(station, 0x2c); }
void knob(float v) { ht::at<float>(station, 0x2c) = v; }
float dial() { return ht::at<float>(dials, 0x10c); }
float volume() { return ht::at<float>(game_sound, 0xf054); }
void player_at(int place) { ht::at<int>(game_sound, 0xf964) = place; }

// Two merchants that share their sound's memory, and another sound of the same length.
void build() {
  std::vector<unsigned char> wav(44);
  const auto plain = samples({100, 32000, -32000, 7}, 100);
  wav.insert(wav.end(), plain.begin(), plain.end());
  REQUIRE(ht::make(ht::g_sounds[0], wav, samples({5, 5000, -5000, 0}, 100)));
  ht::g_sounds[1] = ht::Sound();
  ht::g_sounds[1].plain.assign(10, 1);  // no buffer is as short
  ht::g_sounds[1].rich.assign(10, 2);
  merchants = plain;
  other = samples({1, 2, 3}, 100);
  std::memset(game_sound, 0, sizeof game_sound);
  ht::at<void*>(game_sound, 0xfac4) = node[0];
  for (int i = 0; i < 3; ++i) {
    ht::at<void*>(node[i], 4) = i < 2 ? node[i + 1] : nullptr;
    ht::at<void*>(node[i], 0xc) = source[i];
    ht::at<void*>(source[i], 0x88) = voice[i];
    ht::at<void*>(voice[i], 0x2bc) = played[i];
    played[i][0] = 1; played[i][0x150] = 1;
    ht::at<void*>(played[i], 8) = static_cast<IDirectSoundBuffer*>(&buffer[i]);
    ht::at<int>(played[i], 0x10) = 200;
    buffer[i].memory = i < 2 ? &merchants : &other;
    buffer[i].writes = 0;
  }
  ht::at<void*>(mission, 0x20) = station;
  ht::g_mission = &the_mission;
  ht::g_game_sound = reinterpret_cast<unsigned char*>(game_sound);
  ht::g_state = ht::kReady;
  ht::g_test = true;
  ht::g_listening = ht::g_right = false;
  ht::g_dial_left = -1;
  ht::g_dial_right = 1;
  knob(1); player_at(2);
}

}  // namespace

TEST_CASE("the tones are added to the game's recording, and no sample runs over") {
  build();
  CHECK(ht::g_sounds[0].rich == samples({105, 32767, -32768, 7}, 100));
}

TEST_CASE("each game has tracks of its own, as long as its recordings, and KC's never run over") {
  namespace ps = ape::propeller_sounds;
  CHECK(&ht::kGames[0].recordings == &ps::kRecordings);
  CHECK(&ht::kGames[1].recordings == &ps::kKcRecordings);
  CHECK((ht::kGames[0].left == -1 && ht::kGames[0].right == 1));
  for (const ht::Game& g : ht::kGames)
    for (int i = 0; i < ps::kCount; ++i)
      CHECK(ps::built_in(g.tones[i]).size() == g.recordings[i].size - ps::kHeader);
  CHECK(ps::built_in(ht::kGames[0].tones[0]) != ps::built_in(ht::kGames[1].tones[0]));
  const int loudest[] = {8678, 9316};  // in KC's recordings, which are not here: even both peaks together fit
  for (int i = 0; i < ps::kCount; ++i) {
    const auto tones = ps::built_in(ht::kGames[1].tones[i]);
    int most = 0;
    for (std::size_t k = 0; k + 1 < tones.size(); k += 2) {
      std::int16_t s;
      std::memcpy(&s, &tones[k], 2);
      most = (std::max)(most, std::abs(static_cast<int>(s)));
    }
    CHECK(most > 0);
    CHECK(most + loudest[i] <= 32767);
  }
}

TEST_CASE("without propeller recordings we know there are no high tones and nothing is touched") {
  ape::Logger log("");
  const char* why = ht::start(log);
  REQUIRE(why != nullptr);
  CHECK(std::string(why).find("propeller sounds") != std::string::npos);
}

TEST_CASE("KC's knob is shown at the 0 and the 10 of its scale, the game's lowest and highest volume") {
  build();
  ht::g_dial_left = ht::kGames[1].left;
  ht::g_dial_right = ht::kGames[1].right;
  player_at(4); frame();
  CHECK(dial() == doctest::Approx(0.8));
  knob(knob() + 0.01f); frame();
  CHECK(dial() == 1);
  CHECK(merchants == ht::g_sounds[0].rich);
}

TEST_CASE("away from the station the knob lies left and nothing else is touched") {
  build();
  frame();
  CHECK(dial() == -1);
  CHECK(knob() == 1);
  CHECK(volume() == 0);
  CHECK(merchants == ht::g_sounds[0].plain);
}

TEST_CASE("one notch turns it right, one back left, and each time the sound changes at once for all ships") {
  build();
  player_at(4); frame();
  CHECK((dial() == -1 && volume() == 1));
  for (int round = 0; round < 2; ++round) {
    knob(knob() + 0.01f); frame();
    CHECK((dial() == 1 && volume() == 1));
    CHECK(merchants == ht::g_sounds[0].rich);
    knob(knob() + 0.01f); frame();  // it is there already
    CHECK(dial() == 1);
    knob(knob() - 0.01f); frame();
    CHECK((dial() == -1 && volume() == 1));
    CHECK(merchants == ht::g_sounds[0].plain);
    knob(knob() - 0.01f); frame();
    CHECK(dial() == -1);
  }
  CHECK(buffer[0].writes == 4);
  CHECK(buffer[1].writes == 0);  // it shares the first one's memory
  CHECK(buffer[2].writes == 0);
  CHECK(other == samples({1, 2, 3}, 100));
}

TEST_CASE("sh5.act's full volume is no turn") {
  build();
  player_at(4); frame();
  knob(1); frame();
  CHECK(dial() == -1);
  knob(knob() + 0.01f); frame();
  knob(1); frame();
  CHECK(dial() == 1);
}

TEST_CASE("leaving the station turns the knob left and takes the tones out") {
  build();
  player_at(4); frame();
  knob(knob() + 0.01f); frame();
  player_at(2); frame();
  CHECK(dial() == -1);
  CHECK(merchants == ht::g_sounds[0].plain);
  player_at(4); frame();
  CHECK(dial() == -1);
  CHECK(merchants == ht::g_sounds[0].plain);
}

TEST_CASE("a recording that the game loads anew while the knob is right gets the tones too") {
  build();
  player_at(4); frame();
  knob(knob() + 0.01f); frame();
  merchants = ht::g_sounds[0].plain;
  frame();
  CHECK(merchants == ht::g_sounds[0].rich);
}
