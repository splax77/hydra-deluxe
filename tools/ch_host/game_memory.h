// Reads Clone Hero's memory raw, from outside the game, for the Star Power
// watch, ch_snapshot and the play tools' dynamics threshold.
//
// It is the C++ home of what the Python did through ch_probe's EngineModel:
// open the game read-only, find the live engine object with a capped search,
// and read its fields with ReadProcessMemory. Nothing here writes to the game
// or loads code into it.
//
// Every field offset is read by its constant name from the Clone Hero facts
// table (docs/clone-hero/code/facts-<build>.tsv, the table dump_facts.py (removed; git show b205e16ed:tools/ch_mcp/dump_facts.py)
// writes), for the build ch_attach read. No offset is typed in this file or
// its .cpp. A name the table lacks refuses, naming it.

#pragma once

#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "waits.h"

namespace ch_host {

// The game could not be opened or read: no process, access refused, a read
// that came back short, or a field the facts table does not name. The text
// says which, in the tool's words.
class GameMemoryError : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

// The engine search ran to its cap and no song's clock moved
// (engine_finder.EngineSearchTimeout).
class EngineSearchTimeout : public GameMemoryError {
public:
    using GameMemoryError::GameMemoryError;
};

// The running game's normal-mode half-gap clamps are not the values
// kit_facts.json expects at their RVAs, so the addresses point at the wrong
// bytes, almost always because Clone Hero updated (process.BuildMismatchError).
class BuildMismatchError : public GameMemoryError {
public:
    using GameMemoryError::GameMemoryError;
};

// The field offsets of one build, each keyed by its constant name in the
// facts table (OFF_SONG_CLOCK, OFF_SP_AMOUNT and the rest).
class FieldOffsets {
public:
    // Reads every `field` row of `table_path` whose build column is `build`,
    // through the table's one reader, ch_facts::read_table.
    // Throws GameMemoryError when the file cannot be read or holds no row for
    // the build.
    static FieldOffsets load(const std::string& table_path, const std::string& build);

    // The offset named `name`. Throws GameMemoryError naming it when the
    // table has no such row.
    std::uint64_t at(const std::string& name) const;

    // The build the offsets were loaded for.
    const std::string& build() const { return build_; }

private:
    std::string build_;
    std::map<std::string, std::uint64_t> offsets_;
};

// One read of the engine's watched fields, as the game holds them, ported
// from tools/ch_probe/engine.py (removed; git show b205e16ed:tools/ch_probe/engine.py)'s Snapshot. The engine's fields come from one
// read of the object, so they belong to one frame. Some are read at two
// widths, as the Python did, because the disassembly does not say how wide
// they are. The host prints them as read and compares nothing (plan task H2).
struct SpRead {
    double clock_s = 0;                // OFF_SONG_CLOCK
    std::uint32_t score = 0;           // OFF_SCORE, u32
    double round_start_s = 0;          // OFF_ROUND_START
    std::uint32_t flags = 0;           // OFF_FLAGS
    std::uint32_t sp_amount_u32 = 0;   // OFF_SP_AMOUNT
    std::uint64_t sp_amount_u64 = 0;   // OFF_SP_AMOUNT
    std::uint32_t sp_max_u32 = 0;      // OFF_SP_MAX
    std::uint64_t sp_max_u64 = 0;      // OFF_SP_MAX
    std::uint64_t sp_half_u64 = 0;     // OFF_SP_HALF, the game's own half field
    std::uint8_t sp_active_byte = 0;   // OFF_SP_ACTIVE
    std::uint32_t sp_active_u32 = 0;   // OFF_SP_ACTIVE
    std::uint8_t sp_mult_byte = 0;     // OFF_SP_MULTIPLIER
    std::uint32_t sp_mult_u32 = 0;     // OFF_SP_MULTIPLIER
    double sp_end_s = 0;               // OFF_SP_END_TIME
    std::uint32_t sp_overflow_u32 = 0; // OFF_SP_OVERFLOW
    // The clock object's fields, reached from the engine block through the
    // walk on docs/clone-hero/03-timing.md, TM-47 (engine.py's (removed; git show b205e16ed:tools/ch_probe/engine.py) clock_block).
    // NaN when a pointer on the way is null or a read fails, so losing them
    // never ends a watch.
    double audio_s;  // #707+0x20 in the facts table
    double raw_s;    // #707+0x38
    double corr_s;   // #707+0x18, a float
    SpRead();
};

// The RVAs in GameAssembly.dll of the four half-gap clamps the engine
// search matches, for one build: kit_facts.json's ENGINE_HALF_GAP_CLAMPS.
struct HalfGapClampRvas {
    std::uint64_t normal_back = 0;      // RVA_CONST_NORMAL_BACK
    std::uint64_t normal_front = 0;     // RVA_CONST_NORMAL_FRONT
    std::uint64_t precision_back = 0;   // RVA_CONST_PRECISION_BACK
    std::uint64_t precision_front = 0;  // RVA_CONST_PRECISION_FRONT
};

// The half-gap clamps' RVAs for `build` (the build number ch_attach reads)
// from `kit_facts_path`. Throws GameMemoryError when the file cannot be read,
// names no entry for the build, or an entry lacks one of the four.
HalfGapClampRvas half_gap_clamp_rvas(const std::string& kit_facts_path, const std::string& build);

// The values in seconds the build holds at those four RVAs (each one's
// expect_s in ENGINE_HALF_GAP_CLAMPS), and how far a read may sit from one
// (HALF_GAP_CLAMP_TOLERANCE_MS, in seconds here).
struct HalfGapClampExpects {
    double normal_back_s = 0;
    double normal_front_s = 0;
    double precision_back_s = 0;
    double precision_front_s = 0;
    double tolerance_s = 0;
};

// The expected values for `build` from `kit_facts_path`. Throws
// GameMemoryError as half_gap_clamp_rvas does, or when an entry lacks an
// expect_s or the file lacks the tolerance.
HalfGapClampExpects half_gap_clamp_expects(const std::string& kit_facts_path, const std::string& build);

// The build-drift check's decision (process.check_normal_constants): the two
// normal-mode half-gap clamps read from the game, in seconds, against
// `expect`. Throws BuildMismatchError naming each one that sits farther than
// the tolerance from its expected value.
void check_normal_constants(double back_s, double front_s, const HalfGapClampExpects& expect);

// The bytes an engine object holds from its back window on: `back`, then
// `front` (engine_finder.scan_pattern). `back_at` and `front_at` are the
// object's OFF_BACK_WINDOW and OFF_FRONT_WINDOW. The scan matches one
// contiguous run, so a layout with a gap between the two windows cannot be
// searched; that throws GameMemoryError instead of scanning for the wrong
// shape.
std::string scan_pattern(const std::string& back, const std::string& front, std::uint64_t back_at,
                         std::uint64_t front_at);

// The object address of every match of `pattern` in `data`, the bytes of one
// region that starts at `base`, in the order they sit
// (engine_finder.hits_in_region). The pattern starts at the back window, so
// each object starts `back_at` before its match.
std::vector<std::uint64_t> pattern_hits(std::uint64_t base, std::string_view data, std::string_view pattern,
                                        std::uint64_t back_at);

class GameMemory {
public:
    // Opens the game's process read-only by its executable name. Throws
    // GameMemoryError when no such process runs or it cannot be opened.
    GameMemory(const std::string& process_name, FieldOffsets offsets);
    ~GameMemory();
    GameMemory(const GameMemory&) = delete;
    GameMemory& operator=(const GameMemory&) = delete;

    // Which window patterns an engine search matches: every one
    // (all_patterns, sp_watch.find_engine_live's search) or the normal-mode
    // one alone (normal_pattern, play_chart.find_normal_engine's search).
    enum class Patterns { all, normal_only };

    // The live engine object's address, through the capped engine search the
    // Python ran over `which` patterns. verify_targets runs first, as the
    // Python's did before every search. The half-gap clamps it matches are
    // half_gap_clamp_rvas for the offsets' build. Throws BuildMismatchError
    // from verify_targets, EngineSearchTimeout when the search finds none
    // within `cap` (saying so with the cap's name), and GameMemoryError when
    // the build has no half-gap clamps.
    std::uint64_t find_engine(const Cap& cap, Patterns which = Patterns::all);

    // The build-drift check (process.Process.verify_targets): reads the two
    // normal-mode half-gap clamps from GameAssembly.dll at their
    // half_gap_clamp_rvas and applies check_normal_constants with
    // half_gap_clamp_expects, both for the offsets' build. Throws
    // BuildMismatchError when either is off, and GameMemoryError when the
    // build has no entry, the game has no GameAssembly.dll or a read is short.
    void verify_targets() const;

    // The window pattern a normal-mode engine holds (engine_finder's
    // normal_pattern), and every pattern find_engine searches with
    // Patterns::all: normal mode,
    // then the precision pair in both orders (all_patterns). Each is
    // scan_pattern of the half-gap clamps read from GameAssembly.dll at
    // half_gap_clamp_rvas for the offsets' build. Throws GameMemoryError as
    // scan_pattern and half_gap_clamp_rvas do, when the game has no
    // GameAssembly.dll, or on a short read of a constant.
    std::string normal_pattern() const;
    std::vector<std::string> all_patterns() const;

    // Every object address whose bytes hold `pattern`, in the game's
    // committed writable memory, in scan order (engine_finder's
    // scan_for_engine). Objects inside GameAssembly.dll are kept, as the
    // Python's scan kept them; find_engine drops those itself. A region the
    // read cannot get is skipped. The region size bounds are run_limits.json's
    // ENGINE_REGION_MIN_BYTES and ENGINE_REGION_MAX_BYTES.
    std::vector<std::uint64_t> scan_for_engine(const std::string& pattern) const;

    // Whether the engine-shaped object at `address` holds a hit window
    // (engine_finder's holds_a_window): its total window is not below
    // run_limits.json's ENGINE_EMPTY_WINDOW_S. One that does not is an empty
    // or freed object, not a live engine. Throws GameMemoryError when the
    // object cannot be read.
    bool holds_a_window(std::uint64_t address) const;

    // Reads from the engine `find_engine` found, or from `engine` when given.
    // Throws GameMemoryError before find_engine ran or on a short read of the
    // engine; a failed walk to the clock object only leaves its fields NaN.
    void use_engine(std::uint64_t engine);
    SpRead sp_read() const;

    // The engine's dynamics threshold (OFF_DYN_THRESHOLD): the velocity at or
    // above which the game counts a pad hit as more than a ghost. The play
    // tools need it to press a ghost.
    std::uint32_t dyn_threshold() const;  // u32, as EngineModel read it

    // The raw read beneath the others: `size` bytes at `address` into `out`.
    // Throws GameMemoryError on a short or refused read.
    void read_bytes(std::uint64_t address, void* out, std::size_t size) const;

    const FieldOffsets& offsets() const { return offsets_; }

private:
    template <class T>
    T field(const char* name) const;

    // GameAssembly.dll's load address in the game. Throws GameMemoryError
    // when the game has none loaded.
    std::uint64_t module_base() const;
    // The window patterns: normal mode only, or all of them.
    std::vector<std::string> patterns(bool all) const;
    // scan_for_engine and holds_a_window with their limits already read, so
    // find_engine reads run_limits.json once per search.
    std::vector<std::uint64_t> scan_hits(const std::string& pattern, std::uint64_t back_at, std::uint64_t region_min,
                                         std::uint64_t region_max) const;
    bool holds_a_window(std::uint64_t address, std::uint64_t total_at, double empty_window_s) const;

    void* process_ = nullptr;  // the Windows HANDLE, opened read-only
    FieldOffsets offsets_;
    std::optional<std::uint64_t> engine_;
};

}  // namespace ch_host
