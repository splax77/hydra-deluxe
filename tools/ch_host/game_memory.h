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
    // Reads every `field` row of `table_path` whose build column is `build`.
    // Throws GameMemoryError when the file cannot be read or holds no row for
    // the build.
    static FieldOffsets load(const std::string& table_path, const std::string& build);

    // The offset named `name`. Throws GameMemoryError naming it when the
    // table has no such row.
    std::uint64_t at(const std::string& name) const;

private:
    std::map<std::string, std::uint64_t> offsets_;
};

// One read of the engine's Star Power fields, as the game holds them. The
// host prints them as read and compares nothing (plan task H2).
struct SpRead {
    double clock_s = 0;          // OFF_SONG_CLOCK
    std::uint32_t score = 0;     // OFF_SCORE, read as u32 as EngineModel.snapshot did
    std::uint32_t flags = 0;     // OFF_FLAGS
    std::uint64_t sp_amount = 0; // OFF_SP_AMOUNT
    std::uint64_t sp_max = 0;    // OFF_SP_MAX
    std::uint64_t sp_half = 0;   // OFF_SP_HALF, the game's own half field
    std::uint8_t sp_active = 0;  // OFF_SP_ACTIVE
    std::uint8_t sp_multiplier = 0;  // OFF_SP_MULTIPLIER
    double sp_end_time_s = 0;    // OFF_SP_END_TIME
    std::uint32_t sp_overflow = 0;  // OFF_SP_OVERFLOW, read as u32 as EngineModel.snapshot did
};

class GameMemory {
public:
    // Opens the game's process read-only by its executable name. Throws
    // GameMemoryError when no such process runs or it cannot be opened.
    GameMemory(const std::string& process_name, FieldOffsets offsets);
    ~GameMemory();
    GameMemory(const GameMemory&) = delete;
    GameMemory& operator=(const GameMemory&) = delete;

    // The live engine object's address, through the capped engine search the
    // Python ran (sp_watch.find_engine_live). Throws GameMemoryError when the
    // search finds none within `cap`, saying so with the cap's name.
    std::uint64_t find_engine(const Cap& cap);

    // Reads from the engine `find_engine` found, or from `engine` when given.
    // Throws GameMemoryError before find_engine ran or on a short read.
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
