#include "ape_act/hydrophones.hpp"

#include <windows.h>

#include <cstdarg>
#include <cstdio>
#include <string>

#include "ape_act/beat_chart.hpp"
#include "ape_act/code_lock.hpp"
#include "ape_act/game_root.hpp"
#include "ape_act/high_tones.hpp"

extern "C" {
#include "ape_act/hydrophones/game.h"
#include "ape_act/hydrophones/host.h"
}

namespace {

// Set before the first hook goes in, and only read after.
ape::Logger* g_log = nullptr;
bool g_details = false;

void put(const char* fmt, std::va_list args) {
  char line[2048];
  std::vsnprintf(line, sizeof line, fmt, args);
  if (g_log) g_log->logf("[hydrophones] %s", line);
}

bool in_game_folder(const char* file) {
  const DWORD kind = GetFileAttributesA((ape::game_root() + "\\" + file).c_str());
  return kind != INVALID_FILE_ATTRIBUTES && !(kind & FILE_ATTRIBUTE_DIRECTORY);
}

}  // namespace

// What the shared files need from the module they are built into (host.h).
extern "C" {

void log_always(const char* fmt, ...) {
  std::va_list args;
  va_start(args, fmt);
  put(fmt, args);
  va_end(args);
}

void log_state(const char* fmt, ...) {
  std::va_list args;
  va_start(args, fmt);
  put(fmt, args);
  va_end(args);
}

void log_detail(const char* fmt, ...) {
  if (!g_details) return;
  std::va_list args;
  va_start(args, fmt);
  put(fmt, args);
  va_end(args);
}

int log_details(void) { return g_details; }

void lock_code(void) { ape::g_code_lock.lock(); }
void unlock_code(void) { ape::g_code_lock.unlock(); }

}  // extern "C"

namespace ape {
namespace hydrophones {

void start(Logger& log, const Settings& settings) {
  if (const char* why = rejected(settings)) {
    log.logf("[hydrophones] not started: settings rejected (%s)", why);
    return;
  }
  if (!settings.on) {
    log.logf("[hydrophones] off");
    return;
  }
  // The separate mod does the same work. It goes by the file, not by the loaded
  // module: that one may be loaded later. The second is its old name.
  for (const char* file : {"real-hydrophones.act", "oae-hydrophones.act"}) {
    if (!in_game_folder(file)) continue;
    log.logf("[hydrophones] not started: the separate Real Hydrophones mod (%s) is in the game folder",
             file);
    return;
  }
  g_log = &log;
  g_details = settings.log != 0;
  // The chart is the notepad in another dress, so with it the game goes on showing
  // and hiding its notepad. Its call is turned first: the notepad is never seen.
  const char* no_chart = settings.notepad == kChart ? beat_chart::start(log) : nullptr;
  const bool chart = settings.notepad == kChart && !no_chart;
  if (no_chart) log.logf("[hydrophones] no beat chart: %s", no_chart);
  if (const char* why = game_start(chart || settings.notepad == kNotepad)) {
    if (chart) beat_chart::stop();
    log.logf("[hydrophones] not started, nothing was changed: %s", why);
    return;
  }
  log.logf("[hydrophones] started: waits for the first mission. The game's notepad at the hydrophone: %s",
           chart ? "replaced by the beat chart" : settings.notepad == kNotepad ? "kept" : "hidden");
  if (const char* why = high_tones::start(log)) log.logf("[hydrophones] no real high tones: %s", why);
}

}  // namespace hydrophones
}  // namespace ape
