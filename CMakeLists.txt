cmake_minimum_required(VERSION 3.21)
project(ape LANGUAGES CXX C)

# --- Hard constraint: APE targets the 32-bit OAE sh3.exe. -----------------
# ape.act must be a PE32 (x86) module. Building x64 would produce a DLL the
# target process cannot load. Fail loudly at configure time rather than at
# runtime. Configure inside an x86 developer environment (vcvars32.bat) or
# select the x86 kit in the VS Code CMake Tools extension.
if(NOT CMAKE_SIZEOF_VOID_P EQUAL 4)
  message(FATAL_ERROR
    "APE must be built as 32-bit (x86). Detected a "
    "${CMAKE_SIZEOF_VOID_P}-byte pointer (x64). "
    "Configure from an x86 dev shell (vcvars32.bat) or pick the x86 kit.")
endif()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_C_STANDARD 17)
set(CMAKE_C_STANDARD_REQUIRED ON)

# --- Static C/C++ runtime (/MT, /MTd) --------------------------------------
# ape.act is loaded into sh3.exe on players' machines, so it must not depend on
# the Visual C++ Redistributable. Linked dynamically it needs MSVCP140.dll and
# VCRUNTIME140.dll (x86): if they're missing, LoadLibrary fails at game start,
# and if the process loads an msvcp140.dll older than 14.40, std::mutex
# (constexpr since VS 2022 17.10) crashes in _Mtx_lock on the logger's first
# write. Linking the runtime in leaves KERNEL32.dll as the only import. Every
# target gets it, so the static libraries and tests agree with ape.act.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

# --- Vendored dependencies ------------------------------------------------
# MinHook was dropped in the architecture pivot: APE runs alongside the game
# (ADR-0001). Of its two exceptions, torpedo faults only swaps class-table slots
# and call targets, and real hydrophones writes its few jumps itself, so no
# function-hooking library is linked.

# --- core: infra shared across every mod (logging today; AOB scanning and a
# generic config reader land here as more mods need them — see ticket 02,
# .scratch/umbrella-roadmap/). Header-only for now (src/core/log.hpp), so no
# library target — every target below gets `src` on its include path instead.

# --- depth_stress_core: the pure depth-stress code -------------------------
# The constants struct's layout and verdict, and the step function (PRD seam
# 1). No I/O, no Windows headers, no game memory: both ape.act and the test
# binary link it.
add_library(depth_stress_core STATIC
  src/mods/depth_stress/constants.cpp
  src/mods/depth_stress/extras.cpp
  src/mods/depth_stress/step.cpp
  src/mods/depth_stress/warning.cpp
)
target_include_directories(depth_stress_core PUBLIC src)

# --- torpedo_faults_core: the pure torpedo faults code ----------------------
# The rules, the rolls, the shot table, the text file and the trace's format.
# Pure like depth_stress_core.
add_library(torpedo_faults_core STATIC
  src/mods/torpedo_faults/chain_explosion.cpp
  src/mods/torpedo_faults/end_of_run.cpp
  src/mods/torpedo_faults/launch_faults/circular_run.cpp
  src/mods/torpedo_faults/launch_faults/dead_torpedo.cpp
  src/mods/torpedo_faults/launch_faults/erratic_run.cpp
  src/mods/torpedo_faults/launch_faults/homing_failure.cpp
  src/mods/torpedo_faults/launch_faults/launch_failure.cpp
  src/mods/torpedo_faults/launch_faults/movements.cpp
  src/mods/torpedo_faults/launch_faults/premature.cpp
  src/mods/torpedo_faults/launch_faults/program_failure.cpp
  src/mods/torpedo_faults/launch_faults/stops_early.cpp
  src/mods/torpedo_faults/launch_faults/surface_runner.cpp
  src/mods/torpedo_faults/launch_faults/too_deep.cpp
  src/mods/torpedo_faults/launch_faults/turns.cpp
  src/mods/torpedo_faults/loaded_torpedo.cpp
  src/mods/torpedo_faults/magnetic_pistol.cpp
  src/mods/torpedo_faults/rates.cpp
  src/mods/torpedo_faults/report.cpp
  src/mods/torpedo_faults/rules.cpp
  src/mods/torpedo_faults/self_check.cpp
  src/mods/torpedo_faults/settings.cpp
  src/mods/torpedo_faults/standing_errors.cpp
  src/mods/torpedo_faults/text_file.cpp
  src/mods/torpedo_faults/trace.cpp
  src/mods/torpedo_faults/wake.cpp
)
target_include_directories(torpedo_faults_core PUBLIC src)

# --- hydrophones_core: the pure real hydrophones code ------------------------
# How far the boat hears, the crew's range estimate, and the settings struct.
# The C files, their tests and the game side in src/ape_act/hydrophones/ are also
# what the separate Real Hydrophones mod is built from. They must stay the same in
# both places, so a copy that differs from its recorded hash stops the build.
set(HYDROPHONES_SHARED "${CMAKE_SOURCE_DIR}/src/mods/hydrophones/shared-files.txt")
file(STRINGS "${HYDROPHONES_SHARED}" HYDROPHONES_HASHES REGEX "^[0-9a-f]")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${HYDROPHONES_SHARED}")
foreach(line IN LISTS HYDROPHONES_HASHES)
  string(REGEX MATCH "^([0-9a-f]+)  (.+)$" _ "${line}")
  set(want "${CMAKE_MATCH_1}")
  set(shared_file "${CMAKE_MATCH_2}")
  set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${CMAKE_SOURCE_DIR}/${shared_file}")
  file(SHA256 "${CMAKE_SOURCE_DIR}/${shared_file}" have)
  if(NOT have STREQUAL want)
    message(FATAL_ERROR "${shared_file} differs from the copy in the separate Real Hydrophones mod "
                        "(src/mods/hydrophones/shared-files.txt).")
  endif()
endforeach()
add_library(hydrophones_core STATIC
  src/mods/hydrophones/estimate.c
  src/mods/hydrophones/hearing.c
  src/mods/hydrophones/settings.cpp
)
target_include_directories(hydrophones_core PUBLIC src src/mods/hydrophones)
target_compile_definitions(hydrophones_core PUBLIC _CRT_SECURE_NO_WARNINGS)

# --- ape.act: the injected module (PE32 DLL, `.act` extension) -----------
# DllMain verifies the feature flags and the depth-stress constants struct
# (ADR-0006) and starts a background thread, which starts each feature that is
# on. Depth stress reads game memory, steps and writes, without hooks; torpedo
# faults and real hydrophones hook the game (ADR-0001's exceptions).
add_library(ape_act SHARED
  src/ape_act/beat_chart.cpp
  src/ape_act/beat_chart.rc
  src/ape_act/high_tones.cpp
  src/ape_act/high_tones.rc
  src/ape_act/propeller_sounds.cpp
  src/ape_act/dllmain.cpp
  src/ape_act/code_scan.cpp
  src/ape_act/depth_stress_constants.cpp
  src/ape_act/feature_flags.cpp
  src/ape_act/game_memory.cpp
  src/ape_act/hydrophones.cpp
  src/ape_act/hydrophones/game.c
  src/ape_act/hydrophones_settings.cpp
  src/ape_act/torpedo_faults.cpp
  src/ape_act/torpedo_faults_settings.cpp
)
target_include_directories(ape_act PRIVATE src ${CMAKE_SOURCE_DIR})  # the second for the .rc files
set_source_files_properties(src/ape_act/beat_chart.rc PROPERTIES OBJECT_DEPENDS "${CMAKE_SOURCE_DIR}/data/charts/beat-chart.tga;${CMAKE_SOURCE_DIR}/data/charts/beat-chart-kc.tga")
set_source_files_properties(src/ape_act/high_tones.rc PROPERTIES OBJECT_DEPENDS
  "${CMAKE_SOURCE_DIR}/data/sounds/high-tones-4.raw;${CMAKE_SOURCE_DIR}/data/sounds/high-tones-5.raw;${CMAKE_SOURCE_DIR}/data/sounds/high-tones-kc-4.raw;${CMAKE_SOURCE_DIR}/data/sounds/high-tones-kc-5.raw")
target_link_libraries(ape_act PRIVATE depth_stress_core hydrophones_core torpedo_faults_core)

# The Fault Trace names the release. The patcher's source is the one place that has it.
set(APE_VERSION_SOURCE "${CMAKE_SOURCE_DIR}/src/patcher_gui/Version.cs")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${APE_VERSION_SOURCE}")
file(STRINGS "${APE_VERSION_SOURCE}" APE_VERSION REGEX "Current = \"[^\"]+\"")
string(REGEX REPLACE ".*\"([^\"]+)\".*" "\\1" APE_VERSION "${APE_VERSION}")
target_compile_definitions(ape_act PRIVATE "APE_VERSION=\"${APE_VERSION}\"")

# The Release ape.act is the patcher's template (ADR-0006), so a Release build
# records its marked structs' file offsets in the manifest. A Debug build
# lays the file out differently and leaves the manifest alone.
if(CMAKE_BUILD_TYPE STREQUAL "Release")
  find_package(Python3 COMPONENTS Interpreter)
  if(Python3_FOUND)
    add_custom_command(TARGET ape_act POST_BUILD
      COMMAND Python3::Interpreter
              "${CMAKE_SOURCE_DIR}/tools/re-static/gen_manifest.py"
              --ape-act "$<TARGET_FILE:ape_act>"
      COMMENT "Recording ape.act's struct offsets in the manifest"
      VERBATIM)
  else()
    message(WARNING "No Python 3: the manifest's ape.act offsets won't be "
                    "updated by this build; run tools/re-static/gen_manifest.py")
  endif()
endif()
set_target_properties(ape_act PROPERTIES
  PREFIX ""            # no "lib" prefix
  OUTPUT_NAME "ape"
  SUFFIX ".act"        # sh3.exe loads every *.act in its folder
)

# --- Tests ----------------------------------------------------------------
# Seam 1: the pure code, under vendored doctest.
enable_testing()
add_executable(ape_tests
  src/ape_act/propeller_sounds.cpp
  tests/beat_chart_test.cpp
  tests/high_tones_test.cpp
  src/ape_act/high_tones.rc  # the tracks, for their lengths
  tests/depth_stress_test.cpp
  tests/feature_flags_test.cpp
  tests/flooding_warning_test.cpp
  tests/hydrophones_settings_test.cpp
  tests/torpedo_faults_test.cpp
)
target_link_libraries(ape_tests PRIVATE depth_stress_core hydrophones_core torpedo_faults_core)
target_include_directories(ape_tests PRIVATE third_party/doctest ${CMAKE_SOURCE_DIR})
add_test(NAME ape_tests COMMAND ape_tests)

# Real hydrophones' own tests: C programs, which the separate mod runs as well.
set(HYDROPHONES_TESTS "${CMAKE_BINARY_DIR}/hydrophones")
function(hydrophones_test name)
  add_executable(${name} ${ARGN})
  target_include_directories(${name} PRIVATE tests/hydrophones src/mods/hydrophones src/ape_act/hydrophones)
  target_compile_definitions(${name} PRIVATE _CRT_SECURE_NO_WARNINGS)
  target_compile_options(${name} PRIVATE /utf-8)
  add_test(NAME ${name} COMMAND ${name} WORKING_DIRECTORY "${HYDROPHONES_TESTS}")
  set_target_properties(${name} PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${HYDROPHONES_TESTS}")
endfunction()
set(HEARING src/mods/hydrophones/hearing.c)
set(ESTIMATE src/mods/hydrophones/estimate.c)
hydrophones_test(hydrophones_hearing tests/hydrophones/hearing_test.c ${HEARING})
hydrophones_test(hydrophones_estimate tests/hydrophones/estimate_test.c ${ESTIMATE})
# The KDB's three times: as it is, and with other figures for the GHG, which the KDB has to follow.
hydrophones_test(hydrophones_kdb tests/hydrophones/kdb_test.c ${HEARING})
hydrophones_test(hydrophones_kdb_near tests/hydrophones/kdb_test.c ${HEARING})
target_compile_definitions(hydrophones_kdb_near PRIVATE RANGE_GHG=15000.0f WIDTH_GHG=8.0f DEAF_GHG=30.0f)
hydrophones_test(hydrophones_kdb_far tests/hydrophones/kdb_test.c ${HEARING})
target_compile_definitions(hydrophones_kdb_far PRIVATE RANGE_GHG=24000.0f WIDTH_GHG=2.0f DEAF_GHG=12.0f)
# These two take in game.c as source.
hydrophones_test(hydrophones_water tests/hydrophones/nsap_test.c tests/hydrophones/test_host.c ${HEARING} ${ESTIMATE})
hydrophones_test(hydrophones_game tests/hydrophones/game_room.c tests/hydrophones/game_test.c tests/hydrophones/test_host.c ${HEARING} ${ESTIMATE})
# It puts a stand-in for the game at the game's own addresses, so it must be loaded where the game would be.
# The debug runtime would leave no room there.
set_target_properties(hydrophones_game PROPERTIES MSVC_RUNTIME_LIBRARY "MultiThreaded")
target_link_options(hydrophones_game PRIVATE /BASE:0x400000 /DYNAMICBASE:NO /FIXED /INCREMENTAL:NO /OPT:REF)
# Stand-ins for the Night Surface Attack Project, whole and lacking a value, and for Uboot Hydrophones.
foreach(stand_in whole/sh5 lacking/sh5 other/UbootHydro)
  string(REPLACE "/" "_" target "stand_in_${stand_in}")
  get_filename_component(folder ${stand_in} DIRECTORY)
  get_filename_component(file ${stand_in} NAME)
  add_library(${target} SHARED tests/hydrophones/fake_nsap.c)
  set_target_properties(${target} PROPERTIES PREFIX "" SUFFIX ".act" OUTPUT_NAME ${file}
    RUNTIME_OUTPUT_DIRECTORY "${HYDROPHONES_TESTS}/build/${folder}"
    ARCHIVE_OUTPUT_DIRECTORY "${HYDROPHONES_TESTS}/build/${folder}")
endforeach()
target_compile_definitions(stand_in_lacking_sh5 PRIVATE LACKING)
