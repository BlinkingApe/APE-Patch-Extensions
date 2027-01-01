// ape.act entry point: the loader (PRD Modules).
//
// DllMain copies the marked structs (the feature flags, the depth-stress
// constants and real hydrophones' settings) out of ape.act's own .data and checks
// their markers and versions (ADR-0006), a plain memory compare. It then starts one background thread and
// returns. Nothing else happens under the loader lock: no file I/O, no
// scanning, no game memory, no hooks.
//
// The thread opens the log and starts each feature that is on:
//   - real hydrophones first: hydrophones::start() turns one call of the game and
//     returns. The other hooks go in at the first mission, on the game's thread;
//   - torpedo faults on a second thread, torpedo_faults::run(). These two are the
//     features that hook the game (ADR-0001's exceptions);
//   - depth stress on this one. On a matching marker it logs the constants,
//     resolves the game-memory anchors and runs the poll loop at about 10 Hz:
//     read a sample, step, write. On a mismatch it logs the reason and returns
//     without ever entering the loop (fail inert).
// A feature that refuses to start only ends its own work, so the others run on.

#include <windows.h>

#include <atomic>
#include <string>

#include "ape_act/depth_stress_constants.hpp"
#include "ape_act/feature_flags.hpp"
#include "ape_act/game_memory.hpp"
#include "ape_act/game_root.hpp"
#include "ape_act/hydrophones.hpp"
#include "ape_act/hydrophones_settings.hpp"
#include "ape_act/torpedo_faults.hpp"
#include "core/log.hpp"
#include "mods/depth_stress/constants.hpp"
#include "mods/depth_stress/extras.hpp"
#include "mods/depth_stress/step.hpp"
#include "mods/depth_stress/warning.hpp"

namespace ds = ape::depth_stress;

namespace {

constexpr DWORD kPollMs = 100;  // ~10 Hz; arithmetic runs on game time, not this

// A skip whose reason hasn't changed is logged again at most this often, and
// no skip at all more often than kSkipGapMs (reasons can alternate, e.g. while
// a mission loads).
constexpr DWORD kSkipRepeatMs = 30000;
constexpr DWORD kSkipGapMs = 1000;

std::atomic<bool> g_stop{false};

// Set once in DllMain, before the thread exists, and only read after.
ape::FeatureFlags g_features{};
const char* g_features_rejected = "not loaded";
ape::hydrophones::Settings g_hydrophones{};
ds::Constants g_loaded{};
ds::Extras g_loaded_extras{};  // the game reads the warning from here
ds::Verdict g_verdict{false, "not loaded"};

void log_constants(ape::Logger& log, const ds::Constants& c) {
  log.logf("[depth-stress] marker ok: %.8s v%u", c.magic,
           static_cast<unsigned>(c.version));
  log.logf("[depth-stress] tier-2 depth %.1f m (tier 1 from %.1f m)",
           c.tier2_depth_m, ds::kTier1DepthM);
  for (int t = 0; t < 2; ++t) {
    const ds::TierConstants& k = c.tier[t];
    log.logf("[depth-stress] tier %d: seep %.6g /s, hull x%.4g", t + 1,
             k.seep_per_s, k.hull_mult);
  }
  log.logf("[depth-stress] motor flooding: threshold %.4g, damage %.6g /s "
           "(any depth)",
           c.flood_threshold, c.motor_damage_per_s);
  log.logf("[depth-stress] ceilings (fixed): seep %.2f, motor %.2f",
           ds::kSeepCeiling, ds::kMotorCeiling);
}

// Logs a skipped poll's reason: at once when it differs from the last one
// logged, otherwise at most every kSkipRepeatMs with a count of the polls in
// between. Reasons are static strings, so a pointer compare is enough.
class SkipLog {
 public:
  explicit SkipLog(ape::Logger& log) : log_(log) {}

  void skipped(const char* why) {
    const DWORD now = GetTickCount();
    const DWORD since = now - logged_at_;
    if (since < kSkipGapMs || (why == last_ && since < kSkipRepeatMs)) {
      ++repeats_;
      return;
    }
    if (why == last_)
      log_.logf("[depth-stress] skip: %s (x%lu since last logged)", why,
                static_cast<unsigned long>(repeats_ + 1));
    else
      log_.logf("[depth-stress] skip: %s", why);
    last_ = why;
    logged_at_ = now;
    repeats_ = 0;
  }

  // A poll that ran: the next skip is news whatever its reason.
  void ran() { last_ = nullptr; }

 private:
  ape::Logger& log_;
  const char* last_ = nullptr;
  DWORD logged_at_ = 0;
  unsigned long repeats_ = 0;
};

void log_writes(ape::Logger& log, const ds::Constants& c, const ds::Sample& s,
                const ds::StepResult& r, bool ok) {
  for (const ds::Write& w : r.writes) {
    if (w.target == ds::Write::Target::Flood) {
      log.logf("[depth-stress] seep%s: D %.2f m, tier %d, dt %ld s, flood "
               "%.4f -> %.4f",
               ok ? "" : " FAILED", s.depth_m, static_cast<int>(r.diag.tier),
               static_cast<long>(r.diag.dt_s), w.old_value, w.value);
      continue;
    }
    if (w.target == ds::Write::Target::PortEngine ||
        w.target == ds::Write::Target::StarboardEngine) {
      // The flood logged is the one read this poll, the trigger.
      log.logf("[depth-stress] motor%s: D %.2f m, dt %ld s, flood %.4f >= "
               "threshold %.4f, telegraph %.4f, %s engine %.4f -> %.4f",
               ok ? "" : " FAILED", s.depth_m, static_cast<long>(r.diag.dt_s),
               s.seep_flood, c.flood_threshold, s.telegraph,
               w.target == ds::Write::Target::PortEngine ? "port" : "starboard",
               w.old_value, w.value);
      continue;
    }
    log.logf("[depth-stress] write%s: D %.2f m, tier %d, onset %.2f m, dt %ld s, "
             "N %.4f, X %.4f, hull %.4f -> %.4f (max %.1f)",
             ok ? "" : " FAILED", s.depth_m, static_cast<int>(r.diag.tier),
             r.diag.onset_m, static_cast<long>(r.diag.dt_s), r.diag.drop,
             r.diag.exempt, w.old_value, w.value, s.max_hull);
  }
}

// The motor-room flooding warning (ticket 35): runs the pure decision each poll
// and does what it says to game memory. Everything it writes is put back: the
// string pointer is restored when the game has spoken, at the timeout, and
// when the loop ends.
class FloodingWarning {
 public:
  FloodingWarning(ape::Logger& log, const ape::game::Anchors& anchors,
                  const ds::Constants& c)
      : log_(log), anchors_(anchors), c_(c) {}

  // `sample` is the poll's sample when it passed every gate, else null.
  void poll(const ds::Sample* sample) {
    ape::game::WarningTargets t;
    const char* why = nullptr;
    const bool ready = ape::game::read_warning_targets(anchors_, t, &why);

    ds::WarningInput in;
    in.now_ms = GetTickCount();
    in.sample = ready ? sample : nullptr;
    if (st_.swapped && ready) {
      bool set = false;
      in.latch_set = ape::game::read_latch(
                         ape::game::warning_latch_address(t, st_.band), set) &&
                     set;
    }

    const ds::WarningDecision d = ds::decide_warning(c_, st_, in);
    switch (d.action) {
      case ds::WarningAction::None:
        break;
      case ds::WarningAction::Swap: {
        const std::uint32_t slot = ape::game::warning_string_slot(t, d.band);
        const std::uint32_t latch = ape::game::warning_latch_address(t, d.band);
        if (!slot || !latch ||
            !ape::game::swap_in_warning(slot, latch, text_address(), saved_)) {
          st_.swapped = false;  // nothing was left behind; the crossing is spent
          log_.logf("[flooding-warning] swap FAILED for band %d: nothing changed",
                    d.band);
          break;
        }
        slot_ = slot;
        log_.logf("[flooding-warning] swapped band %d: flood %.4f, telegraph %.4f",
                  d.band, in.sample ? in.sample->seep_flood : 0.0f,
                  in.sample ? in.sample->telegraph : 0.0f);
        break;
      }
      case ds::WarningAction::Restore:
        restore("spoken", in.now_ms - st_.swapped_at_ms);
        break;
      case ds::WarningAction::GiveUp:
        restore("TIMED OUT, crossing spent", in.now_ms - st_.swapped_at_ms);
        break;
    }
  }

  // The loop is ending: never leave APE's pointer in the game's table.
  void shutdown() {
    if (!st_.swapped) return;
    st_.swapped = false;
    restore("loop ended", GetTickCount() - st_.swapped_at_ms);
  }

 private:
  static std::uint32_t text_address() {
    return static_cast<std::uint32_t>(
        reinterpret_cast<std::uintptr_t>(ds::warning_text(g_loaded_extras)));
  }

  void restore(const char* how, DWORD waited_ms) {
    bool restored = false;
    const bool ok =
        ape::game::restore_warning(slot_, text_address(), saved_, restored);
    log_.logf("[flooding-warning] %s after %lu ms, string %s", how,
              static_cast<unsigned long>(waited_ms),
              !ok ? "RESTORE FAILED" : restored ? "restored" : "already changed, left");
  }

  ape::Logger& log_;
  const ape::game::Anchors& anchors_;
  const ds::Constants& c_;
  ds::WarningState st_{};
  std::uint32_t slot_ = 0;
  std::uint32_t saved_ = 0;
};

void run_depth_stress(ape::Logger& log) {
  if (!g_verdict.ok) {
    log.logf("[depth-stress] constants rejected (%s): loop not started",
             g_verdict.reason);
    return;
  }
  log_constants(log, g_loaded);
  log.logf("[depth-stress] loop started, polling every %lu ms",
           static_cast<unsigned long>(kPollMs));

  // Scanned once, off the loader lock. An anchor that doesn't resolve leaves
  // every poll skipped with that reason: nothing is ever guessed.
  const ape::game::Anchors anchors = ape::game::resolve_anchors();
  if (anchors.failed)
    log.logf("[depth-stress] anchor '%s' unresolved (%s): every poll will skip",
             anchors.failed, anchors.why);
  else
    log.logf("[depth-stress] anchors: boat root 0x%08lX, depth root 0x%08lX, "
             "clock 0x%08lX, engine root 0x%08lX (+0x%lX), zone head 0x%08lX, "
             "zone table 0x%08lX, telegraph 0x%08lX",
             static_cast<unsigned long>(anchors.boat_root),
             static_cast<unsigned long>(anchors.depth_root),
             static_cast<unsigned long>(anchors.clock),
             static_cast<unsigned long>(anchors.engine_root),
             static_cast<unsigned long>(anchors.engine_block_off),
             static_cast<unsigned long>(anchors.zone_head),
             static_cast<unsigned long>(anchors.zone_table),
             static_cast<unsigned long>(anchors.telegraph));
  if (!anchors.failed && anchors.telegraph_why)
    log.logf("[depth-stress] anchor 'telegraph' unresolved (%s): no motor "
             "damage, the other effects run",
             anchors.telegraph_why);

  if (!anchors.failed && anchors.warning_why)
    log.logf("[depth-stress] anchors for the flooding warning unresolved (%s): "
             "no warning, the other effects run",
             anchors.warning_why);

  SkipLog skips(log);
  FloodingWarning warning(log, anchors, g_loaded);
  ds::StepState state{};
  std::uint32_t last_boat = 0;
  const char* last_seep_why = nullptr;
  const char* last_telegraph_why = nullptr;
  while (!g_stop.load()) {
    ds::Sample sample{};
    ape::game::Targets targets;
    const char* why = nullptr;
    const bool have = ape::game::read_sample(anchors, sample, targets, &why);
    const ds::StepResult r =
        ds::step(g_loaded, state, have ? &sample : nullptr);

    bool ok = true;
    for (const ds::Write& w : r.writes) {
      switch (w.target) {
        case ds::Write::Target::Hull:
          ok = ape::game::write_hull(targets.boat, w.value) && ok;
          break;
        case ds::Write::Target::PortEngine:
          ok = ape::game::write_engine(targets.engine_port, w.value) && ok;
          break;
        case ds::Write::Target::StarboardEngine:
          ok = ape::game::write_engine(targets.engine_stbd, w.value) && ok;
          break;
        case ds::Write::Target::Flood:
          ok = ape::game::write_flood(targets.seep_flood, w.value) && ok;
          break;
      }
    }
    if (!r.writes.empty()) log_writes(log, g_loaded, sample, r, ok);
    // The step's baseline assumed its write landed; if it didn't, start over
    // rather than measure the next drop from a hull the game never held.
    if (!ok) state = ds::StepState{};

    // A new boat (a mission start or a save-load) is logged once.
    if (r.baselined && sample.boat != last_boat) {
      log.logf("[depth-stress] baseline: boat 0x%08lX, hull %.2f / %.2f, "
               "clock %ld s, CD %.2f, CS %.4f",
               static_cast<unsigned long>(sample.boat), sample.hull,
               sample.max_hull, static_cast<long>(sample.clock_s),
               sample.crush_field, sample.crush_speed);
      last_boat = sample.boat;
    }

    // No seep compartment is logged when the reason changes, not every poll.
    if (have) {
      const char* seep_why = ape::game::seep_unavailable();
      if (seep_why != last_seep_why) {
        if (seep_why)
          log.logf("[depth-stress] no seepage: %s", seep_why);
        else
          log.logf("[depth-stress] seep compartment found");
        last_seep_why = seep_why;
      }
      // Likewise no telegraph value: no motor damage while it lasts.
      const char* telegraph_why = ape::game::telegraph_unavailable();
      if (telegraph_why != last_telegraph_why) {
        if (telegraph_why)
          log.logf("[depth-stress] no motor damage: %s", telegraph_why);
        else
          log.logf("[depth-stress] telegraph readable");
        last_telegraph_why = telegraph_why;
      }
    }

    // The warning acts on a sample that passed every gate, and runs even with
    // none so that a swap in flight is always restored.
    warning.poll(have && !ds::implausible(sample) ? &sample : nullptr);

    if (!have)
      skips.skipped(why);
    else if (r.skipped)
      skips.skipped(r.skipped);
    else
      skips.ran();
    Sleep(kPollMs);
  }
  warning.shutdown();
}

DWORD WINAPI torpedo_faults_thread(LPVOID log) {
  ape::torpedo_faults::run(*static_cast<ape::Logger*>(log));
  return 0;
}

DWORD WINAPI features_thread(LPVOID module) {
  // Hold ape.act in memory for the life of the process, so the code its
  // threads run can never be unmapped under them (DllMain doesn't wait for them).
  HMODULE pinned = nullptr;
  GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
                         GET_MODULE_HANDLE_EX_FLAG_PIN,
                     reinterpret_cast<LPCWSTR>(module), &pinned);

  // Never deleted: the features share it, and any may outlive the others.
  ape::Logger& log = *new ape::Logger(ape::game_root() + "\\ape_act.log");
  if (g_features_rejected) {
    log.logf("[features] flags rejected (%s): no feature started",
             g_features_rejected);
    return 0;
  }

  // Before torpedo faults, whose thread changes the game's code as well.
  ape::hydrophones::start(log, g_hydrophones);

  if (g_features.torpedo_faults) {
    const HANDLE thread =
        CreateThread(nullptr, 0, torpedo_faults_thread, &log, 0, nullptr);
    if (thread)
      CloseHandle(thread);
    else
      log.logf("[torpedo-faults] not started: no thread (error %lu)",
               static_cast<unsigned long>(GetLastError()));
  }
  if (g_features.depth_stress)
    run_depth_stress(log);
  else
    log.logf("[depth-stress] off");
  return 0;
}

}  // namespace

BOOL APIENTRY DllMain(HMODULE module, DWORD reason, LPVOID /*reserved*/) {
  switch (reason) {
    case DLL_PROCESS_ATTACH: {
      g_features = ape::read_deployed_feature_flags();
      g_features_rejected = ape::rejected(g_features);
      g_hydrophones = ape::hydrophones::read_deployed_settings();
      g_loaded = ds::read_deployed_constants();
      g_loaded_extras = ds::read_deployed_extras();
      g_verdict = ds::verify(g_loaded);
      const HANDLE thread =
          CreateThread(nullptr, 0, features_thread, module, 0, nullptr);
      if (thread) CloseHandle(thread);
      break;
    }
    case DLL_PROCESS_DETACH:
      // Never wait here: waiting on a thread under the loader lock can
      // deadlock. The thread pinned the module, so it's safe to leave it.
      g_stop.store(true);
      break;
    default:
      break;
  }
  return TRUE;
}
