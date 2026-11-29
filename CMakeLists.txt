# Hydra — Windows-only C++ build. Produces:
#   * Hydra.exe                       — the GUI
#   * hydra_batch / hydra_fillcompare — the command line tools
#   * hydra_tests                     — the doctest harness
#   * hydra_uitest                    — the headless GUI test runner
#   * hydra_bench / hydra_replay      — developer tools (build_cpp.ps1 builds them)
#   * a zip release via CPack (build_cpp.ps1 -Package)
#
# Third-party code is vendored under third_party/ and built here, so there is
# nothing to install but a compiler + CMake. THIRD_PARTY_NOTICES.txt lists
# every library that ships, with its licence, and RapidCheck. doctest and
# RapidCheck are vendored for the tests only.
#
# Configure/build (CMake and MSVC come from Visual Studio; see build_cpp.ps1):
#   cmake --preset default
#   cmake --build --preset default

cmake_minimum_required(VERSION 3.21)
# The single source of the version: the installer and the HTTP User-Agent
# (via src/core/version.h) both take it from here.
project(Hydra VERSION 3.4.0 LANGUAGES C CXX RC)
# The single source of the name the app shows (the window title, the Start
# Menu shortcut, the installer) and of its taskbar identity (AppUserModelID).
# The identity keeps its old value so existing taskbar pins still group with
# the running window. src/core/version.h and installer/build_installer.ps1
# both take them from these two lines.
set(HYDRA_APP_NAME "Hydra Deluxe")
set(HYDRA_APP_USER_MODEL_ID "Hydra.Hydra")

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_C_STANDARD 11)

if(NOT MSVC)
    message(FATAL_ERROR "Hydra's C++ port is Windows/MSVC only.")
endif()

# Parallel compilation within each target.
add_compile_options(/MP)

# Release builds: link-time optimization in the installer's build where the
# toolchain supports it, and a symbol file (.pdb) beside each exe for
# profiling and crash dumps. The install() rules below name no .pdb, so none
# ships; the installer checks that. docs/development.md says why the riskier
# speed flags stay out, and why the everyday build leaves link-time
# optimization off.
option(HYDRA_LTCG "Link-time optimization for Release (the ship preset turns it on)" OFF)
if(HYDRA_LTCG)
    include(CheckIPOSupported)
    check_ipo_supported(RESULT HYDRA_IPO_SUPPORTED OUTPUT HYDRA_IPO_OUTPUT LANGUAGES C CXX)
endif()
if(HYDRA_LTCG AND HYDRA_IPO_SUPPORTED)
    message(STATUS "Link-time optimization (IPO): supported, on for Release")
    set(CMAKE_INTERPROCEDURAL_OPTIMIZATION_RELEASE ON)
    # Plain /LTCG, never the incremental kind. The Visual Studio generator only
    # sets WholeProgramOptimization, and MSBuild turns that into
    # /LTCG:incremental, whose cache files (.iobj, .ipdb) went stale and broke
    # links or tests (CMake issue 20484; docs/development.md).
    add_link_options($<$<CONFIG:Release>:/LTCG>)
elseif(HYDRA_LTCG)
    message(STATUS "Link-time optimization (IPO): not supported, off: ${HYDRA_IPO_OUTPUT}")
else()
    message(STATUS "Link-time optimization (IPO): off (HYDRA_LTCG is OFF; the ship preset turns it on)")
endif()
# HYDRA_EMBEDDED_DEBUG keeps each object's debug info inside the .obj (/Z7)
# instead of one shared compile-time .pdb (/Zi). A compiler cache such as
# sccache can only store an object that carries its own debug info; the
# coverage-ninja preset turns it on. The linker still writes the exe's .pdb
# either way, so /PDBALTPATH below is unchanged.
option(HYDRA_EMBEDDED_DEBUG "Debug info inside each object (/Z7) for a compiler cache (the coverage-ninja preset turns it on)" OFF)
if(HYDRA_EMBEDDED_DEBUG)
    set(HYDRA_DEBUG_INFO_FLAG /Z7)
else()
    set(HYDRA_DEBUG_INFO_FLAG /Zi)
endif()
add_compile_options($<$<AND:$<CONFIG:Release>,$<COMPILE_LANGUAGE:C,CXX>>:${HYDRA_DEBUG_INFO_FLAG}>)
# /DEBUG turns off /OPT:REF and /OPT:ICF unless they are named, so they are
# named to keep the exes as lean as before. /PDBALTPATH stores only the .pdb's
# file name in the exe, not the build folder's path, which the installer's
# "no repo path" check would refuse. A debugger, the AddressSanitizer
# symbolizer and the coverage tool all look for that name beside the exe.
# The name is written out, not given as the linker's %_PDB%, because the
# Visual Studio generator doubles each % twice (CMake issue 15865), and the
# exes then stored "%%%Hydra.pdb%%%". tests/test_build_flags.cpp checks it.
add_link_options($<$<CONFIG:Release>:/DEBUG>
                 $<$<CONFIG:Release>:/OPT:REF>
                 $<$<CONFIG:Release>:/OPT:ICF>
                 "$<$<CONFIG:Release>:/PDBALTPATH:$<TARGET_PDB_FILE_NAME:$<TARGET_PROPERTY:NAME>>>")

# The coverage build: a test-only build that maps which lines of src\ the
# tests reach, in build-coverage\ via the coverage preset. It never ships.
# Microsoft.CodeCoverage.Console can only instrument a native exe linked with
# /PROFILE. The CI coverage job and "The coverage report" in
# docs/development.md own the rest.
option(HYDRA_COVERAGE "Code coverage test build (the coverage preset turns it on; never ships)" OFF)
if(HYDRA_COVERAGE)
    message(STATUS "Code coverage: on (every exe links with /PROFILE)")
    add_link_options(/PROFILE)
endif()

# The AddressSanitizer build: a test-only build that catches memory bugs (an
# overrun, a use after free) where they happen, in build-asan\ via the asan
# preset. It never ships. Every target is compiled with it, third-party code
# too, because a process that is only partly sanitized misses errors
# (Microsoft's asan-known-issues page). Incremental linking and /RTC are
# unsupported beside it. mimalloc's heap redirect would hide the heap from it,
# so this build runs on the Windows heap (HYDRA_MIMALLOC below).
option(HYDRA_ASAN "AddressSanitizer test build (the asan preset turns it on; never ships)" OFF)
# mimalloc for every exe (D88, hydra_use_mimalloc at the bottom of this file).
# Only the AddressSanitizer build turns it off.
option(HYDRA_MIMALLOC "Run every exe on mimalloc (D88)" ON)
if(HYDRA_ASAN)
    if(HYDRA_MIMALLOC)
        message(STATUS "AddressSanitizer: on, so mimalloc is off for this build")
        set(HYDRA_MIMALLOC OFF)
    else()
        message(STATUS "AddressSanitizer: on")
    endif()
    add_compile_options($<$<COMPILE_LANGUAGE:C,CXX>:/fsanitize=address>)
    add_link_options(/INCREMENTAL:NO)
    foreach(lang C CXX)
        string(REPLACE "/RTC1" "" CMAKE_${lang}_FLAGS_DEBUG "${CMAKE_${lang}_FLAGS_DEBUG}")
    endforeach()
endif()

# The fuzz build: libFuzzer targets that feed random bytes to the file parsers
# (tests/fuzz/), in build-fuzz\ via the fuzz preset. It never ships. It sits on
# the AddressSanitizer build above, which reports the memory errors the fuzzer
# provokes. Every target is compiled for the fuzzer too, not just the harness
# files, because libFuzzer steers by coverage counters that only instrumented
# code has, and the parsers and decoders live in the libraries. The targets
# themselves are near the end of this file (hydra_fuzz).
option(HYDRA_FUZZ "libFuzzer targets for the file parsers (the fuzz preset turns it on; never ships)" OFF)
if(HYDRA_FUZZ)
    if(NOT HYDRA_ASAN)
        message(FATAL_ERROR "HYDRA_FUZZ needs HYDRA_ASAN=ON: the fuzzer finds memory "
                            "errors through AddressSanitizer. Use the fuzz preset, "
                            "which turns both on.")
    endif()
    message(STATUS "libFuzzer: on, every target instrumented for it")
    add_compile_options($<$<COMPILE_LANGUAGE:C,CXX>:/fsanitize=fuzzer>)
endif()

# __FILE__ names the source relative to the repo, not by its absolute path.
# Opus's safety checks (OPUS_HARDENING) store __FILE__ for their error message,
# which would put the builder's folder path into the shipped Hydra.exe.
# /d1trimfile strips the prefix (MSVC 16.4+); the checks themselves stay on.
# Spelled with "-": sccache reads an unknown "/" option as a second input file
# and refuses to cache the compile (mozilla/sccache#1899). cl.exe reads both.
file(TO_NATIVE_PATH "${CMAKE_SOURCE_DIR}/" HYDRA_SOURCE_PREFIX)
add_compile_options($<$<COMPILE_LANGUAGE:C,CXX>:-d1trimfile:${HYDRA_SOURCE_PREFIX}>)

# Strict flags for our own code, applied via this interface target; third-party
# gets relaxed warnings so a vendor update never turns into a wall of warnings.
# /utf-8: our sources are UTF-8, and several hold non-ASCII text in string
# literals (em dashes, arrows). Without it MSVC reads them in the system code
# page, which works on an English Windows only by luck. C++ only, so the
# resource compiler never sees it.
# /WX: our code builds with zero warnings, so any new one fails the build
# instead of scrolling past. Third-party targets don't link this.
add_library(hydra_warnings INTERFACE)
target_compile_options(hydra_warnings INTERFACE
    /W4 /WX /EHsc $<$<COMPILE_LANGUAGE:CXX>:/utf-8>)

# ---- third_party: Dear ImGui (core + Win32/DX11 backends) ----------------
add_library(imgui STATIC
    third_party/imgui/imgui.cpp
    third_party/imgui/imgui_draw.cpp
    third_party/imgui/imgui_tables.cpp
    third_party/imgui/imgui_widgets.cpp
    third_party/imgui/backends/imgui_impl_win32.cpp
    third_party/imgui/backends/imgui_impl_dx11.cpp
)
target_include_directories(imgui PUBLIC
    third_party/imgui
    third_party/imgui/backends
    third_party  # imconfig.h includes "imgui_test_engine/imgui_te_imconfig.h"
)
target_compile_options(imgui PRIVATE /W1 /EHsc)

# ---- third_party: Dear ImGui Test Engine ---------------------------------
# Drives the real GUI by widget label for the hydra_uitest runner and the
# `Hydra.exe --uitest` attached mode (docs/agents/ui-testing.md). imconfig.h
# turns its hooks on for every ImGui build, so this links wherever imgui does.
add_library(imgui_test_engine STATIC
    third_party/imgui_test_engine/imgui_capture_tool.cpp
    third_party/imgui_test_engine/imgui_te_context.cpp
    third_party/imgui_test_engine/imgui_te_coroutine.cpp
    third_party/imgui_test_engine/imgui_te_engine.cpp
    third_party/imgui_test_engine/imgui_te_exporters.cpp
    third_party/imgui_test_engine/imgui_te_perftool.cpp
    third_party/imgui_test_engine/imgui_te_ui.cpp
    third_party/imgui_test_engine/imgui_te_utils.cpp
)
target_include_directories(imgui_test_engine PUBLIC third_party/imgui_test_engine)
target_link_libraries(imgui_test_engine PUBLIC imgui)
target_compile_options(imgui_test_engine PRIVATE /W1 /EHsc)

# ---- third_party: SQLite3 amalgamation -----------------------------------
add_library(sqlite3 STATIC third_party/sqlite/sqlite3.c)
target_include_directories(sqlite3 PUBLIC third_party/sqlite)
target_compile_options(sqlite3 PRIVATE /W1)
# Two options from SQLite's compile-time list that trim its own CPU: no
# memory-use counters (Hydra never reads them) and no shared cache (Hydra
# opens its own connections). tests/test_store_open.cpp checks both are built in.
# The WAL sync default is left alone: record_store.cpp sets it on every open.
target_compile_definitions(sqlite3 PRIVATE SQLITE_DEFAULT_MEMSTATUS=0 SQLITE_OMIT_SHARED_CACHE)

# ---- third_party: miniz (raw deflate, for Clone Hero .srb bundles) -------
add_library(miniz STATIC third_party/miniz/miniz.c)
target_include_directories(miniz PUBLIC third_party/miniz)
target_compile_options(miniz PRIVATE /W1 /EHsc)

# ---- third_party: chart Preview media libraries --------------------------
# Vendored for the 3D note-highway Preview (see docs/adr/0004, 0005):
# miniaudio (public domain/MIT-0), stb_vorbis (public domain), libogg +
# libopus (BSD).
#
# EXCLUDE_FROM_ALL: each of these builds only when a target that links it is
# built. hydra_audio links all four, so only the tools that link hydra_audio
# compile them.
#
# miniaudio drives the output device and converts sample rates and channel
# counts; each audio format is decoded to PCM by dedicated code (stb_vorbis
# for OGG, libopus + libogg for OPUS, miniaudio's own dr_libs for MP3/WAV/FLAC).
add_library(miniaudio STATIC EXCLUDE_FROM_ALL third_party/miniaudio/miniaudio.c)
target_include_directories(miniaudio PUBLIC third_party/miniaudio)
target_compile_options(miniaudio PRIVATE /W1)
# Compile out what Hydra never calls (option names from miniaudio.h's own
# table): encoders, generators, the high-level engine, its node graph and
# resource manager, and every backend but WASAPI. PUBLIC so every file that
# includes miniaudio.h sees the same declarations as the implementation.
target_compile_definitions(miniaudio PUBLIC
    MA_NO_ENCODING
    MA_NO_GENERATION
    MA_NO_ENGINE
    MA_NO_NODE_GRAPH
    MA_NO_RESOURCE_MANAGER
    MA_ENABLE_ONLY_SPECIFIC_BACKENDS
    MA_ENABLE_WASAPI
)

add_library(stb_vorbis STATIC EXCLUDE_FROM_ALL third_party/stb/stb_vorbis.c)
target_include_directories(stb_vorbis PUBLIC third_party/stb)
target_compile_options(stb_vorbis PRIVATE /W1)

# libogg + libopus build through their own CMake. Force static libraries and
# drop their tests, programs, and docs so only the codec libs are produced.
# libogg's cmake_minimum_required is 2.8.12; CMake 4.x refuses compatibility
# below 3.5, so raise the effective floor for these vendored subprojects. This
# does not touch the vendored files, and our own top-level minimum is 3.21.
set(CMAKE_POLICY_VERSION_MINIMUM 3.5)
set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)
set(BUILD_TESTING OFF CACHE BOOL "" FORCE)
set(INSTALL_DOCS OFF CACHE BOOL "" FORCE)
set(OPUS_BUILD_TESTING OFF CACHE BOOL "" FORCE)
set(OPUS_BUILD_PROGRAMS OFF CACHE BOOL "" FORCE)
add_subdirectory(third_party/ogg EXCLUDE_FROM_ALL)
add_subdirectory(third_party/opus EXCLUDE_FROM_ALL)

# SoundTouch (LGPL v2.1) plays the Preview's audio at another song speed with
# the pitch kept (src/audio/stretch_mix.h). Its source list is the one in
# SoundTouch's own CMakeLists.txt, which is not vendored. Float samples, the
# library's default, made PUBLIC so every file that includes its headers sees
# the same sample type. THIRD_PARTY_NOTICES.txt says how its licence is met.
add_library(soundtouch STATIC EXCLUDE_FROM_ALL
    third_party/soundtouch/source/SoundTouch/AAFilter.cpp
    third_party/soundtouch/source/SoundTouch/BPMDetect.cpp
    third_party/soundtouch/source/SoundTouch/cpu_detect_x86.cpp
    third_party/soundtouch/source/SoundTouch/FIFOSampleBuffer.cpp
    third_party/soundtouch/source/SoundTouch/FIRFilter.cpp
    third_party/soundtouch/source/SoundTouch/InterpolateCubic.cpp
    third_party/soundtouch/source/SoundTouch/InterpolateLinear.cpp
    third_party/soundtouch/source/SoundTouch/InterpolateShannon.cpp
    third_party/soundtouch/source/SoundTouch/mmx_optimized.cpp
    third_party/soundtouch/source/SoundTouch/PeakFinder.cpp
    third_party/soundtouch/source/SoundTouch/RateTransposer.cpp
    third_party/soundtouch/source/SoundTouch/SoundTouch.cpp
    third_party/soundtouch/source/SoundTouch/sse_optimized.cpp
    third_party/soundtouch/source/SoundTouch/TDStretch.cpp
)
target_include_directories(soundtouch PUBLIC third_party/soundtouch/include)
target_compile_definitions(soundtouch PUBLIC SOUNDTOUCH_FLOAT_SAMPLES)
target_compile_options(soundtouch PRIVATE /W1 /EHsc)

# ---- third_party: mimalloc (the memory allocator every exe runs on) --------
# D88 ships Microsoft's mimalloc as its override DLL: mimalloc.dll replaces
# malloc/free for the whole process, helped by the prebuilt
# mimalloc-redirect.dll. These options are the ones the trial measured
# (docs/development.md, "mimalloc trial numbers"); everything else stays at
# mimalloc's release defaults. hydra_use_mimalloc (bottom of this file) owns
# which exes link it and how. HYDRA_MIMALLOC off leaves it out entirely.
if(HYDRA_MIMALLOC)
    set(MI_BUILD_SHARED ON CACHE BOOL "" FORCE)
    set(MI_OVERRIDE ON CACHE BOOL "" FORCE)
    set(MI_WIN_REDIRECT ON CACHE BOOL "" FORCE)
    set(MI_BUILD_STATIC OFF CACHE BOOL "" FORCE)
    set(MI_BUILD_OBJECT OFF CACHE BOOL "" FORCE)
    set(MI_BUILD_TESTS OFF CACHE BOOL "" FORCE)
    # mimalloc's CMake compiles `git describe` into the DLL whenever the
    # top-level source folder holds a .git folder, and then reconfigures on
    # every change to the git index. The measured build came from the source
    # tarball, which has no .git, so Git stays hidden from it here.
    set(CMAKE_DISABLE_FIND_PACKAGE_Git TRUE)
    add_subdirectory(third_party/mimalloc EXCLUDE_FROM_ALL)
    unset(CMAKE_DISABLE_FIND_PACKAGE_Git)
    # mimalloc takes HYDRA_LTCG like every target, so the installer's DLL is
    # link-time optimized, which the trial did not measure (user decision D99).
endif()

# ---- hydra_image: the single stb_image TU (shared PNG/JPEG decode) --------
# stb_image's implementation may be compiled in exactly one TU across the binary
# (it defines non-static symbols), yet both the GUI icons and the Preview
# renderer's textures decode images. So the STB_IMAGE_IMPLEMENTATION lives
# here behind image/decode.h and both link this one lib.
add_library(hydra_image STATIC src/image/decode.cpp)
target_include_directories(hydra_image PUBLIC src PRIVATE third_party/stb)
# stb_image.h is third-party; keep it out of the /W4 sweep. /utf-8 as for
# every Hydra target (see hydra_warnings).
target_compile_options(hydra_image PRIVATE /W1 /EHsc /utf-8)

# Below the GUI and the command-line shells sit six libraries, each linking
# only the ones under it: hydra_platform, then hydra_core, then hydra_parse and
# hydra_search, then hydra_store, then hydra_app on top. tests/test_layering.cpp
# checks that every file includes only what its library links.

# ---- hydra_platform: Windows and file plumbing, and nothing of the game ---
# Long paths, file sizes and UTF-8 (core/winstr), the error kinds its throws
# carry (core/error_kind.h), the string helpers (core/strutil), the
# unknown-option line (core/unknown_option.h), starting a program
# (app/launch_program), writing a file whole (app/file_replace), the number an activation shows (app/activation_number) and a database's side files (store/side_files). The files live under src/platform,
# in subfolders named for the library that calls them most, so an include
# line names them as "core/winstr.h" and the like, beside the engine's own
# core, app and store headers. No file here includes
# a chart, engine, song, search or store-schema header, and src/platform holds
# nothing else, so a tool that links this alone, such as hydra_mcp, calls
# these owners and still cannot see a chart (plan G4).
add_library(hydra_platform STATIC
    src/platform/core/winstr.cpp
    src/platform/core/count_words.cpp
    src/platform/core/error_kind.h
    src/platform/core/strutil.cpp
    src/platform/core/unknown_option.h
    src/platform/app/launch_program.cpp
    src/platform/app/file_replace.cpp
    src/platform/app/activation_number.cpp
    src/platform/store/side_files.cpp
)
target_include_directories(hydra_platform PUBLIC src/platform)
# shell32: winstr.cpp splits every entry point's Unicode command line with
# CommandLineToArgvW.
target_link_libraries(hydra_platform PRIVATE shell32 hydra_warnings)

# ---- hydra_core: the chart model, Song, scoring and replay ----------------
add_library(hydra_core STATIC
    src/core/timing.cpp
    src/core/song.cpp
    src/core/model.cpp
    src/core/note_window.cpp
    src/core/pad_order.cpp
    src/core/squeeze_split.cpp
    src/core/scoring.cpp
    src/core/rules.cpp
    src/core/squeeze_rating.cpp
    src/core/stars.cpp
    src/core/replay.cpp
    src/core/audio_sniff.cpp
    src/core/app_version.h
    src/core/backend_value.h
    src/core/bounds.h
    src/core/little_endian.h
    src/core/sqout_chord.h
    src/core/version.h
)
target_include_directories(hydra_core PUBLIC src)
# PUBLIC so every library and program above sees them.
target_compile_definitions(hydra_core PUBLIC HYDRA_VERSION="${PROJECT_VERSION}"
                           HYDRA_APP_NAME="${HYDRA_APP_NAME}"
                           HYDRA_APP_USER_MODEL_ID="${HYDRA_APP_USER_MODEL_ID}")
target_link_libraries(hydra_core PUBLIC hydra_platform)
target_link_libraries(hydra_core PRIVATE hydra_warnings)

# ---- hydra_parse: the chart, MIDI, .sng and .srb readers ------------------
add_library(hydra_parse STATIC
    src/parse/midi.cpp
    src/parse/song.cpp
    src/parse/section_names.cpp
    src/parse/section_names_table.cpp
    src/parse/note_shuffle.cpp
    src/parse/srb.cpp
    src/parse/chart_files.cpp
    src/parse/sng.cpp
    src/parse/text_decode.cpp
    src/parse/chart_reading.h
    src/parse/timesig.h
)
# miniz: srb.cpp inflates Clone Hero's .srb bundles.
target_link_libraries(hydra_parse PUBLIC hydra_core miniz)
target_link_libraries(hydra_parse PRIVATE hydra_warnings)

# ---- hydra_search: the graph, the engine and the pather -------------------
add_library(hydra_search STATIC
    src/search/graph.cpp
    src/search/engine.cpp
    src/search/pather.cpp
    src/search/pathstring_read.cpp
)
target_link_libraries(hydra_search PUBLIC hydra_core)
target_link_libraries(hydra_search PRIVATE hydra_warnings)

# ---- hydra_store: the database, the chart index and the library file ------
add_library(hydra_store STATIC
    src/store/record_store.cpp
    src/store/chart_index.cpp
    src/store/upgrade_files.cpp
    src/store/library_file.cpp
    src/store/stored_versions.h
)
target_link_libraries(hydra_store PUBLIC hydra_core sqlite3)
# hydra_search: record_store.cpp names a lens's fill rule in its key-mismatch
# error with search/graph.h's fill_rule_name. No store header needs search.
target_link_libraries(hydra_store PRIVATE hydra_search hydra_warnings)

# ---- hydra_app: analysis, settings, reports and the text the screens show -
# The top of the shared logic, with no GUI in it. hydra_batch and
# hydra_fillcompare link this alone, so it carries no codec and no WinHTTP
# (hydra_audio and hydra_dm keep those).
add_library(hydra_app STATIC
    src/app/allocator.cpp
    src/app/analysis.cpp
    src/app/config.cpp
    src/app/rules_file.cpp
    src/app/html_page.cpp
    src/app/dynamics_breakdown.cpp
    src/app/display_format.cpp
    src/app/export_name.cpp
    src/app/library_query.cpp
    src/app/launch.cpp
    src/app/path_costs.cpp
    src/app/path_view.cpp
    src/app/preview_view.cpp
    src/app/preview_source.cpp
    src/app/song_length.cpp
    src/app/fill_report.cpp
    src/app/report.cpp
    src/app/report_view.cpp
    src/app/path_report_view.cpp
    src/app/report_files.cpp
    src/app/saved_figure_fill.cpp
    src/app/user_messages.cpp
    src/app/xlsx.cpp
    src/app/update_verify.cpp
    src/app/ini_errors.h
    src/app/job_base.h
    src/app/preview_clock.h
    src/app/report_export.h
    src/app/time_left.h
    src/app/update_key.h
    src/app/work_pool.h
)
target_link_libraries(hydra_app PUBLIC hydra_parse hydra_search hydra_store)
# bcrypt: analysis.cpp and preview_source.cpp hash chart files through CNG,
# and update_verify.cpp checks an update's signature. shell32:
# report_files.cpp hands a finished page to the browser with ShellExecuteW.
# shlwapi: open_in_browser looks up the .html program (AssocQueryStringW) to
# hand it a long page's short name directly.
target_link_libraries(hydra_app PRIVATE bcrypt shell32 shlwapi hydra_warnings)
# allocator.cpp calls mimalloc by name, so it needs mimalloc.h. Only the
# header folder: every exe links mimalloc first already (hydra_use_mimalloc),
# and linking it here too makes CMake move it after hydra_app on each exe's
# link line, behind d3d11.dll, where mimalloc-redirect.dll gives up and leaves
# malloc on the Windows heap.
# HYDRA_MIMALLOC is PUBLIC so the tests that check the redirect (and the GUI
# runner's start check) are compiled only where there is one.
if(HYDRA_MIMALLOC)
    target_include_directories(hydra_app PRIVATE
                               $<TARGET_PROPERTY:mimalloc,INTERFACE_INCLUDE_DIRECTORIES>)
    target_compile_definitions(hydra_app PUBLIC HYDRA_MIMALLOC)
endif()

# ---- hydra_audio: the Preview audio engine (decode + mix + player) -------
# Decodes chart stems to float PCM, mixes them, and (GUI-side) drives the
# output device. Kept separate from hydra_app so hydra_batch and
# hydra_fillcompare never pull in the codec libraries; linked by the GUI
# libraries (hydra_preview and hydra_uibase below own those links) and by
# hydra_tests. The decode and mix code is pure and unit-tested; only the
# player owns a miniaudio device.
# Depends on hydra_app for the PreviewAudioStem type and file I/O helpers.
add_library(hydra_audio STATIC
    src/audio/decode.cpp
    src/audio/mapped_file.cpp
    src/audio/song_audio.cpp
    src/audio/stem_reader.cpp
    src/audio/opus_reader.cpp
    src/audio/vorbis_reader.cpp
    src/audio/ma_reader.cpp
    src/audio/mixer.cpp
    src/audio/stream_mix.cpp
    src/audio/stretch_mix.cpp
    src/audio/player.cpp
    src/audio/device.cpp
    src/audio/frames.h
)
target_link_libraries(hydra_audio PUBLIC hydra_app)
# miniaudio decodes WAV/MP3/FLAC (its dr_libs) and, GUI-side, drives the device;
# stb_vorbis decodes OGG; libopus over a libogg page demux decodes OPUS;
# SoundTouch stretches the mix for another song speed.
target_link_libraries(hydra_audio PRIVATE
    miniaudio stb_vorbis opus ogg soundtouch hydra_warnings)

# ---- hydra_render: the Preview 3D note-highway renderer (GUI-side) --------
# A faithful port of Onyx's 3D drum previewer
# (docs/adr/0008-preview-is-a-faithful-port-of-onyx.md) rendering to an
# offscreen D3D11 target (docs/adr/0005). The pure half — the .obj reader, the
# config, the instant timeline (track_state) and the draw-list builder
# (highway_draw, where every Onyx number lives) — is device-free and
# unit-tested; only preview_renderer touches D3D. Kept out of hydra_app like
# hydra_audio; linked by the GUI libraries (hydra_preview and hydra_uibase
# below own those links) and by hydra_tests.
add_library(hydra_render STATIC
    src/render/obj_loader.cpp
    src/render/preview_config.cpp
    src/render/track_state.cpp
    src/render/highway_draw.cpp
    src/render/overlay_layout.cpp
    src/render/preview_renderer.cpp
)
target_link_libraries(hydra_render PUBLIC hydra_app)
# third_party/json parses assets/preview/3d-config.json (preview_config).
target_include_directories(hydra_render PRIVATE third_party/json)
# d3d11/dxgi drive the offscreen targets and d3dcompiler compiles the HLSL
# files at runtime; hydra_image decodes the Onyx textures.
target_link_libraries(hydra_render PRIVATE
    d3d11 dxgi d3dcompiler hydra_image hydra_warnings)

# ---- hydra_preview: the Preview's controller, loader and transport --------
# What plays a chart in the Preview without drawing any of Hydra's window: the
# controller drives the offscreen renderer and the audio engine, the load job
# decodes and mixes the stems, and the transport plays, pauses and seeks. No
# ImGui and no AppState, so another GUI program can play a chart through it.
# The files stay in src/ui/ and the namespace stays hydra::ui.
add_library(hydra_preview STATIC
    src/ui/preview_controller.cpp
    src/ui/preview_controller.h
    src/ui/preview_load_job.cpp
    src/ui/preview_load_job.h
    src/ui/preview_transport.cpp
    src/ui/preview_transport.h
)
target_link_libraries(hydra_preview PUBLIC hydra_app hydra_audio hydra_render)
target_link_libraries(hydra_preview PRIVATE hydra_warnings)

# ---- hydra_dm: the DMBot leaderboards feature (GUI-only) -----------------
# Kept out of hydra_app so the CLI tools do not link WinHTTP or carry the
# comparison page. third_party/json parses the leaderboard API responses.
add_library(hydra_dm STATIC
    src/app/dm_report.cpp
    src/app/dm_report_view.cpp
    src/net/dmbot_client.cpp
    src/net/http.cpp
    src/app/update_release.cpp
)
target_link_libraries(hydra_dm PUBLIC hydra_app)
target_link_libraries(hydra_dm PRIVATE winhttp hydra_warnings)
target_include_directories(hydra_dm PRIVATE third_party/json)

# ---- hydra_uibase: the GUI base -------------------------------------------
# What any of Hydra's GUI programs needs without Hydra's own window: ImGui's
# set-up and shutdown, the UI scale, the theme, the fonts, the shared widgets,
# the icons, the file and folder dialogs, the Preview panel both GUI programs
# draw (preview_panel.h), the Path Builder timeline's window arithmetic
# (timeline_view.h) and the main window's Win32 and Direct3D pieces
# (win32_window.h). Nothing here reads AppState.
add_library(hydra_uibase STATIC
    src/ui/imgui_setup.cpp
    src/ui/column_widths.cpp
    src/ui/icons.cpp
    src/ui/imgui_files.cpp  # ImGui's file functions (imconfig.h)
    src/ui/list_scroll.cpp
    src/ui/preview_panel.cpp
    src/ui/preview_timeline.cpp
    src/ui/theme.cpp
    src/ui/timeline_view.cpp
    src/ui/win32_dialogs.cpp
    src/ui/win32_window.cpp
    src/ui/activation_row_layout.h
    src/ui/badge_pill.h
    src/ui/fallback_fonts.h
    src/ui/fonts.h
    src/ui/generation.h
    src/ui/label_layout.h
    src/ui/preview_panel.h
    src/ui/preview_panel_layout.h
    src/ui/report_state.h
    src/ui/text_role.h
    src/ui/timeline_view.h
    src/ui/widgets.h
)
# imgui_test_engine goes wherever imgui does: imconfig.h turns the engine's
# hooks on for every ImGui build (see the imgui_test_engine block above).
# hydra_render: widgets.h's ellipsize. hydra_audio: the fonts are read through
# a file map. hydra_preview: the Preview panel draws a PreviewController.
# d3d11 is PUBLIC because icons.h hands out ID3D11 types.
target_link_libraries(hydra_uibase PUBLIC
    imgui imgui_test_engine hydra_render hydra_audio hydra_preview d3d11)
# ole32: the folder-picker dialog (COM's IFileOpenDialog). shell32 is not
# needed here: hydra_app links it for report_files.cpp's ShellExecuteW.
# hydra_image: icons.cpp decodes its PNGs through the shared stb TU.
target_link_libraries(hydra_uibase PRIVATE ole32 hydra_image hydra_warnings)

# ---- hydra_ui: Hydra's window ---------------------------------------------
# Everything but the Win32 window (main.cpp) that draws Hydra's own window,
# shared by Hydra.exe and the headless GUI test runner.
add_library(hydra_ui STATIC
    src/ui/app_shell.cpp
    src/ui/app_state.cpp
    src/ui/details_panel.cpp
    src/ui/dm_jobs.cpp
    src/ui/dynamics_tab.cpp
    src/ui/paths_tab.cpp
    src/ui/preview_tab.cpp
    src/ui/stars_tab.cpp
    src/ui/library_dialogs.cpp
    src/ui/library_jobs.cpp
    src/ui/library_model.cpp
    src/ui/library_table.cpp
    src/ui/library_toolbar.cpp
    src/ui/settings_bar.cpp
    src/ui/version_bar.cpp
    src/ui/library_view.cpp
    src/ui/report_window.cpp
    src/ui/path_report_window.cpp
    src/ui/dm_report_window.cpp
    src/ui/update_job.cpp
    src/ui/details_parts.h
    src/ui/details_view.h
    src/ui/library_parts.h
    src/ui/resource.h
)
# hydra_preview and hydra_uibase bring the renderer and the audio engine with
# them, so this list names neither. PUBLIC so the exes link them all
# transitively.
target_link_libraries(hydra_ui PUBLIC hydra_uibase hydra_preview hydra_dm)
target_link_libraries(hydra_ui PRIVATE hydra_warnings)

# Attached GUI testing (`Hydra.exe --uitest ...`, docs/agents/ui-testing.md)
# builds the GUI tests into the exe. On for dev builds; the "ship" preset (the
# installer's build) turns it off, so the shipped exe carries no tests and no
# repo paths.
option(HYDRA_UITEST_ATTACHED
       "Build Hydra.exe with the attached GUI test harness (off for the installer)" ON)

# ---- hydra_uitest_engine: the app-free half of the headless GUI runner -----
# The WARP device, the test engine, the frame and its text, the widget dump,
# screenshots, the command verbs and the script runner. It reaches the program
# it drives only through EngineHooks (uitest_engine.h), so it includes nothing
# from hydra_ui and any GUI program can link it.
add_library(hydra_uitest_engine STATIC
    tests/ui/uitest_engine.cpp
    tests/ui/uitest_commands.cpp
    tests/ui/uitest_script.cpp
)
target_include_directories(hydra_uitest_engine PUBLIC tests/ui)
# PUBLIC: the engine's header hands out D3D11 and test engine types, so every
# program that links the engine gets their headers and libraries through it.
target_link_libraries(hydra_uitest_engine PUBLIC
    hydra_uibase imgui_test_engine d3d11 dxgi PRIVATE hydra_warnings)

# ---- hydra_uitest_harness: Hydra's GUI tests, compiled once ----------------
# Hydra's half of the runner (the AppState the engine draws, the seams, the
# gates), the live mode and the tests. hydra_uitest always links them;
# Hydra.exe links them when HYDRA_UITEST_ATTACHED is on. The repo paths these
# tests need are compiled in here, once for both programs.
add_library(hydra_uitest_harness STATIC
    tests/ui/uitest_harness.cpp
    tests/ui/uitest_live.cpp
    tests/ui/uitest_tests.cpp
    tests/ui/uitest_library.cpp
    tests/ui/uitest_details.cpp
    tests/ui/uitest_preview.cpp
    tests/ui/uitest_batch_reports.cpp
    tests/ui/uitest_paths.cpp
    tests/ui/uitest_report_windows.cpp
    tests/ui/live_protocol.h
)
# update_reply.h edits the release fixture with third_party/json.
target_include_directories(hydra_uitest_harness PRIVATE third_party/json)
target_link_libraries(hydra_uitest_harness PUBLIC hydra_uitest_engine hydra_ui
    PRIVATE hydra_warnings)
target_compile_definitions(hydra_uitest_harness PRIVATE
    HYDRA_TESTDATA_DIR="${CMAKE_SOURCE_DIR}/testdata"
    HYDRA_INPUT_DIR="${CMAKE_SOURCE_DIR}/testdata/input"
    HYDRA_ASSET_DIR="${CMAKE_SOURCE_DIR}/assets/preview"
    HYDRA_RESOURCE_DIR="${CMAKE_SOURCE_DIR}/resource"
)

# ---- Hydra.exe: the GUI shell ---------------------------------------------
# The SP cap is a runtime setting, so one exe covers every cap.
add_executable(Hydra WIN32 src/ui/main.cpp src/ui/hydra.rc)
target_link_libraries(Hydra PRIVATE hydra_ui d3d11 dxgi d3dcompiler hydra_warnings)
# GUI-subsystem app entered from a standard int main(), like the ImGui example.
target_link_options(Hydra PRIVATE /ENTRY:mainCRTStartup)
# resource/ (fonts, icons) is read relative to the exe at runtime; keep a
# copy beside the build output so the exe doesn't need to run from the repo
# root.
add_custom_command(TARGET Hydra POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
            "${CMAKE_SOURCE_DIR}/resource" "$<TARGET_FILE_DIR:Hydra>/resource"
)
# assets/ (the Preview highway art, loaded at runtime via exe_dir()) is
# staged beside the exe the same way resource/ is (see assets/preview/README).
add_custom_command(TARGET Hydra POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
            "${CMAKE_SOURCE_DIR}/assets" "$<TARGET_FILE_DIR:Hydra>/assets"
)

# Attached GUI testing: a test runs inside the real window at watchable speed.
# main.cpp compiles the --uitest path only under HYDRA_UITEST_ATTACHED.
if(HYDRA_UITEST_ATTACHED)
    target_link_libraries(Hydra PRIVATE hydra_uitest_harness)
    target_compile_definitions(Hydra PRIVATE HYDRA_UITEST_ATTACHED)
endif()

# ---- HydraPathBuilder.exe: the Path Builder --------------------------------
# A second GUI program: open a chart, build a Star Power path by hand and see
# how it compares with Hydra's best (docs/superpowers/specs/2026-10-28-path-builder-design.md (removed; git show 6804353f:docs/superpowers/specs/2026-10-28-path-builder-design.md)).
# Everything but its Win32 window is the
# hydra_pathbuilder library, which the exe, its headless runner and hydra_tests
# link. It links the GUI base and the Preview, never hydra_ui, so none of
# Hydra's own window comes with it.
add_library(hydra_pathbuilder STATIC
    src/pathbuilder/pb_state.cpp
    src/pathbuilder/pb_coach.cpp
    src/pathbuilder/pb_open.cpp
    src/pathbuilder/pb_menu.cpp
    src/pathbuilder/pb_window.cpp
    src/pathbuilder/pb_resource.h
    src/pathbuilder/pb_files.cpp
    src/pathbuilder/pb_text.cpp
)
target_link_libraries(hydra_pathbuilder PUBLIC hydra_uibase hydra_preview hydra_app)
# shell32: the dropped-file calls (DragQueryFileW, DragFinish) in pb_open.cpp.
target_link_libraries(hydra_pathbuilder PRIVATE shell32 hydra_warnings)
# hydra_replay_json: the saved path files' JSON shape (pb_files.h).
target_link_libraries(hydra_pathbuilder PUBLIC hydra_replay_json)
add_executable(HydraPathBuilder WIN32 src/pathbuilder/main.cpp src/pathbuilder/pathbuilder.rc)
target_link_libraries(HydraPathBuilder PRIVATE
    hydra_pathbuilder hydra_replay_json imgui d3d11 dxgi d3dcompiler hydra_warnings)
target_link_options(HydraPathBuilder PRIVATE /ENTRY:mainCRTStartup)
# The builder's window title and class name. It sets no AppUserModelID, so
# Windows gives it a taskbar button of its own (the user's answer, 2026-10-29).
target_compile_definitions(HydraPathBuilder PRIVATE
    HYDRA_PATHBUILDER_NAME="${HYDRA_APP_NAME} Path Builder")
# The fonts, icons and highway art beside the exe, as Hydra's are.
add_custom_command(TARGET HydraPathBuilder POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
            "${CMAKE_SOURCE_DIR}/resource" "$<TARGET_FILE_DIR:HydraPathBuilder>/resource"
    COMMAND ${CMAKE_COMMAND} -E copy_directory
            "${CMAKE_SOURCE_DIR}/assets" "$<TARGET_FILE_DIR:HydraPathBuilder>/assets"
)

# ---- hydra_pathbuilder_uitest: the Path Builder's headless GUI runner ------
# The app-free runner (hydra_uitest_engine) driving the builder's window, with
# the builder's own tests. docs/agents/ui-testing.md covers the runner.
add_executable(hydra_pathbuilder_uitest
    tests/pb_ui/pbtest_main.cpp
    tests/pb_ui/pbtest_harness.cpp
    tests/pb_ui/pbtest_window.cpp
    tests/pb_ui/pbtest_coach.cpp
    tests/pb_ui/pbtest_build.cpp
    tests/pb_ui/pbtest_files.cpp
)
target_link_libraries(hydra_pathbuilder_uitest PRIVATE
    hydra_pathbuilder hydra_uitest_engine d3d11 dxgi d3dcompiler hydra_warnings)
target_compile_definitions(hydra_pathbuilder_uitest PRIVATE
    HYDRA_TESTDATA_DIR="${CMAKE_SOURCE_DIR}/testdata"
    HYDRA_INPUT_DIR="${CMAKE_SOURCE_DIR}/testdata/input"
    HYDRA_ASSET_DIR="${CMAKE_SOURCE_DIR}/assets/preview"
    HYDRA_RESOURCE_DIR="${CMAKE_SOURCE_DIR}/resource"
)

# ---- hydra_batch / hydra_fillcompare: the command-line tools -------------
# Both read the same settings INI and database the GUI uses.
add_executable(hydra_batch src/cli/batch.cpp src/cli/batch_scope.h)
add_executable(hydra_fillcompare src/cli/fillcompare.cpp)
foreach(tool IN ITEMS hydra_batch hydra_fillcompare)
    target_link_libraries(${tool} PRIVATE hydra_app hydra_warnings)
endforeach()

# ---- hydra_tests: the doctest harness ------------------------------------
# The glob finds the test files, so a new one needs no edit here; it is the
# fuzz targets' form (below). The sources it does not match are listed by hand.
file(GLOB hydra_test_sources CONFIGURE_DEPENDS ${CMAKE_SOURCE_DIR}/tests/test_*.cpp)
add_executable(hydra_tests
    ${hydra_test_sources}
    # tests/single_owner/engine.cpp comes from hydra_precheck_lib (below).
    tests/single_owner/scan.cpp
    tests/single_owner/clones.cpp
    tests/single_owner/special.cpp
    tests/single_owner/corpus_totals.cpp
)
# resource/ beside the test exe, as beside Hydra and HydraPathBuilder: the
# resource_dir test in test_config.cpp checks that folder, and a build of only
# the tests (as CI's is) builds neither app.
add_custom_command(TARGET hydra_tests POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
            "${CMAKE_SOURCE_DIR}/resource" "$<TARGET_FILE_DIR:hydra_tests>/resource"
)
# hydra_dm: test_dm_report exercises the leaderboards join and JSON parsers.
# hydra_audio: test_audio_decode exercises the stem decoders and mixer.
# hydra_render: the highway geometry, meshes, and a WARP offscreen-render test —
# hence d3d11/dxgi (a headless WARP device) and d3dcompiler (runtime HLSL).
# hydra_ui: test_app_click and the AppState tests split from it build a real
# AppState on a scratch store. Only the window-independent half is exercised;
# nothing here opens a window or a device.
target_link_libraries(hydra_tests PRIVATE
    hydra_ui hydra_dm hydra_audio hydra_render hydra_image d3d11 dxgi d3dcompiler
    hydra_warnings)
# hydra_pathbuilder: test_pb_state opens corpus charts through the builder's state.
target_link_libraries(hydra_tests PRIVATE hydra_pathbuilder)
# test_stem_reader keeps copies of the old whole-file decoders as its reference
# and re-pages Opus fixtures with libogg, so it needs the codec headers too.
target_link_libraries(hydra_tests PRIVATE miniaudio stb_vorbis opus ogg)
target_include_directories(hydra_tests PRIVATE
    third_party/doctest
    third_party/json
)
# The compile options every target that includes doctest.h needs. It is the
# one home of them, so each doctest target calls it rather than copying a line.
function(hydra_doctest_options target)
    # doctest.h specializes std::tuple, which newer MSVC flags (C5285); harmless.
    target_compile_options(${target} PRIVATE /wd5285)
endfunction()
hydra_doctest_options(hydra_tests)

# ---- third_party: RapidCheck (property tests, for hydra_tests only) -------
# EXCLUDE_FROM_ALL: it builds only because hydra_tests links it, and its own
# install() rules stay out of the installer's staging. SYSTEM: its headers
# are third-party, so they stay out of the hydra_warnings /W4 /WX sweep, like
# stb_image.h above.
add_subdirectory(third_party/rapidcheck EXCLUDE_FROM_ALL SYSTEM)
target_link_libraries(hydra_tests PRIVATE rapidcheck)

# Where the chart corpus and fixtures live, so tests find them regardless of
# the working directory.
target_compile_definitions(hydra_tests PRIVATE
    HYDRA_TESTDATA_DIR="${CMAKE_SOURCE_DIR}/testdata"
    HYDRA_INPUT_DIR="${CMAKE_SOURCE_DIR}/testdata/input"
    HYDRA_ASSET_DIR="${CMAKE_SOURCE_DIR}/assets/preview"
    HYDRA_SOURCE_DIR="${CMAKE_SOURCE_DIR}"  # tests/single_owner scans src/, tools/ and tests/
)
# The coverage tool rewrites the exe it instruments, .pdb name included, so
# tests/test_build_flags.cpp has no linker output to check in that build.
if(HYDRA_COVERAGE)
    target_compile_definitions(hydra_tests PRIVATE HYDRA_COVERAGE)
endif()

# ---- hydra_uitest: the headless GUI test runner ----------------------------
# Runs the real ImGui UI with no window, driven by the Dear ImGui Test Engine;
# see docs/agents/ui-testing.md. The GUI tests themselves live in
# hydra_uitest_harness (above), which Hydra.exe shares in dev builds.
add_executable(hydra_uitest tests/ui/uitest_main.cpp)
target_link_libraries(hydra_uitest PRIVATE
    hydra_uitest_harness d3d11 dxgi d3dcompiler hydra_warnings)

enable_testing()

# hydra_tests runs as slices of whole source files, one CTest entry each, so
# `ctest -j` runs them side by side. tests/shards.txt owns the slices and says
# how its lines become entries; hydra_tests_rest takes every file the list does
# not name. tools/check_shards.ps1 checks the registered entries add up to the
# whole suite, and that the exe holds a case from every test file the hydra_test_sources
# glob matches.
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
    ${CMAKE_SOURCE_DIR}/tests/shards.txt)
file(STRINGS ${CMAKE_SOURCE_DIR}/tests/shards.txt hydra_shard_lines REGEX "^[^#]")
set(hydra_shard_patterns "")
foreach(hydra_shard_line IN LISTS hydra_shard_lines)
    if(NOT hydra_shard_line MATCHES "^([a-z0-9_]+)[ \t]+([^ \t]+)[ \t]*$")
        message(FATAL_ERROR "tests/shards.txt: cannot read the line '${hydra_shard_line}'")
    endif()
    add_test(NAME hydra_tests_${CMAKE_MATCH_1} COMMAND hydra_tests "-sf=${CMAKE_MATCH_2}")
    list(APPEND hydra_shard_patterns "${CMAKE_MATCH_2}")
endforeach()
list(JOIN hydra_shard_patterns "," hydra_shard_patterns)
add_test(NAME hydra_tests_rest COMMAND hydra_tests "-sfe=${hydra_shard_patterns}")
add_test(NAME hydra_tests_shards_cover_all
    COMMAND pwsh -NoProfile -File ${CMAKE_SOURCE_DIR}/tools/check_shards.ps1
            -Ctest ${CMAKE_CTEST_COMMAND} -BuildDir ${CMAKE_BINARY_DIR}
            -Config $<CONFIG> -Exe $<TARGET_FILE:hydra_tests>)

add_test(NAME hydra_uitest COMMAND hydra_uitest --all)
# The GUI runner starts test processes of its own, kDefaultJobs at once
# (tests/ui/uitest_main.cpp, which owns that count). ctest -j books it that
# many slots, so it does not start hydra_tests slices beside its children.
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
    ${CMAKE_SOURCE_DIR}/tests/ui/uitest_main.cpp)
file(STRINGS ${CMAKE_SOURCE_DIR}/tests/ui/uitest_main.cpp hydra_uitest_jobs_line
     REGEX "^constexpr int kDefaultJobs = [0-9]+;")
if(NOT hydra_uitest_jobs_line MATCHES "= ([0-9]+)")
    message(FATAL_ERROR "tests/ui/uitest_main.cpp: cannot find 'constexpr int kDefaultJobs = N;'")
endif()
set_tests_properties(hydra_uitest PROPERTIES PROCESSORS ${CMAKE_MATCH_1})

# ---- packaging -----------------------------------------------------------
# `cpack -G ZIP` (or build_cpp.ps1 -Package) produces Hydra-<ver>-win64.zip:
# everything the install() rules below stage, all in one folder.
# User data (hydra*.db/.ini) is created next to the exe at runtime and never
# lives in the package, so a rebuilt zip can't clobber anyone's records.
install(TARGETS Hydra HydraPathBuilder hydra_batch hydra_fillcompare RUNTIME DESTINATION .)
# Every exe above needs mimalloc's two DLLs beside it to start (see
# hydra_use_mimalloc). install(FILES) rather than install(TARGETS), so
# mimalloc's import library stays out of the stage.
if(HYDRA_MIMALLOC)
    install(FILES $<TARGET_FILE:mimalloc>
                  "${CMAKE_SOURCE_DIR}/third_party/mimalloc/bin/mimalloc-redirect.dll"
            DESTINATION .)
endif()
install(DIRECTORY resource/ DESTINATION resource)
install(DIRECTORY assets/ DESTINATION assets)
# THIRD_PARTY_NOTICES.txt carries the licence of every vendored library
# compiled into a shipped exe or DLL.
install(FILES LICENSE THIRD_PARTY_NOTICES.txt README.md DESTINATION .)

set(CPACK_GENERATOR ZIP)
set(CPACK_PACKAGE_FILE_NAME "Hydra-${PROJECT_VERSION}-win64")
set(CPACK_PACKAGE_DIRECTORY "${CMAKE_BINARY_DIR}/package")
include(CPack)

# ---- hydra_bench: engine timing harness (not a test; built on demand) ----
add_executable(hydra_bench EXCLUDE_FROM_ALL tools/bench.cpp)
target_link_libraries(hydra_bench PRIVATE hydra_app hydra_warnings)
# hydra_ui: --open times the app's own library read (read_library) into the
# app's LibraryModel. It opens no window and no device; d3d11, dxgi and
# d3dcompiler are there because hydra_ui's libraries name them, as in
# hydra_tests.
target_link_libraries(hydra_bench PRIVATE hydra_ui d3d11 dxgi d3dcompiler)
target_include_directories(hydra_bench PRIVATE tests third_party/json)
target_compile_definitions(hydra_bench PRIVATE
    HYDRA_INPUT_DIR="${CMAKE_SOURCE_DIR}/testdata/input"
)

# ---- hydra_replay: arbitrary-path scorer (not a test; built on demand) ----
# Prices a hand-written Star Power path chord by chord, dumps the paths the
# engine finds for a chart, and self-checks the replay against the engine over
# the corpus (hence the same corpus_util.h wiring hydra_bench uses).
add_executable(hydra_replay EXCLUDE_FROM_ALL tools/replay.cpp)
target_link_libraries(hydra_replay PRIVATE hydra_app hydra_warnings)
target_include_directories(hydra_replay PRIVATE tests third_party/json)
target_compile_definitions(hydra_replay PRIVATE
    HYDRA_INPUT_DIR="${CMAKE_SOURCE_DIR}/testdata/input"
)

# ---- frida_probe: frida-core from C++ (not a test; built on demand) -------
# Attaches to a process through frida-core and reads one module's base
# address; tools/frida_probe/main.cpp says what it prints. frida-core comes as
# a prebuilt devkit that is never committed. The build step below downloads it
# into this build folder and refuses it unless its SHA-256 is the pinned one
# (tools/frida_probe/fetch_devkit.cmake). Only building frida_probe runs that
# step, so an ordinary build, and CI, never download it.
set(FRIDA_DEVKIT_VERSION 17.18.0)
set(FRIDA_DEVKIT_URL
    "https://github.com/frida/frida/releases/download/${FRIDA_DEVKIT_VERSION}/frida-core-devkit-${FRIDA_DEVKIT_VERSION}-windows-x86_64.tar.xz")
# The SHA-256 GitHub lists beside the file on Frida's 17.18.0 release page,
# read there by the user on 2026-11-28.
set(FRIDA_DEVKIT_SHA256 "5fb67c41dae5a2ca78dc07e52280f23e80ebb9c71fcc9d4208fde3bb5f0b756c")
set(FRIDA_DEVKIT_DIR "${CMAKE_BINARY_DIR}/_deps/frida-core-devkit-${FRIDA_DEVKIT_VERSION}")
# The stamp's name holds the pin, so a changed pin runs the check again.
set(FRIDA_DEVKIT_STAMP "${FRIDA_DEVKIT_DIR}/checked-${FRIDA_DEVKIT_SHA256}.stamp")
add_custom_command(
    OUTPUT "${FRIDA_DEVKIT_STAMP}"
    BYPRODUCTS "${FRIDA_DEVKIT_DIR}/frida-core.h" "${FRIDA_DEVKIT_DIR}/frida-core.lib"
    COMMAND "${CMAKE_COMMAND}" -E make_directory "${FRIDA_DEVKIT_DIR}"
    COMMAND "${CMAKE_COMMAND}"
            "-DFRIDA_DEVKIT_URL=${FRIDA_DEVKIT_URL}"
            "-DFRIDA_DEVKIT_SHA256=${FRIDA_DEVKIT_SHA256}"
            "-DFRIDA_DEVKIT_ARCHIVE=${FRIDA_DEVKIT_DIR}/frida-core-devkit-${FRIDA_DEVKIT_VERSION}-windows-x86_64.tar.xz"
            "-DFRIDA_DEVKIT_DIR=${FRIDA_DEVKIT_DIR}"
            "-DFRIDA_DEVKIT_STAMP=${FRIDA_DEVKIT_STAMP}"
            -P "${CMAKE_SOURCE_DIR}/tools/frida_probe/fetch_devkit.cmake"
    DEPENDS "${CMAKE_SOURCE_DIR}/tools/frida_probe/fetch_devkit.cmake"
    COMMENT "Fetching and checking the frida-core devkit ${FRIDA_DEVKIT_VERSION}"
    VERBATIM)
add_custom_target(frida_devkit DEPENDS "${FRIDA_DEVKIT_STAMP}")
add_executable(frida_probe EXCLUDE_FROM_ALL tools/frida_probe/main.cpp)
add_dependencies(frida_probe frida_devkit)
# SYSTEM: frida-core.h carries GLib's headers, which are not ours to hold to
# the /W4 /WX of hydra_warnings.
target_include_directories(frida_probe SYSTEM PRIVATE "${FRIDA_DEVKIT_DIR}")
target_include_directories(frida_probe PRIVATE third_party/json)
# The system libraries frida-core needs come from the #pragma comment(lib)
# lines at the top of the devkit's frida-core.h. That list leaves out setupapi,
# which frida-core.lib's fruity device monitor calls (the SetupDi* functions),
# so it is linked here.
# hydra_platform: the child copy is started through launch_program, the one
# place a program is started.
target_link_libraries(frida_probe PRIVATE hydra_platform hydra_warnings
    "${FRIDA_DEVKIT_DIR}/frida-core.lib" setupapi)
# frida_probe keeps Hydra's DLL C runtime, because hydra_platform is built with
# it and its objects refuse a link with any other. frida-core.lib was built
# against the static C runtime, but it only asks for it by name (a
# DEFAULTLIB:LIBCMT line), so dropping that name leaves one C runtime in the
# link instead of two (LNK4098).
target_link_options(frida_probe PRIVATE /NODEFAULTLIB:LIBCMT)

# ---- ch_mcp, ch_host, ch_host_tests: the Clone Hero host (built on demand) -
# ch_mcp is the front Claude Code starts: MCP over stdio, with ch_host as its
# child, every call forwarded, and ch_reload and ch_call of its own. It links
# no Frida. ch_host is the worker that holds every other tool and links the
# frida-core devkit, so it and its tests stay out of the default build as
# frida_probe does, and CI never fetches the devkit. All three sit behind the
# tool wall (tests/test_layering.cpp): hydra_platform is the one Hydra library
# they link, and ch_machine_lib (below) holds the one reader of
# run_limits.json. Each copies tools/ch_host/run_limits.json beside itself,
# where waits.cpp reads every cap by name.
# ch_waits_lib is waits.cpp's one home, so ch_mcp, ch_host and ch_host_tests
# link the same wait instead of each compiling a copy.
add_library(ch_waits_lib STATIC EXCLUDE_FROM_ALL tools/ch_host/waits.cpp)
target_include_directories(ch_waits_lib PUBLIC tools/ch_host)
target_link_libraries(ch_waits_lib PUBLIC hydra_platform ch_machine_lib PRIVATE hydra_warnings)
add_executable(ch_mcp EXCLUDE_FROM_ALL tools/ch_host/front.cpp)
target_link_libraries(ch_mcp PRIVATE hydra_platform hydra_mcp_protocol ch_machine_lib ch_waits_lib hydra_warnings)
add_custom_command(TARGET ch_mcp POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${CMAKE_SOURCE_DIR}/tools/ch_host/run_limits.json" "$<TARGET_FILE_DIR:ch_mcp>/run_limits.json")

set(CH_HOST_SOURCES
    tools/ch_host/tools.cpp
    tools/ch_host/session.cpp
    tools/ch_host/agent_stamp.cpp
    tools/ch_host/menu_tools.cpp
    tools/ch_host/trace_tools.cpp
    tools/ch_host/sp_watch.cpp
    tools/ch_host/compare_tools.cpp
    tools/ch_host/kit_session.cpp
    tools/ch_host/game_memory.cpp
    tools/ch_host/kit_tools.cpp
    tools/ch_host/game_files.cpp
    tools/ch_host/launch.cpp
    tools/ch_host/foreground.cpp
    tools/ch_host/run_state.cpp
    tools/ch_host/install.cpp
)
add_executable(ch_host EXCLUDE_FROM_ALL tools/ch_host/main.cpp ${CH_HOST_SOURCES})
add_dependencies(ch_host frida_devkit)
# SYSTEM and /NODEFAULTLIB:LIBCMT: as frida_probe, above, says.
target_include_directories(ch_host SYSTEM PRIVATE "${FRIDA_DEVKIT_DIR}")
target_include_directories(ch_host PRIVATE tools/ch_host third_party/json)
target_link_libraries(ch_host PRIVATE hydra_platform hydra_mcp_protocol ch_machine_lib ch_waits_lib hydra_warnings
    "${FRIDA_DEVKIT_DIR}/frida-core.lib" setupapi)
target_link_options(ch_host PRIVATE /NODEFAULTLIB:LIBCMT)
add_custom_command(TARGET ch_host POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${CMAKE_SOURCE_DIR}/tools/ch_host/run_limits.json" "$<TARGET_FILE_DIR:ch_host>/run_limits.json")

# The host's tests start the real ch_mcp and ch_host, and a child copy of
# themselves for the Frida session's cases. CH_RUN_LIMITS_JSON is the source
# copy, so a test reads each cap by name from the file a person edits.
add_executable(ch_host_tests EXCLUDE_FROM_ALL
    tools/ch_host/tests/test_front.cpp
    tools/ch_host/tests/test_session.cpp
    tools/ch_host/tests/test_tools.cpp
    tools/ch_host/tests/test_kit_tools.cpp
    tools/ch_host/tests/test_game_files.cpp
    tools/ch_host/tests/test_sp_tools.cpp
    ${CH_HOST_SOURCES}
)
add_dependencies(ch_host_tests frida_devkit ch_mcp ch_host)
target_include_directories(ch_host_tests SYSTEM PRIVATE "${FRIDA_DEVKIT_DIR}")
target_include_directories(ch_host_tests PRIVATE tools/ch_host third_party/doctest third_party/json)
target_link_libraries(ch_host_tests PRIVATE hydra_platform hydra_mcp_protocol ch_machine_lib ch_waits_lib hydra_warnings
    "${FRIDA_DEVKIT_DIR}/frida-core.lib" setupapi)
target_link_options(ch_host_tests PRIVATE /NODEFAULTLIB:LIBCMT)
hydra_doctest_options(ch_host_tests)
target_compile_definitions(ch_host_tests PRIVATE
    CH_MCP_EXE="$<TARGET_FILE:ch_mcp>"
    CH_HOST_EXE="$<TARGET_FILE:ch_host>"
    CH_RUN_LIMITS_JSON="${CMAKE_SOURCE_DIR}/tools/ch_host/run_limits.json"
    CH_RUNS_DIR="${CMAKE_SOURCE_DIR}/testdata/ch_runs"
    CH_MCP_DATA_DIR="${CMAKE_SOURCE_DIR}/tools/ch_mcp"
)
add_custom_command(TARGET ch_host_tests POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${CMAKE_SOURCE_DIR}/tools/ch_host/run_limits.json" "$<TARGET_FILE_DIR:ch_host_tests>/run_limits.json")

# P1's files: the schedule-to-press owner (play_message.cpp) and the dry run
# (dry_run.cpp), which runs press_schedule.ts under Node. kit_facts.json goes
# beside each exe, as run_limits.json does.
set(CH_PLAY_SOURCES
    tools/ch_host/play_message.cpp
    tools/ch_host/dry_run.cpp
    tools/ch_host/play_tools.cpp
)
target_sources(ch_host PRIVATE ${CH_PLAY_SOURCES})
target_sources(ch_host_tests PRIVATE ${CH_PLAY_SOURCES} tools/ch_host/tests/test_play_message.cpp)
# The kit tools find the compiled agents (kit.js and the rest) in tools/ch_mcp/agent.
target_compile_definitions(ch_host PRIVATE CH_AGENT_DIR="${CMAKE_SOURCE_DIR}/tools/ch_mcp/agent")
target_compile_definitions(ch_host_tests PRIVATE CH_AGENT_DIR="${CMAKE_SOURCE_DIR}/tools/ch_mcp/agent")
# The human launch's patch file (run_state.cpp's launch_patch_path).
target_compile_definitions(ch_host PRIVATE CH_LAUNCH_PATCH_JSON="${CMAKE_SOURCE_DIR}/tools/ch_mcp/launch_patch.json")
target_compile_definitions(ch_host_tests PRIVATE CH_LAUNCH_PATCH_JSON="${CMAKE_SOURCE_DIR}/tools/ch_mcp/launch_patch.json")
foreach(ch_play_target ch_host ch_host_tests)
    target_compile_definitions(${ch_play_target} PRIVATE
        CH_PRESS_SCHEDULE_TS="${CMAKE_SOURCE_DIR}/tools/ch_mcp/agent/press_schedule.ts")
    add_custom_command(TARGET ${ch_play_target} POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
                "${CMAKE_SOURCE_DIR}/tools/ch_host/kit_facts.json" "$<TARGET_FILE_DIR:${ch_play_target}>/kit_facts.json")
endforeach()
# test_play_message.cpp runs hydra_replay schedule on a corpus chart.
add_dependencies(ch_host_tests hydra_replay)
# R3a's files: ch_attach and the read tools. ch_attach reads the build number
# through ch_facts_core (its one owner) and each build's facts table from
# docs/clone-hero/code.
target_sources(ch_host PRIVATE tools/ch_host/read_tools.cpp)
target_sources(ch_host_tests PRIVATE tools/ch_host/read_tools.cpp tools/ch_host/tests/test_read_tools.cpp)
foreach(ch_read_target ch_host ch_host_tests)
    target_link_libraries(${ch_read_target} PRIVATE ch_facts_core)
    target_compile_definitions(${ch_read_target} PRIVATE CH_FACTS_DIR="${CMAKE_SOURCE_DIR}/docs/clone-hero/code")
endforeach()
# R5b's method watch: it reads the attached build's facts.json through
# ch_facts_core and the watched classes from start_candidates.json.
foreach(ch_watch_target ch_host ch_host_tests)
    target_sources(${ch_watch_target} PRIVATE tools/ch_host/method_watch.cpp)
    target_compile_definitions(${ch_watch_target} PRIVATE
        CH_START_CANDIDATES_JSON="${CMAKE_SOURCE_DIR}/tools/ch_mcp/start_candidates.json")
endforeach()
# R4b's test of the note trace's core (trace_tools.cpp, already in
# CH_HOST_SOURCES); it reads the kept L3 trace under testdata/ch_runs.
target_sources(ch_host_tests PRIVATE tools/ch_host/tests/test_trace_tools.cpp)
# TL1's test of the tool list: the real ch_mcp's tools/list against the Python
# server's saved list under testdata/ch_runs/tool-lists.
target_sources(ch_host_tests PRIVATE tools/ch_host/tests/test_tool_list.cpp)
target_compile_definitions(ch_host_tests PRIVATE
    CH_KIT_FACTS_JSON="${CMAKE_SOURCE_DIR}/tools/ch_host/kit_facts.json"
    HYDRA_TESTDATA_DIR="${CMAKE_SOURCE_DIR}/testdata"
    HYDRA_REPLAY_EXE="$<TARGET_FILE:hydra_replay>"
)
# tests/test_ch_scheduler.cpp runs ch_host dry-run. hydra_tests does not
# depend on ch_host, so CI's build of the tests never fetches the Frida
# devkit; the main session builds ch_host before it runs those cases.
target_compile_definitions(hydra_tests PRIVATE CH_HOST_EXE="$<TARGET_FILE:ch_host>")

# ---- ch_machine: the machine recorder beside a Clone Hero run (on demand) --
# The recorder, its report and the quiet check ch_host calls before a launch.
# It links no Hydra library but hydra_platform (plan G4), so it sees no chart
# and no engine. ch_machine_lib holds every file but the command line, so the
# tests and ch_host call the same code the exe runs. pdh reads the processor
# counter and powrprof the power scheme, both for the quiet check. The numbers
# come from tools/ch_host/run_limits.json, copied beside each exe that reads it.
add_library(ch_machine_lib STATIC EXCLUDE_FROM_ALL
    tools/ch_machine/csv_text.cpp
    tools/ch_machine/run_limits.cpp
    tools/ch_machine/recorder.cpp
    tools/ch_machine/recorder_link.cpp
    tools/ch_machine/quiet.cpp
    tools/ch_machine/report.cpp)
target_include_directories(ch_machine_lib PUBLIC tools/ch_machine third_party/json)
target_link_libraries(ch_machine_lib PUBLIC hydra_platform pdh powrprof PRIVATE hydra_warnings)
add_executable(ch_machine EXCLUDE_FROM_ALL tools/ch_machine/main.cpp)
target_link_libraries(ch_machine PRIVATE ch_machine_lib hydra_warnings)
add_custom_command(TARGET ch_machine POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        ${CMAKE_SOURCE_DIR}/tools/ch_host/run_limits.json $<TARGET_FILE_DIR:ch_machine>/run_limits.json)
# The tests start the real recorder, read the kept recording of the CH1 plan's
# row R1 and start a real cmake for the quiet check to find.
set(CH_MACHINE_KEPT_RUN "C:/Users/Patrick/Downloads/Hydra/hydra-data/ch-mcp-runs/2026-11-28/psb2-ls2"
    CACHE PATH "The kept Clone Hero run whose machine-1 recording ch_machine_tests reads")
# test_read_tools.cpp reads the same kept run's state log (row R1).
target_compile_definitions(ch_host_tests PRIVATE CH_KEPT_RUN="${CH_MACHINE_KEPT_RUN}")
add_executable(ch_machine_tests EXCLUDE_FROM_ALL tools/ch_machine/tests/test_ch_machine.cpp)
target_include_directories(ch_machine_tests PRIVATE third_party/doctest)
hydra_doctest_options(ch_machine_tests)
target_link_libraries(ch_machine_tests PRIVATE ch_machine_lib hydra_warnings)
add_dependencies(ch_machine_tests ch_machine)
target_compile_definitions(ch_machine_tests PRIVATE
    CH_MACHINE_EXE="$<TARGET_FILE:ch_machine>"
    CH_MACHINE_KEPT_RUN="${CH_MACHINE_KEPT_RUN}"
    CH_MACHINE_CMAKE="${CMAKE_COMMAND}")
add_custom_command(TARGET ch_machine_tests POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        ${CMAKE_SOURCE_DIR}/tools/ch_host/run_limits.json $<TARGET_FILE_DIR:ch_machine_tests>/run_limits.json)

# ---- ch_facts: reads a Clone Hero build's facts (not a test; on demand) --
# tools/ch_facts/main.cpp lists its commands. It links no Hydra library but
# hydra_platform (paths, file reads and starting the dumper), so it sees no
# chart and no engine. The disassembler is capstone, the library the old
# Python tool used (its capstone package was 5.0.9). The build step below
# downloads capstone's source into this build folder, refuses it unless its
# SHA-256 is the pinned one, and builds it (tools/ch_facts/fetch_capstone.cmake).
# Only building ch_facts or ch_facts_dis_tests runs that step.
set(CAPSTONE_VERSION 5.0.9)
set(CAPSTONE_URL "https://github.com/capstone-engine/capstone/archive/refs/tags/${CAPSTONE_VERSION}.tar.gz")
# The SHA-256 of the 5.0.9 source archive at CAPSTONE_URL, computed on
# 2026-11-28 from the downloaded file, because GitHub lists no hash for source
# archives. The user approved that fetch in session 80ccda02.
set(CAPSTONE_SHA256 "0619da31af08152600af95c481527ef6d756c0a8404fca7544a4fdf6dfc2c0f9")
set(CAPSTONE_DIR "${CMAKE_BINARY_DIR}/_deps/capstone-${CAPSTONE_VERSION}")
set(CAPSTONE_STAMP "${CAPSTONE_DIR}/checked-${CAPSTONE_SHA256}.stamp")
add_custom_command(
    OUTPUT "${CAPSTONE_STAMP}"
    BYPRODUCTS "${CAPSTONE_DIR}/install/lib/capstone.lib"
    COMMAND "${CMAKE_COMMAND}" -E make_directory "${CAPSTONE_DIR}"
    COMMAND "${CMAKE_COMMAND}"
            "-DCAPSTONE_URL=${CAPSTONE_URL}"
            "-DCAPSTONE_SHA256=${CAPSTONE_SHA256}"
            "-DCAPSTONE_ARCHIVE=${CAPSTONE_DIR}/capstone-${CAPSTONE_VERSION}.tar.gz"
            "-DCAPSTONE_DIR=${CAPSTONE_DIR}"
            "-DCAPSTONE_STAMP=${CAPSTONE_STAMP}"
            -P "${CMAKE_SOURCE_DIR}/tools/ch_facts/fetch_capstone.cmake"
    DEPENDS "${CMAKE_SOURCE_DIR}/tools/ch_facts/fetch_capstone.cmake"
    COMMENT "Fetching, checking and building capstone ${CAPSTONE_VERSION}"
    VERBATIM)
add_custom_target(capstone_lib DEPENDS "${CAPSTONE_STAMP}")

# The facts table, the dump reader, the runners and the build compare need
# no disassembler, so they build without capstone.
add_library(ch_facts_core STATIC EXCLUDE_FROM_ALL
    tools/ch_facts/text.cpp
    tools/ch_facts/facts.cpp
    tools/ch_facts/table.cpp
    tools/ch_facts/compare.cpp
    tools/ch_facts/runners.cpp
)
target_include_directories(ch_facts_core PUBLIC tools/ch_facts third_party/json)
# bcrypt: the table's header carries the game DLL's MD5, from Windows' hash API.
target_link_libraries(ch_facts_core PUBLIC hydra_platform bcrypt PRIVATE hydra_warnings)

add_library(ch_facts_dis STATIC EXCLUDE_FROM_ALL tools/ch_facts/disasm.cpp)
add_dependencies(ch_facts_dis capstone_lib)
target_include_directories(ch_facts_dis SYSTEM PUBLIC "${CAPSTONE_DIR}/install/include")
target_link_libraries(ch_facts_dis PUBLIC ch_facts_core "${CAPSTONE_DIR}/install/lib/capstone.lib"
    PRIVATE hydra_warnings)

add_executable(ch_facts EXCLUDE_FROM_ALL tools/ch_facts/main.cpp)
target_link_libraries(ch_facts PRIVATE ch_facts_dis hydra_warnings)

# The tests read the real kept dumps under hydra-data and the installed game
# DLLs, so they are built on demand and never by CI.
add_executable(ch_facts_tests EXCLUDE_FROM_ALL tools/ch_facts/tests/test_table.cpp)
target_link_libraries(ch_facts_tests PRIVATE ch_facts_core hydra_warnings)
target_include_directories(ch_facts_tests PRIVATE third_party/doctest)
target_compile_definitions(ch_facts_tests PRIVATE HYDRA_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
hydra_doctest_options(ch_facts_tests)
add_executable(ch_facts_dis_tests EXCLUDE_FROM_ALL tools/ch_facts/tests/test_disasm.cpp)
target_link_libraries(ch_facts_dis_tests PRIVATE ch_facts_dis hydra_warnings)
target_include_directories(ch_facts_dis_tests PRIVATE third_party/doctest)
target_compile_definitions(ch_facts_dis_tests PRIVATE HYDRA_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
hydra_doctest_options(ch_facts_dis_tests)

# ---- hydra_gen_section_names: writes the section-name table (on demand) --
# Run by hand after data/clone-hero-1.1.0.6142-section-names.tsv changes; it
# rewrites src/parse/section_names_table.cpp. It reads one text file and
# writes another, so it links no Hydra library but hydra_platform, whose
# owners it calls for its arguments, the read and the output path; so it sees
# no chart and no engine.
add_executable(hydra_gen_section_names EXCLUDE_FROM_ALL tools/gen_section_names.cpp)
target_link_libraries(hydra_gen_section_names PRIVATE hydra_platform hydra_warnings)
# tests/test_gen_section_names.cpp runs it on the real list, so building the
# tests builds it first and tells the test where it is.
add_dependencies(hydra_tests hydra_gen_section_names)
target_compile_definitions(hydra_tests PRIVATE
    HYDRA_GEN_SECTION_NAMES_EXE="$<TARGET_FILE:hydra_gen_section_names>")

# ---- hydra_fcvideo: reads a recorded run off its video (on demand) -------
# Decodes the video through ffmpeg, lines its audio up with the song's and
# writes what it read, raw, to a readings file that hydra_replay reads. It
# links no Hydra library but hydra_platform, whose owners it calls for paths,
# arguments and starting a program; so it sees no chart and no engine.
# third_party/json reads and writes its JSON, and stb_image (built static
# inside digits.cpp, so it clashes with no other copy) reads the digit
# pictures. hydra_fcvideo_lib holds every file but the command line, so
# tests/test_fcvideo*.cpp test it on hydra_tests; its own folder stays private,
# because its header names (decode.h, report.h) are also other tools' names,
# and a test names a header as "../tools/fcvideo/<name>.h". The exe is left
# out of the default build; the lib is built with hydra_tests.
add_library(hydra_fcvideo_lib STATIC
    tools/fcvideo/decode.cpp
    tools/fcvideo/align.cpp
    tools/fcvideo/digits.cpp
    tools/fcvideo/disc.cpp
    tools/fcvideo/hud.cpp
    tools/fcvideo/endscreen.cpp
    tools/fcvideo/report.cpp
    tools/fcvideo/album.cpp)
target_include_directories(hydra_fcvideo_lib PRIVATE tools/fcvideo tools third_party/stb PUBLIC third_party/json)
target_link_libraries(hydra_fcvideo_lib PUBLIC hydra_platform PRIVATE hydra_warnings)
target_link_libraries(hydra_tests PRIVATE hydra_fcvideo_lib)
add_executable(hydra_fcvideo EXCLUDE_FROM_ALL tools/fcvideo/main.cpp)
target_link_libraries(hydra_fcvideo PRIVATE hydra_fcvideo_lib hydra_warnings)
target_include_directories(hydra_fcvideo PRIVATE tools/fcvideo)
# winocr.ps1 reads the end screen; it sits beside the exe, where main.cpp
# looks for it.
add_custom_command(TARGET hydra_fcvideo POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        ${CMAKE_SOURCE_DIR}/tools/fcvideo/winocr.ps1 $<TARGET_FILE_DIR:hydra_fcvideo>/winocr.ps1)

# ---- CLI end-to-end tests ------------------------------------------------
# tests/test_cli.cpp (one of the globbed sources above) runs the two console
# tools and hydra_replay as real processes, so building the tests builds the
# tools first and tells the tests where they are.
add_dependencies(hydra_tests hydra_batch hydra_fillcompare hydra_replay)
target_compile_definitions(hydra_tests PRIVATE
    HYDRA_BATCH_EXE="$<TARGET_FILE:hydra_batch>"
    HYDRA_FILLCOMPARE_EXE="$<TARGET_FILE:hydra_fillcompare>"
    HYDRA_REPLAY_EXE="$<TARGET_FILE:hydra_replay>"
)

# ---- hydra_precheck: the derive-once precheck (a developer tool) ---------
# It reads a git range and lists what a derive-once reviewer should look at
# (docs/agents/derive-once-review.md). Everything but main.cpp is a library,
# so tests/test_precheck_git.cpp calls the same code the exe runs, and the
# tests also run the exe itself, so building the tests builds it first.
add_library(hydra_precheck_lib STATIC
    tools/precheck/git_text.cpp
    tools/precheck/range.cpp
    tools/precheck/items.cpp
    tools/precheck/checks.cpp
    tools/precheck/check_1.cpp
    tools/precheck/check_2.cpp
    tools/precheck/check_3.cpp
    tools/precheck/decisions.cpp
    tools/precheck/check_4.cpp
    tools/precheck/check_5.cpp
    tools/precheck/code_mask.cpp
    tools/precheck/views.cpp
    tools/precheck/braces.cpp
    tools/precheck/definitions.cpp
    tools/precheck/records.cpp
    tools/precheck/check_rows.cpp
    tools/precheck/changed_names.cpp
    tools/precheck/test_pick.cpp
    tools/precheck/blind_copy.cpp
    tools/precheck/blind_seams.cpp
    tools/precheck/blind_tests.cpp
    tools/precheck/blind_grade.cpp
    tools/precheck/blind_strip.cpp
    tools/precheck/blind_records.cpp
    tools/precheck/blind_kinds.cpp
    tools/precheck/blind_bars.cpp
    tools/precheck/blind_formats.cpp
    tools/precheck/blind_find.cpp
    tools/precheck/blind_match.cpp
    tools/precheck/blind_checks.cpp
    tools/precheck/text.h
    # The single-owner scan's engine, the one reader of the scan rows. It is
    # compiled here only; hydra_tests' scan gets it by linking this library.
    tests/single_owner/engine.cpp
)
# Callers include its headers as "precheck/<name>.h".
target_include_directories(hydra_precheck_lib PUBLIC tools tests third_party/json)
target_link_libraries(hydra_precheck_lib PUBLIC hydra_core PRIVATE hydra_warnings)
# tests/source_tree.h names the folders the scan walks and needs this defined;
# the precheck reads the repo it is given through git, never this folder.
target_compile_definitions(hydra_precheck_lib PRIVATE HYDRA_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
add_executable(hydra_precheck tools/precheck/main.cpp)
target_link_libraries(hydra_precheck PRIVATE hydra_precheck_lib hydra_warnings)
target_link_libraries(hydra_tests PRIVATE hydra_precheck_lib)
add_dependencies(hydra_tests hydra_precheck)
target_compile_definitions(hydra_tests PRIVATE
    HYDRA_PRECHECK_EXE="$<TARGET_FILE:hydra_precheck>"
)

# ---- hydra_replay_json: the dump/target JSON shapes (tools only) ----------
# hydra_replay writes and reads these, and tests/test_replay pins them; `find`
# and `far-squeezes` live here too, so tests/test_replay_find and
# tests/test_replay_far call the code the exe runs. The app never reads a path
# as JSON, so this stays out of hydra_app, and core/ stays free of the JSON
# library.
add_library(hydra_replay_json STATIC tools/replay_json.cpp tools/replay_schedule.cpp
    tools/replay_find.cpp tools/replay_far.cpp tools/replay_ch_compare.cpp)
target_include_directories(hydra_replay_json PUBLIC tools third_party/json)
target_link_libraries(hydra_replay_json PUBLIC hydra_app PRIVATE hydra_warnings)
target_link_libraries(hydra_replay PRIVATE hydra_replay_json)
target_link_libraries(hydra_tests PRIVATE hydra_replay_json)

# ---- hydra_mcp_protocol: MCP over stdio, for the tools' MCP servers -------
# The protocol only: it holds no tool and links nothing of Hydra's, so a
# server built on it decides nothing about the game. third_party/json reads
# and writes the JSON-RPC lines.
add_library(hydra_mcp_protocol STATIC tools/mcp/mcp_server.cpp)
target_include_directories(hydra_mcp_protocol PUBLIC tools/mcp third_party/json)
target_link_libraries(hydra_mcp_protocol PRIVATE hydra_warnings)

# ---- hydra_mcp: the MCP server that drives Hydra's GUI -------------------
# The helper of docs/adr/0030-hydra-owns-every-live-command-rule.md: it
# launches hydra_uitest or Hydra.exe and carries lines over the live pipe.
# It links no Hydra library but hydra_platform, whose owners it calls for
# paths, file sizes, starting a program and a database's side files; so it
# sees no chart and no engine. sqlite3 (third-party) takes the library
# snapshot. tests/test_hydra_mcp.cpp runs it against the real hydra_uitest.
add_executable(hydra_mcp tools/hydra_mcp/main.cpp tools/hydra_mcp/win_process.cpp)
target_link_libraries(hydra_mcp PRIVATE hydra_platform hydra_mcp_protocol sqlite3 hydra_warnings)
add_dependencies(hydra_tests hydra_mcp hydra_uitest)
# The test reads the raw live pipe with the helper's own pipe and process code.
target_sources(hydra_tests PRIVATE tools/hydra_mcp/win_process.cpp)
target_compile_definitions(hydra_tests PRIVATE
    HYDRA_MCP_EXE="$<TARGET_FILE:hydra_mcp>"
    HYDRA_UITEST_EXE="$<TARGET_FILE:hydra_uitest>"
)

# ---- hydra_pointers: the agent docs' file pointers (a developer tool) -----
# It lists the file pointers in the agent docs and memory notes that no longer
# lead to a live file, and the lines that cite a handoff. It links no Hydra
# library but hydra_platform (UTF-8 and Windows strings), so it sees no chart
# and no engine. It reads git through precheck's one git reader, compiled in
# here from its own file, because hydra_precheck_lib links hydra_core.
add_executable(hydra_pointers
    tools/pointers/main.cpp
    tools/pointers/check.cpp
    tools/pointers/cites.cpp
    tools/pointers/doc_names.cpp
    tools/pointers/judge.cpp
    tools/precheck/git_text.cpp
)
# Callers include its headers as "pointers/<name>.h" and git's reader as
# "precheck/git_text.h"; third_party/json writes the session-start reply.
target_include_directories(hydra_pointers PRIVATE tools third_party/json)
target_link_libraries(hydra_pointers PRIVATE hydra_platform hydra_warnings)
# The tests call the same check code the exe runs; hydra_tests gets git's
# reader from hydra_precheck_lib. Building the tests builds the tool too.
target_sources(hydra_tests PRIVATE
    tools/pointers/check.cpp
    tools/pointers/cites.cpp
    tools/pointers/doc_names.cpp
    tools/pointers/judge.cpp
)
add_dependencies(hydra_tests hydra_pointers)

# ---- hydra_check_handoff: the handoff checker -----------------------------
# Checks the facts a handoff names against a repo (docs/agents/handoff.md).
# It reads names with hydra_pointers' tokeniser (tools/pointers/doc_names),
# the document checkers' one, and starts git through precheck's process
# launcher, compiled in from its own file because hydra_precheck_lib links
# hydra_core. It links no Hydra library but hydra_platform, so it sees no
# chart and no engine.
add_executable(hydra_check_handoff
    tools/handoff/check_handoff_main.cpp
    tools/handoff/git_lookup.cpp
    tools/handoff/handoff_table.cpp
    tools/handoff/handoff_scrape.cpp
    tools/pointers/doc_names.cpp
    tools/precheck/git_text.cpp
)
# Callers include its headers as "handoff/<name>.h".
target_include_directories(hydra_check_handoff PRIVATE tools)
target_link_libraries(hydra_check_handoff PRIVATE hydra_platform hydra_warnings)
# The tests call the same check code the exe runs; doc_names.cpp is already
# in hydra_tests from the block above.
target_sources(hydra_tests PRIVATE
    tools/handoff/git_lookup.cpp
    tools/handoff/handoff_table.cpp
    tools/handoff/handoff_scrape.cpp
)
add_dependencies(hydra_tests hydra_check_handoff)

# ---- hydra_doc_shrink: shrinks the public pages' screenshots -------------
# tools/doc_shots.ps1 runs it on the pictures it takes. It re-saves each PNG
# losslessly, crops the ones it is told to, and checks the sizes against the
# user's limits. It links no Hydra library but hydra_platform, whose owners it
# calls for the command line, file paths and the unknown-option line; so it
# sees no chart and no engine. The re-save core is a library, so a test can
# call the same code the exe runs. png_shrink.cpp holds its own static
# stb_image build (PNG decode, from third_party/stb), so it never clashes with
# hydra_image's in a binary that holds both; miniz writes the PNG.
add_library(hydra_doc_shrink_lib STATIC tools/doc_shots/png_shrink.cpp tools/doc_shots/png_shrink.h)
target_include_directories(hydra_doc_shrink_lib PUBLIC tools/doc_shots PRIVATE third_party/stb)
target_link_libraries(hydra_doc_shrink_lib PRIVATE miniz hydra_warnings)
add_executable(hydra_doc_shrink tools/doc_shots/shrink_main.cpp)
target_link_libraries(hydra_doc_shrink PRIVATE hydra_doc_shrink_lib hydra_platform hydra_warnings)
# tests/test_doc_shrink.cpp calls the re-save core and runs the exe itself on
# copies of docs/images, so building the tests builds the exe first.
target_link_libraries(hydra_tests PRIVATE hydra_doc_shrink_lib)
add_dependencies(hydra_tests hydra_doc_shrink)
target_compile_definitions(hydra_tests PRIVATE
    HYDRA_DOC_SHRINK_EXE="$<TARGET_FILE:hydra_doc_shrink>"
)

# ---- hydra_mutate_lib: the mutation tool's spot finder, copy writer, runner,
# scoring and report ----------------------------------------------------------
# It links no Hydra library but hydra_platform, whose owners it calls for
# paths, files and starting a program, so it sees no chart and no engine
# (plan G4). The code lexer it reads code with is header-only. third_party/json
# reads and writes mutants.json and the run folder's files; tools/ is public so
# a caller names a header as "mutate/<name>.h". tests/test_mutate_*.cpp test it
# on hydra_tests.
add_library(hydra_mutate_lib STATIC
    tools/mutate/find.cpp
    tools/mutate/rewrite.cpp
    tools/mutate/map.cpp
    tools/mutate/score.cpp
    tools/mutate/runner.cpp
    tools/mutate/report.cpp
    tools/mutate/gate.cpp
    tools/mutate/studies.cpp
)
target_include_directories(hydra_mutate_lib PUBLIC tools third_party/json)
target_link_libraries(hydra_mutate_lib PUBLIC hydra_platform PRIVATE hydra_warnings)
target_link_libraries(hydra_tests PRIVATE hydra_mutate_lib)
# hydra_mutate: the tool's command line (tools/mutate/main.cpp says each
# command). Its gate starts hydra_precheck --added-lines beside it, so building
# it builds the precheck too.
add_executable(hydra_mutate tools/mutate/main.cpp)
target_link_libraries(hydra_mutate PRIVATE hydra_mutate_lib hydra_warnings)
add_dependencies(hydra_mutate hydra_precheck)

# ---- hydra_compare_db: whether two database files hold the same rows ------
# An upkeep tool (docs/development.md, "Proving identical results"). It reads
# Hydra's own store files, so it links hydra_store and opens, compiles and
# steps each query through the store's own calls; tests/layering/
# tool_wall_exceptions.json lists it.
add_executable(hydra_compare_db tools/compare_db/compare_db_main.cpp tools/compare_db/db_compare.cpp
    tools/compare_db/key_rules.cpp tools/compare_db/summary_only.cpp)
target_link_libraries(hydra_compare_db PRIVATE hydra_store hydra_warnings)
# tests/test_compare_db.cpp runs the comparison on real database files.
target_sources(hydra_tests PRIVATE tools/compare_db/db_compare.cpp tools/compare_db/key_rules.cpp tools/compare_db/summary_only.cpp)

# ---- fuzz targets (HYDRA_FUZZ only) ----------------------------------------
# One libFuzzer exe per tests/fuzz/fuzz_<name>.cpp, so a new file is a new
# target; tests/fuzz/harness.h owns the parsers and the body each exe runs.
# libFuzzer supplies main. The fuzzer and AddressSanitizer flags are the
# directory-wide compile options set above, so these exes get them like every
# other target. They stay off the link line: link.exe ignores them (LNK4044)
# and picks both runtimes from the objects instead (/INFERASANLIBS, its
# default). hydra_fuzz builds them all, and is what the fuzz preset builds; the
# rest of the build-fuzz tree is not meant to be built.
if(HYDRA_FUZZ)
    add_custom_target(hydra_fuzz)
    file(GLOB hydra_fuzz_sources CONFIGURE_DEPENDS ${CMAKE_SOURCE_DIR}/tests/fuzz/fuzz_*.cpp)
    foreach(hydra_fuzz_source IN LISTS hydra_fuzz_sources)
        get_filename_component(hydra_fuzz_exe ${hydra_fuzz_source} NAME_WE)
        add_executable(${hydra_fuzz_exe} ${hydra_fuzz_source})
        target_link_libraries(${hydra_fuzz_exe} PRIVATE
            hydra_audio hydra_image hydra_warnings)
        add_dependencies(hydra_fuzz ${hydra_fuzz_exe})
    endforeach()
endif()

# ---- long-path awareness, for the exes listed below ----------------------
# One manifest, merged into each listed exe by the linker, declares Hydra
# long-path aware (see src/app/long_paths.manifest). Hydra's own file calls
# handle long paths through core/winstr regardless; this lets third-party code
# do the same on machines with long paths enabled.
#
# hydra_tests is left out on purpose. Without the manifest Windows refuses a
# plain long path even where long paths are enabled, so test_long_paths proves
# Hydra's own handling rather than the machine's setting. hydra_precheck and
# the fuzz exes are not listed either, so they get no manifest.
foreach(hydra_exe Hydra HydraPathBuilder hydra_batch hydra_fillcompare
                  hydra_uitest hydra_pathbuilder_uitest hydra_bench hydra_replay)
    target_sources(${hydra_exe} PRIVATE src/app/long_paths.manifest)
endforeach()

# ---- the mutation build (HYDRA_MUTATION only) ------------------------------
# A test-only build for the mutation tool in tools/mutate, in build-mutation\
# via the mutation preset. It never ships. The tool writes rewritten copies of
# chosen source files into build-mutation\mutated\, each at the path its
# original has in the repo, and this build compiles each copy in place of its
# original. A file with no copy compiles from its usual place. The switches the
# copies use come from tools/mutate/hydra_mutant.h, which each copy includes
# by name on a line the tool adds (tools/mutate/rewrite.h says where), so
# tools/mutate goes on each copy's include path. The copies' own folder holds
# none of the original's neighbours, so each copy also gets its original's
# folder on its include path.
# Only static libraries' .c and .cpp sources are swapped; a copy that swaps
# nothing stops the configure, so no planted bug is dropped unseen.
# This block reads every library's source list, so it sits after the last
# library; the mimalloc section must still come last.
option(HYDRA_MUTATION "Planted-bug test build for tools/mutate (the mutation preset turns it on; never ships)" OFF)
if(HYDRA_MUTATION)
    if(HYDRA_LTCG)
        message(FATAL_ERROR "HYDRA_MUTATION cannot be combined with HYDRA_LTCG: the "
                            "mutation build is a test build and never ships. Use the "
                            "mutation preset, which leaves link-time optimization off.")
    endif()
    set(hydra_mutated_dir "${CMAKE_BINARY_DIR}/mutated")
    message(STATUS "Mutation build: on, copies under ${hydra_mutated_dir} replace their originals")
    # CONFIGURE_DEPENDS: a copy added or removed later makes the next build
    # configure again, so the swapped source lists follow the copies. Headers
    # are globbed too, only so that a header copy stops the configure below
    # instead of being left out; the tool's other files there are not code.
    file(GLOB_RECURSE hydra_mutated_copies CONFIGURE_DEPENDS
         "${hydra_mutated_dir}/*.c" "${hydra_mutated_dir}/*.cpp"
         "${hydra_mutated_dir}/*.h" "${hydra_mutated_dir}/*.hpp")
    set(hydra_mutated_rels "")
    foreach(hydra_copy IN LISTS hydra_mutated_copies)
        file(RELATIVE_PATH hydra_rel "${hydra_mutated_dir}" "${hydra_copy}")
        list(APPEND hydra_mutated_rels "${hydra_rel}")
    endforeach()
    set(hydra_mutated_used "")
    get_property(hydra_mutation_targets DIRECTORY "${CMAKE_SOURCE_DIR}"
                 PROPERTY BUILDSYSTEM_TARGETS)
    foreach(hydra_target IN LISTS hydra_mutation_targets)
        get_target_property(hydra_type ${hydra_target} TYPE)
        if(NOT hydra_type STREQUAL "STATIC_LIBRARY")
            continue()
        endif()
        get_target_property(hydra_sources ${hydra_target} SOURCES)
        set(hydra_new_sources "")
        set(hydra_swapped OFF)
        foreach(hydra_source IN LISTS hydra_sources)
            set(hydra_keep "${hydra_source}")
            if(NOT hydra_source MATCHES "^\\$<" AND hydra_source MATCHES "\\.(c|cpp)$")
                cmake_path(ABSOLUTE_PATH hydra_source BASE_DIRECTORY "${CMAKE_SOURCE_DIR}"
                           NORMALIZE OUTPUT_VARIABLE hydra_abs)
                file(RELATIVE_PATH hydra_rel "${CMAKE_SOURCE_DIR}" "${hydra_abs}")
                if(hydra_rel IN_LIST hydra_mutated_rels)
                    set(hydra_keep "${hydra_mutated_dir}/${hydra_rel}")
                    get_filename_component(hydra_original_dir "${hydra_abs}" DIRECTORY)
                    set_property(SOURCE "${hydra_keep}" APPEND PROPERTY
                                 INCLUDE_DIRECTORIES "${hydra_original_dir}"
                                                     "${CMAKE_SOURCE_DIR}/tools/mutate")
                    list(APPEND hydra_mutated_used "${hydra_rel}")
                    set(hydra_swapped ON)
                endif()
            endif()
            list(APPEND hydra_new_sources "${hydra_keep}")
        endforeach()
        if(hydra_swapped)
            set_property(TARGET ${hydra_target} PROPERTY SOURCES ${hydra_new_sources})
        endif()
    endforeach()
    set(hydra_mutated_unused "")
    foreach(hydra_rel IN LISTS hydra_mutated_rels)
        if(NOT hydra_rel IN_LIST hydra_mutated_used)
            list(APPEND hydra_mutated_unused "${hydra_rel}")
        endif()
    endforeach()
    if(hydra_mutated_unused)
        list(JOIN hydra_mutated_unused ", " hydra_mutated_unused)
        message(FATAL_ERROR "Mutation build: these copies under ${hydra_mutated_dir} "
                            "replace no .c or .cpp source of any library, so their "
                            "planted bugs would never be built: ${hydra_mutated_unused}")
    endif()
    # tests/test_main.cpp brings in the listener inside its HYDRA_MUTATION
    # block, so the listener is not a source of its own here.
    target_include_directories(hydra_tests PRIVATE tools/mutate)
    set_property(SOURCE tests/test_main.cpp APPEND PROPERTY
                 COMPILE_DEFINITIONS HYDRA_MUTATION)
endif()

# ---- mimalloc, for every executable (D88) ---------------------------------
# The one place that decides which exes run on mimalloc and how they load it.
# It takes every executable defined in this file, so the tests, the GUI test
# runner and the benchmarks run on the same allocator that ships, and a new
# exe joins without anyone remembering to add it. It must stay the last thing
# in the file, after every add_executable.
#
# /include:mi_version is the switch mimalloc's readme gives to make sure the
# exe really imports mimalloc.dll, even an exe that never calls mimalloc by
# name (src/app/allocator.h has the calls Hydra does make).
# mimalloc goes first in each exe's link libraries because the readme
# (third_party/mimalloc/bin/readme.md, step 4) wants mimalloc.dll as early as
# possible in the import list, so it is in place before any other DLL
# allocates; the linker lists imports in library order, and an appended
# mimalloc came after d3d11.dll in Hydra.exe.
# The DLL is built straight into the exes' output folder, where mimalloc's
# own post-build step copies mimalloc-redirect.dll beside it, so every exe
# starts from the build folder. tests/test_cli.cpp copies the CLI tools out of
# that folder together with every DLL beside them.
function(hydra_use_mimalloc)
    set_target_properties(mimalloc PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}")
    get_property(targets DIRECTORY "${CMAKE_SOURCE_DIR}"
                 PROPERTY BUILDSYSTEM_TARGETS)
    foreach(target IN LISTS targets)
        get_target_property(type ${target} TYPE)
        if(type STREQUAL "EXECUTABLE")
            get_target_property(libs ${target} LINK_LIBRARIES)
            if(NOT libs)
                set(libs "")
            endif()
            set_property(TARGET ${target} PROPERTY LINK_LIBRARIES mimalloc ${libs})
            target_link_options(${target} PRIVATE /include:mi_version)
        endif()
    endforeach()
endfunction()
if(HYDRA_MIMALLOC)
    hydra_use_mimalloc()
endif()
