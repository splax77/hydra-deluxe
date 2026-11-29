// Reads Clone Hero's memory raw, from outside the game, for the Star Power
// watch, ch_snapshot and the play tools' dynamics threshold.
//
// It is the C++ home of what the Python did through ch_probe's EngineModel:
// open the game read-only, find the live engine object with a capped search,
// and read its fields with ReadProcessMemory. Nothing here writes to the game
// or loads code into it.
//
// Every field offset is read by its constant name from the Clone Hero facts
// table (docs/clone-hero/code/facts-<build>.tsv, the table dump_facts.py
// writes), for the build ch_attach read. No offset is typed in this file or
// its .cpp. A name the table lacks refuses, naming it.

#pragma once

#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>

#include "waits.h"

namespace ch_host {

// The game could not be opened or read: no process, access refused, a read
// that came back short, or a field the facts table does not name. The text
// says which, in the tool's words.
class GameMemoryError : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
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
// from tools/ch_probe/engine.py's Snapshot. The engine's fields come from one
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
    // walk on docs/clone-hero/03-timing.md, TM-47 (engine.py's clock_block).
    // NaN when a pointer on the way is null or a read fails, so losing them
    // never ends a watch.
    double audio_s;  // #707+0x20 in the facts table
    double raw_s;    // #707+0x38
    double corr_s;   // #707+0x18, a float
    SpRead();
};

// The RVAs in GameAssembly.dll of the four hit-window constants the engine
// search matches, for one build: kit_facts.json's ENGINE_WINDOW_CONSTANTS.
struct WindowConstantRvas {
    std::uint64_t normal_back = 0;      // RVA_CONST_NORMAL_BACK
    std::uint64_t normal_front = 0;     // RVA_CONST_NORMAL_FRONT
    std::uint64_t precision_back = 0;   // RVA_CONST_PRECISION_BACK
    std::uint64_t precision_front = 0;  // RVA_CONST_PRECISION_FRONT
};

// The window constants' RVAs for `build` (the build number ch_attach reads)
// from `kit_facts_path`. Throws GameMemoryError when the file cannot be read,
// names no entry for the build, or an entry lacks one of the four.
WindowConstantRvas window_constant_rvas(const std::string& kit_facts_path, const std::string& build);

class GameMemory {
public:
    // Opens the game's process read-only by its executable name. Throws
    // GameMemoryError when no such process runs or it cannot be opened.
    GameMemory(const std::string& process_name, FieldOffsets offsets);
    ~GameMemory();
    GameMemory(const GameMemory&) = delete;
    GameMemory& operator=(const GameMemory&) = delete;

    // The live engine object's address, through the capped engine search the
    // Python ran (sp_watch.find_engine_live). The window constants it matches
    // are window_constant_rvas for the offsets' build. Throws GameMemoryError
    // when the build has none, or the search finds none within `cap`, saying
    // so with the cap's name.
    std::uint64_t find_engine(const Cap& cap);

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

    void* process_ = nullptr;  // the Windows HANDLE, opened read-only
    FieldOffsets offsets_;
    std::optional<std::uint64_t> engine_;
};

}  // namespace ch_host
