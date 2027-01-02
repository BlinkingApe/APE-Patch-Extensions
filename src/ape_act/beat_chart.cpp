#include "ape_act/beat_chart.hpp"

#include <windows.h>

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "ape_act/game_root.hpp"
#include "ape_act/propeller_sounds.hpp"

namespace ape {
namespace beat_chart {
namespace {

typedef unsigned char u8;

template <typename T>
T& at(void* p, std::size_t offset) { return *reinterpret_cast<T*>(static_cast<u8*>(p) + offset); }

// -- The game's code and objects (sh3.exe at 0x400000; the same in OAE and KC) ----

constexpr std::uintptr_t kNotepadCall = 0x474fbf;     // once per frame while the interior page is on screen
constexpr std::uintptr_t kNotepadRoutine = 0x474d70;  // shows, hides and fills in the notepad

struct Place { std::uintptr_t at; int n; const char* bytes; };
const Place kPlaces[] = {
    {kNotepadCall, 5, "\xe8\xac\xfd\xff\xff"},
    {kNotepadRoutine, 7, "\x51\xa1\xc4\x46\x55\x00\x56"},
    {0x474d7d, 6, "\x8b\x86\x18\x01\x00\x00"},                           // the page's notepad
    {0x4cb480, 10, "\xd9\x44\x24\x14\xd8\x1d\xac\xda\x51\x00"},          // moves an item
    {0x4cc320, 13, "\x81\xec\x0c\x01\x00\x00\x53\x8b\x9c\x24\x14\x01\x00"},  // gives an item a picture
    {0x4cf341, 14, "\x38\x9e\x0c\x01\x00\x00\x74\x7b\x38\x1d\x2e\x60\x56\x00"},      // drags an item
    {0x4cf359, 6, "\x38\x9e\x0d\x01\x00\x00"},                           // and changes its picture meanwhile,
    {0x4cf37d, 6, "\x38\x9e\x1c\x01\x00\x00"},                           // or its place
    {0x4ca420, 12, "\x8b\x81\xe8\x0a\x00\x00\x89\x81\xe4\x0a\x00\x00"},  // takes the mouse from an item
};

constexpr std::size_t kPageNotepad = 0x118;
// In every item of a menu. Places count from the parent's, upwards.
constexpr std::size_t kImages = 0x28, kDisplay = 0x38, kX = 0x78, kY = 0x7c, kWidth = 0x84, kHeight = 0x88, kShown = 0x8c;
// In a picture item: the player may drag it, it keeps its one picture meanwhile, it goes where he drags it.
constexpr std::size_t kDrag = 0x10c, kOnePicture = 0x10d, kDragMoves = 0x11c;
constexpr std::size_t kSlotMove = 0x38, kSlotFind = 0x54, kSlotHide = 0x60;

constexpr std::uint32_t kPaper = 0x330100ff;
constexpr std::uint32_t kOnPaper[] = {0x33010001, 0x33010002, 0x33010003, 0x33010011, 0x33010012, 0x33010022};

using Routine = void(__fastcall*)(void* page, void*);
using Move = void(__fastcall*)(void* item, void*, float x, float y, float w, float h, float speed);
using Find = void*(__fastcall*)(void* page, void*, std::uint32_t id, void* from, int quiet);
using Hide = void(__fastcall*)(void* item, void*);
using Release = void(__fastcall*)(void* input, void*);
using SetImage = void(__fastcall*)(void* images, void*, int index, const char* file, std::uint32_t flags,
                                   std::uint32_t format, std::uint32_t color, float x, float y, float w, float h);

// The vtables of a picture and of its images. Variables for the test's sake.
std::uintptr_t g_picture_vtable = 0x52ce30, g_images_vtable = 0x52ce24;
Routine g_routine = reinterpret_cast<Routine>(kNotepadRoutine);
void* g_input = reinterpret_cast<void*>(0x565560);  // the menus' mouse
constexpr std::size_t kHeld = 0xae4;                // in it: the item that holds it
Release g_release = reinterpret_cast<Release>(0x4ca420);

// -- The chart ---------------------------------------------------------------------

const char kFile[] = "data/Menu/Gui/APE_BeatChart.tga";
constexpr float kChartWidth = 420, kChartHeight = 686;  // the picture's own size, or its letters blur
constexpr float kTab = 28;                              // at the picture's lower edge
constexpr float kLeft = 10, kScreenTop = 1080;          // the menu is 1920 x 1080
constexpr float kAway = 5000;

Logger* g_log = nullptr;
bool g_failed = false;
bool g_told = false;

// The sheet made for this game's propeller sounds, by its name in ape.act. Null if there is none.
const char* sheet_for(const std::string& root) {
  if (propeller_sounds::has(root, propeller_sounds::kRecordings)) return "BEAT_CHART";
  if (propeller_sounds::has(root, propeller_sounds::kKcRecordings)) return "BEAT_CHART_KC";
  return nullptr;
}

// The picture from ape.act, put where the game looks for pictures.
bool put_picture(const char* sheet, const std::string& path) {
  const std::vector<u8> want = propeller_sounds::built_in(sheet);
  if (want.empty()) return false;
  std::vector<u8> have;
  if (propeller_sounds::read_file(path, have) && have == want) return true;
  std::FILE* f = std::fopen(path.c_str(), "wb");
  if (!f) return false;
  const bool written = std::fwrite(want.data(), 1, want.size(), f) == want.size();
  return (std::fclose(f) == 0) && written;
}

template <typename F>
F slot(void* object, std::size_t offset) { return at<F>(at<void*>(object, 0), offset); }

// Makes the notepad the chart. The game builds its menus anew at times; the size of
// the paper tells whether this one is done. False if it isn't the notepad we know.
bool dress(void* page, void* notepad) {
  const Find find = slot<Find>(page, kSlotFind);
  void* paper = find(page, nullptr, kPaper, notepad, 1);
  if (!readable(paper, 0x130)) return false;
  if (at<float>(paper, kWidth) == kChartWidth && at<float>(paper, kHeight) == kChartHeight) return true;
  if (at<std::uintptr_t>(paper, 0) != g_picture_vtable || at<std::uintptr_t>(paper, kImages) != g_images_vtable) return false;

  for (std::uint32_t id : kOnPaper) {
    void* item = find(page, nullptr, id, notepad, 1);
    if (item) slot<Move>(item, kSlotMove)(item, nullptr, kAway, at<float>(item, kY), at<float>(item, kWidth), at<float>(item, kHeight), 0);
  }
  void* images = &at<u8>(paper, kImages);
  slot<SetImage>(images, 0)(images, nullptr, 0, kFile, 0x9, 0x9, 0xfffffffe, 0, 0, 1, 1);
  at<std::uint32_t>(paper, kDisplay) = 2;  // as the OKA charts are drawn
  at<u8>(paper, kDrag) = 1;
  at<u8>(paper, kOnePicture) = 1;
  at<u8>(paper, kDragMoves) = 1;
  // At the screen's top left. Above the screen but for the tab.
  slot<Move>(paper, kSlotMove)(paper, nullptr, kLeft - at<float>(notepad, kX),
                              kScreenTop + kChartHeight - kTab - at<float>(notepad, kY), kChartWidth, kChartHeight, 0);
  return true;
}

void __fastcall notepad_hook(void* page, void*) {
  void* notepad = at<void*>(page, kPageNotepad);
  if (notepad && !g_failed) {
    g_failed = !dress(page, notepad);
    if (g_log && !g_told) {
      g_told = true;
      g_log->logf(g_failed ? "[hydrophones] no beat chart: the game's notepad is not as expected, so it stays hidden"
                           : "[hydrophones] the beat chart is in the notepad's place");
    }
  }
  if (g_failed) {
    if (notepad && at<int>(notepad, kShown) == 1) slot<Hide>(notepad, kSlotHide)(notepad, nullptr);
    return;
  }
  g_routine(page, nullptr);
  if (!notepad || at<int>(notepad, kShown) == 1) return;
  // Hidden while the player was dragging it: it would hold the mouse for good.
  void* held = at<void*>(g_input, kHeld);
  if (held && held == slot<Find>(page, kSlotFind)(page, nullptr, kPaper, notepad, 1)) g_release(g_input, nullptr);
}

}  // namespace

const char* start(Logger& log) {
  const std::string root = game_root() + "\\";
  const char* sheet = sheet_for(root);
  if (!sheet) return "it is made for the propeller sounds of OAE and GWX-KC, and this game has others";
  for (const Place& p : kPlaces)
    if (!readable(reinterpret_cast<void*>(p.at), p.n) || std::memcmp(reinterpret_cast<void*>(p.at), p.bytes, p.n) != 0)
      return "the game's code is not as expected";
  if (!put_picture(sheet, root + kFile)) return "its picture cannot be written to data/Menu/Gui";
  g_log = &log;
  if (!turn_call(kNotepadCall, kNotepadRoutine, reinterpret_cast<std::uintptr_t>(&notepad_hook))) return "the game's code cannot be changed";
  return nullptr;
}

void stop() { turn_call(kNotepadCall, reinterpret_cast<std::uintptr_t>(&notepad_hook), kNotepadRoutine); }

}  // namespace beat_chart
}  // namespace ape
