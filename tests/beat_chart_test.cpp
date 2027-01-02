// The beat chart on a stand-in for the game's page and notepad. Takes in the
// source itself, for what it keeps to itself.

#include "doctest.h"

#include "ape_act/beat_chart.cpp"

namespace bc = ape::beat_chart;

namespace {

struct Item { alignas(4) unsigned char b[0x130]; };
Item paper, text, pad;
alignas(4) unsigned char page[0x120];
void *item_slots[32], *image_slots[2], *page_slots[32];
alignas(4) unsigned char input[0xb00];
int images, routines, hides, releases;
std::string image_file;

void __fastcall move(void* p, void*, float x, float y, float w, float h, float speed) {
  CHECK(speed == 0);
  bc::at<float>(p, 0x78) = x; bc::at<float>(p, 0x7c) = y; bc::at<float>(p, 0x84) = w; bc::at<float>(p, 0x88) = h;
}
void __fastcall hide(void* p, void*) { hides++; bc::at<int>(p, 0x8c) = 0; }
void __fastcall set_image(void* p, void*, int index, const char* file, std::uint32_t, std::uint32_t, std::uint32_t,
                          float x, float y, float w, float h) {
  CHECK(p == paper.b + 0x28);
  CHECK(index == 0);
  CHECK((x == 0 && y == 0 && w == 1 && h == 1));
  images++; image_file = file;
}
void* __fastcall find(void* p, void*, std::uint32_t id, void* from, int quiet) {
  CHECK((p == page && from == pad.b && quiet == 1));
  return id == 0x330100ff ? paper.b : id == 0x33010012 ? text.b : nullptr;
}
void __fastcall release(void* p, void*) { CHECK(p == input); releases++; bc::at<void*>(p, 0xae4) = nullptr; }
void __fastcall routine(void* p, void*) { CHECK(p == page); routines++; }

void build(float pad_x) {
  std::memset(&paper, 0, sizeof paper); std::memset(&text, 0, sizeof text); std::memset(&pad, 0, sizeof pad);
  item_slots[0x38 / 4] = reinterpret_cast<void*>(&move);
  item_slots[0x60 / 4] = reinterpret_cast<void*>(&hide);
  image_slots[0] = reinterpret_cast<void*>(&set_image);
  page_slots[0x54 / 4] = reinterpret_cast<void*>(&find);
  for (Item* i : {&paper, &text, &pad}) bc::at<void*>(i->b, 0) = item_slots;
  bc::at<void*>(paper.b, 0x28) = image_slots;
  bc::at<void*>(page, 0) = page_slots;
  bc::at<void*>(page, 0x118) = pad.b;
  move(pad.b, nullptr, pad_x, 1030, 286, 286, 0);
  move(paper.b, nullptr, 15, -15, 256, 256, 0);
  move(text.b, nullptr, 117, -136, 115, 16, 0);
  bc::g_picture_vtable = reinterpret_cast<std::uintptr_t>(item_slots);
  bc::g_images_vtable = reinterpret_cast<std::uintptr_t>(image_slots);
  bc::g_routine = &routine;
  bc::g_input = input;
  bc::g_release = &release;
  std::memset(input, 0, sizeof input);
  bc::g_failed = false;
  images = routines = hides = releases = 0;
}

}  // namespace

TEST_CASE("the notepad becomes the chart once, before the game shows it") {
  build(1500);
  for (int frame = 0; frame < 3; ++frame) bc::notepad_hook(page, nullptr);
  CHECK(images == 1);
  CHECK(routines == 3);
  CHECK(image_file == "data/Menu/Gui/APE_BeatChart.tga");
  CHECK(bc::at<float>(paper.b, 0x84) == 420);
  CHECK(bc::at<float>(paper.b, 0x88) == 686);
  CHECK(1030 + bc::at<float>(paper.b, 0x7c) - 686 == 1080 - 28);  // only the tab is on the screen
  CHECK((paper.b[0x10c] == 1 && paper.b[0x10d] == 1 && paper.b[0x11c] == 1));
  CHECK(1500 + bc::at<float>(paper.b, 0x78) == 10);          // at the screen's left
  CHECK(bc::at<float>(text.b, 0x78) == 5000);                // the bearing and the type are
  build(1500);  // the game has built its menus anew
  bc::notepad_hook(page, nullptr);
  CHECK(images == 1);
}

TEST_CASE("the chart stays where the player drags it") {
  build(1500);
  bc::notepad_hook(page, nullptr);
  move(paper.b, nullptr, -300, 20, 420, 686, 0);
  bc::notepad_hook(page, nullptr);
  CHECK((bc::at<float>(paper.b, 0x78) == -300 && bc::at<float>(paper.b, 0x7c) == 20));
}

TEST_CASE("the mouse is taken from the chart when the station is left in mid-drag, and only then") {
  build(1500);
  bc::at<int>(pad.b, 0x8c) = 1;
  bc::at<void*>(input, 0xae4) = paper.b;
  bc::notepad_hook(page, nullptr);
  CHECK(releases == 0);
  bc::at<int>(pad.b, 0x8c) = 0;
  bc::notepad_hook(page, nullptr);
  bc::notepad_hook(page, nullptr);
  CHECK(releases == 1);
  bc::at<void*>(input, 0xae4) = text.b;  // another item holds it
  bc::notepad_hook(page, nullptr);
  CHECK(releases == 1);
}

TEST_CASE("wherever the notepad is, the chart stands at the left edge all the same") {
  build(600);
  bc::notepad_hook(page, nullptr);
  CHECK(600 + bc::at<float>(paper.b, 0x78) == 10);
}

TEST_CASE("a notepad of another kind is left alone and kept hidden") {
  build(1500);
  bc::g_picture_vtable = 1;
  bc::at<int>(pad.b, 0x8c) = 1;
  for (int frame = 0; frame < 3; ++frame) bc::notepad_hook(page, nullptr);
  CHECK(images == 0);
  CHECK(routines == 0);
  CHECK(hides == 1);
  CHECK(bc::at<float>(text.b, 0x78) == 117);
}

TEST_CASE("a game's recordings are known only when all of them are there, unchanged") {
  const ape::propeller_sounds::Recording want[2] = {{"ape_test_a.wav", 1, 0xaf63dc4c8601ec8cull},   // "a"
                                                    {"ape_test_b.wav", 0, 0xcbf29ce484222325ull}};  // empty
  const auto put = [](const char* file, const char* text) { std::FILE* f = std::fopen(file, "wb"); std::fputs(text, f); std::fclose(f); };
  put("ape_test_a.wav", "a");
  CHECK_FALSE(ape::propeller_sounds::has("", want));
  put("ape_test_b.wav", "");
  CHECK(ape::propeller_sounds::has("", want));
  put("ape_test_a.wav", "b");
  CHECK_FALSE(ape::propeller_sounds::has("", want));
  std::remove("ape_test_a.wav");
  std::remove("ape_test_b.wav");
}

TEST_CASE("without propeller recordings we know there is no chart and nothing is touched") {
  ape::Logger log("");
  CHECK(std::string(bc::start(log)).find("propeller sound") != std::string::npos);
}
