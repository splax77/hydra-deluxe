#include "game_memory.h"

#include "core/winstr.h"
#include "json.hpp"
#include "play_message.h"
#include "run_limits.h"
#include "table.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstring>
#include <string.h>
#include <limits>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string_view>
#include <vector>

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <tlhelp32.h>

namespace ch_host {

FieldOffsets FieldOffsets::load(const std::string& table_path, const std::string& build) {
    ch_facts::FactsTable table;
    try {
        table = ch_facts::read_table(table_path);
    } catch (const std::exception& e) {
        throw GameMemoryError(e.what());
    }
    FieldOffsets result;
    result.build_ = build;
    for (const ch_facts::TableRow& row : table.rows) {
        if (row.build != build || row.kind != "field") continue;
        if (row.cited.empty() || row.offset.empty()) continue;
        try {
            result.offsets_[row.cited] = std::stoull(row.offset, nullptr, 0);
        } catch (const std::exception&) {
            throw GameMemoryError("the facts table " + table_path + " has an offset that is not a number for " +
                                  row.cited + ": " + row.offset);
        }
    }
    if (result.offsets_.empty())
        throw GameMemoryError("the facts table " + table_path + " has no field row for build " + build);
    return result;
}

std::uint64_t FieldOffsets::at(const std::string& name) const {
    auto it = offsets_.find(name);
    if (it == offsets_.end()) throw GameMemoryError("the facts table names no field " + name);
    return it->second;
}

SpRead::SpRead()
    : audio_s(std::numeric_limits<double>::quiet_NaN()),
      raw_s(std::numeric_limits<double>::quiet_NaN()),
      corr_s(std::numeric_limits<double>::quiet_NaN()) {}

namespace {

constexpr const char* kClampFact = "ENGINE_HALF_GAP_CLAMPS";
constexpr const char* kToleranceFact = "HALF_GAP_CLAMP_TOLERANCE_MS";

nlohmann::json read_kit_facts(const std::string& kit_facts_path) {
    try {
        return read_json(kit_facts_path);
    } catch (const std::exception& e) {
        throw GameMemoryError(std::string("the engine search needs the half-gap clamps: ") + e.what());
    }
}

// The ENGINE_HALF_GAP_CLAMPS entry for `build` in `facts`, read from
// `kit_facts_path`.
const nlohmann::json& window_entry(const nlohmann::json& facts, const std::string& kit_facts_path,
                                   const std::string& build) {
    const nlohmann::json* by_build = nullptr;
    if (facts.contains("facts") && facts["facts"].contains(kClampFact) &&
        facts["facts"][kClampFact].contains("value"))
        by_build = &facts["facts"][kClampFact]["value"];
    if (by_build == nullptr || !by_build->is_object() || !by_build->contains(build)) {
        throw GameMemoryError(std::string("the engine search needs the half-gap clamps' RVAs, and ") +
                              kit_facts_path + " has no " + kClampFact + " entry for build " + build);
    }
    return (*by_build)[build];
}

}  // namespace

HalfGapClampExpects half_gap_clamp_expects(const std::string& kit_facts_path, const std::string& build) {
    const nlohmann::json facts = read_kit_facts(kit_facts_path);
    const nlohmann::json& entry = window_entry(facts, kit_facts_path, build);
    auto expect = [&](const char* name) -> double {
        if (!entry.contains(name) || !entry[name].contains("expect_s") || !entry[name]["expect_s"].is_number())
            throw GameMemoryError(std::string(kClampFact) + " for build " + build + " in " + kit_facts_path +
                                  " has no expect_s for " + name);
        return entry[name]["expect_s"].get<double>();
    };
    HalfGapClampExpects e;
    e.normal_back_s = expect("RVA_CONST_NORMAL_BACK");
    e.normal_front_s = expect("RVA_CONST_NORMAL_FRONT");
    e.precision_back_s = expect("RVA_CONST_PRECISION_BACK");
    e.precision_front_s = expect("RVA_CONST_PRECISION_FRONT");
    if (!facts["facts"].contains(kToleranceFact) || !facts["facts"][kToleranceFact].contains("value") ||
        !facts["facts"][kToleranceFact]["value"].is_number())
        throw GameMemoryError(kit_facts_path + " has no " + kToleranceFact +
                              ", so the build-drift check cannot say how close a half-gap clamp must be");
    constexpr double kMsPerS = 1000.0;
    e.tolerance_s = facts["facts"][kToleranceFact]["value"].get<double>() / kMsPerS;
    return e;
}

void check_normal_constants(double back_s, double front_s, const HalfGapClampExpects& expect) {
    std::vector<std::string> problems;
    auto check = [&](const char* side, double read_s, double expect_s) {
        const double off = std::abs(read_s - expect_s);
        if (off <= expect.tolerance_s) return;
        std::ostringstream text;
        text.precision(6);
        text << std::fixed << side << " window read " << read_s << " s, expected ";
        text.unsetf(std::ios::floatfield);
        text << expect_s << " s (off by " << std::fixed << off << ")";
        problems.push_back(text.str());
    };
    check("back", back_s, expect.normal_back_s);
    check("front", front_s, expect.normal_front_s);
    if (problems.empty()) return;
    std::string details;
    for (const std::string& p : problems) details += (details.empty() ? "" : "; ") + p;
    throw BuildMismatchError(
        "address pipeline check failed -- the running build does not match the addresses in kit_facts.json's " +
        std::string(kClampFact) +
        ". This usually means Clone Hero updated. Re-run Ghidra and update those RVAs. Details: " + details);
}

HalfGapClampRvas half_gap_clamp_rvas(const std::string& kit_facts_path, const std::string& build) {
    constexpr const char* kFact = kClampFact;
    const nlohmann::json facts = read_kit_facts(kit_facts_path);
    const nlohmann::json& entry = window_entry(facts, kit_facts_path, build);
    auto rva = [&](const char* name) -> std::uint64_t {
        if (!entry.contains(name) || !entry[name].contains("rva") || !entry[name]["rva"].is_string())
            throw GameMemoryError(std::string(kFact) + " for build " + build + " in " + kit_facts_path +
                                  " has no rva for " + name);
        const std::string text = entry[name]["rva"].get<std::string>();
        try {
            std::size_t used = 0;
            const std::uint64_t v = std::stoull(text, &used, 0);
            if (used != text.size()) throw std::invalid_argument(text);
            return v;
        } catch (const std::exception&) {
            throw GameMemoryError(std::string(kFact) + " for build " + build + ": the rva of " + name + " is " +
                                  text + ", not a number");
        }
    };
    HalfGapClampRvas r;
    r.normal_back = rva("RVA_CONST_NORMAL_BACK");
    r.normal_front = rva("RVA_CONST_NORMAL_FRONT");
    r.precision_back = rva("RVA_CONST_PRECISION_BACK");
    r.precision_front = rva("RVA_CONST_PRECISION_FRONT");
    return r;
}

GameMemory::GameMemory(const std::string& process_name, FieldOffsets offsets) : offsets_(std::move(offsets)) {
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) throw GameMemoryError("cannot list the running processes");
    PROCESSENTRY32W entry{};
    entry.dwSize = sizeof(entry);
    DWORD pid = 0;
    for (BOOL ok = Process32FirstW(snap, &entry); ok; ok = Process32NextW(snap, &entry)) {
        if (_stricmp(hydra::wide_to_utf8(entry.szExeFile).c_str(), process_name.c_str()) == 0) {
            pid = entry.th32ProcessID;
            break;
        }
    }
    CloseHandle(snap);
    if (pid == 0) throw GameMemoryError("no process " + process_name + " is running");
    process_ = OpenProcess(PROCESS_VM_READ | PROCESS_QUERY_INFORMATION, FALSE, pid);
    if (process_ == nullptr)
        throw GameMemoryError("cannot open " + process_name + " to read it (error " +
                              std::to_string(GetLastError()) + ")");
}

GameMemory::~GameMemory() {
    if (process_ != nullptr) CloseHandle(static_cast<HANDLE>(process_));
}

void GameMemory::read_bytes(std::uint64_t address, void* out, std::size_t size) const {
    SIZE_T got = 0;
    if (!ReadProcessMemory(static_cast<HANDLE>(process_), reinterpret_cast<LPCVOID>(address), out, size, &got) ||
        got != size) {
        std::ostringstream text;
        text << "a read of " << size << " bytes at 0x" << std::hex << address << " came back short";
        throw GameMemoryError(text.str());
    }
}

std::string scan_pattern(const std::string& back, const std::string& front, std::uint64_t back_at,
                         std::uint64_t front_at) {
    if (front_at < back_at || front_at - back_at != back.size()) {
        throw GameMemoryError("the front window sits " + std::to_string(front_at - back_at) +
                              " bytes after the back window, not right after its " + std::to_string(back.size()) +
                              " bytes; the scan matches one contiguous run and cannot search this layout");
    }
    return back + front;
}

std::vector<std::uint64_t> pattern_hits(std::uint64_t base, std::string_view data, std::string_view pattern,
                                        std::uint64_t back_at) {
    std::vector<std::uint64_t> hits;
    if (pattern.empty()) return hits;
    for (auto pos = data.find(pattern); pos != std::string_view::npos; pos = data.find(pattern, pos + 1))
        hits.push_back(base + pos - back_at);
    return hits;
}

std::uint64_t GameMemory::module_base() const {
    // The module the RVAs are offsets into (constants.py's (removed; git show b205e16ed:tools/ch_probe/constants.py) MODULE_NAME).
    const DWORD pid = GetProcessId(static_cast<HANDLE>(process_));
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE | TH32CS_SNAPMODULE32, pid);
    if (snap == INVALID_HANDLE_VALUE) throw GameMemoryError("cannot list the game's modules");
    MODULEENTRY32W dll{};
    dll.dwSize = sizeof(dll);
    std::uint64_t base = 0;
    for (BOOL ok = Module32FirstW(snap, &dll); ok; ok = Module32NextW(snap, &dll)) {
        if (_wcsicmp(dll.szModule, L"GameAssembly.dll") == 0) {
            base = reinterpret_cast<std::uint64_t>(dll.modBaseAddr);
            break;
        }
    }
    CloseHandle(snap);
    if (base == 0) throw GameMemoryError("the game has no GameAssembly.dll loaded");
    return base;
}

std::vector<std::string> GameMemory::patterns(bool all) const {
    const std::uint64_t back_at = offsets_.at("OFF_BACK_WINDOW");
    const std::uint64_t front_at = offsets_.at("OFF_FRONT_WINDOW");
    constexpr std::size_t kWindowBytes = sizeof(double);
    // The layout check runs before any read, so a layout the scan cannot
    // search is what refuses, whatever else is missing.
    scan_pattern(std::string(kWindowBytes, '\0'), std::string(kWindowBytes, '\0'), back_at, front_at);

    // The half-gap clamps' RVAs in GameAssembly.dll for this build.
    const HalfGapClampRvas rvas = half_gap_clamp_rvas(kit_facts_path(), offsets_.build());
    const std::uint64_t base = module_base();
    auto raw = [&](std::uint64_t rva) {
        std::string bytes(kWindowBytes, '\0');
        read_bytes(base + rva, bytes.data(), bytes.size());
        return bytes;
    };
    std::vector<std::string> out;
    out.push_back(scan_pattern(raw(rvas.normal_back), raw(rvas.normal_front), back_at, front_at));
    if (!all) return out;
    // The precision pair in both orders, because the precision labels are
    // not confirmed live (engine_finder.all_patterns).
    const std::string p1 = raw(rvas.precision_back);
    const std::string p2 = raw(rvas.precision_front);
    out.push_back(scan_pattern(p1, p2, back_at, front_at));
    out.push_back(scan_pattern(p2, p1, back_at, front_at));
    return out;
}

void GameMemory::verify_targets() const {
    const HalfGapClampRvas rvas = half_gap_clamp_rvas(kit_facts_path(), offsets_.build());
    const HalfGapClampExpects expect = half_gap_clamp_expects(kit_facts_path(), offsets_.build());
    const std::uint64_t base = module_base();
    double back_s = 0;
    double front_s = 0;
    read_bytes(base + rvas.normal_back, &back_s, sizeof(back_s));
    read_bytes(base + rvas.normal_front, &front_s, sizeof(front_s));
    check_normal_constants(back_s, front_s, expect);
}

std::string GameMemory::normal_pattern() const { return patterns(false).front(); }

std::vector<std::string> GameMemory::all_patterns() const { return patterns(true); }

std::vector<std::uint64_t> GameMemory::scan_for_engine(const std::string& pattern) const {
    const ch_machine::RunLimits limits = ch_machine::RunLimits::load(run_limits_path());
    return scan_hits(pattern, offsets_.at("OFF_BACK_WINDOW"),
                     static_cast<std::uint64_t>(limits.whole("ENGINE_REGION_MIN_BYTES")),
                     static_cast<std::uint64_t>(limits.whole("ENGINE_REGION_MAX_BYTES")));
}

std::vector<std::uint64_t> GameMemory::scan_hits(const std::string& pattern, std::uint64_t back_at,
                                                 std::uint64_t region_min, std::uint64_t region_max) const {
    // The highest address a program may hold, as Windows reports it.
    SYSTEM_INFO system{};
    GetSystemInfo(&system);
    const auto user_limit = reinterpret_cast<std::uint64_t>(system.lpMaximumApplicationAddress);
    std::vector<std::uint64_t> hits;
    std::uint64_t address = 0;
    MEMORY_BASIC_INFORMATION mbi{};
    std::vector<char> data;
    while (address < user_limit &&
           VirtualQueryEx(static_cast<HANDLE>(process_), reinterpret_cast<LPCVOID>(address), &mbi, sizeof(mbi)) !=
               0) {
        const DWORD p = mbi.Protect;
        const bool rw =
            p == PAGE_READWRITE || p == PAGE_WRITECOPY || p == PAGE_EXECUTE_READWRITE || p == PAGE_EXECUTE_WRITECOPY;
        const auto base = reinterpret_cast<std::uint64_t>(mbi.BaseAddress);
        const std::uint64_t size = mbi.RegionSize;
        if (mbi.State == MEM_COMMIT && rw && size >= region_min && size <= region_max) {
            data.resize(static_cast<std::size_t>(size));
            SIZE_T got = 0;
            if (ReadProcessMemory(static_cast<HANDLE>(process_), mbi.BaseAddress, data.data(), data.size(), &got) &&
                got == data.size()) {
                const std::vector<std::uint64_t> found =
                    pattern_hits(base, std::string_view(data.data(), data.size()), pattern, back_at);
                hits.insert(hits.end(), found.begin(), found.end());
            }
        }
        const std::uint64_t next = base + size;
        if (next <= address) break;
        address = next;
    }
    return hits;
}

bool GameMemory::holds_a_window(std::uint64_t address) const {
    const ch_machine::RunLimits limits = ch_machine::RunLimits::load(run_limits_path());
    return holds_a_window(address, offsets_.at("OFF_TOTAL_WINDOW"), limits.seconds("ENGINE_EMPTY_WINDOW_S"));
}

bool GameMemory::holds_a_window(std::uint64_t address, std::uint64_t total_at, double empty_window_s) const {
    double total = 0;
    read_bytes(address + total_at, &total, sizeof(total));
    return total >= empty_window_s;
}

// The capped engine search, ported from tools/ch_probe/engine_finder.py (removed; git show b205e16ed:tools/ch_probe/engine_finder.py)
// (find_live_engine_capped, over all_patterns as sp_watch.find_engine_live
// ran it or over normal_pattern alone as play_chart.find_normal_engine did).
// The engine object keeps copies of the two half-gap clamps side by side
// at OFF_BACK_WINDOW and OFF_FRONT_WINDOW, so every match of those bytes in
// the game's writable memory is an engine-shaped object. Clone Hero leaves old
// engines on the heap after a restart, frozen at their last clock, so the live
// one is the first candidate whose song clock moves between two reads.
std::uint64_t GameMemory::find_engine(const Cap& search_cap, Patterns which) {
    // The build-drift check, before anything is read by the RVAs it vouches for.
    verify_targets();
    const ch_machine::RunLimits limits = ch_machine::RunLimits::load(run_limits_path());
    const Cap reread_gap = cap("ENGINE_REREAD_GAP_S");
    const Cap retry_pause = cap("ENGINE_RETRY_PAUSE_S");
    const double empty_window_s = limits.seconds("ENGINE_EMPTY_WINDOW_S");
    const double clock_moved_s = limits.seconds("ENGINE_CLOCK_MOVED_S");
    const auto module_span = static_cast<std::uint64_t>(limits.whole("ENGINE_MODULE_SPAN"));
    const auto region_min = static_cast<std::uint64_t>(limits.whole("ENGINE_REGION_MIN_BYTES"));
    const auto region_max = static_cast<std::uint64_t>(limits.whole("ENGINE_REGION_MAX_BYTES"));

    const std::uint64_t back_at = offsets_.at("OFF_BACK_WINDOW");
    const std::uint64_t total_at = offsets_.at("OFF_TOTAL_WINDOW");
    const std::uint64_t clock_at = offsets_.at("OFF_SONG_CLOCK");

    const std::vector<std::string> searched = patterns(which == Patterns::all);
    const std::uint64_t module_start = module_base();

    auto read_double = [&](std::uint64_t address, double* out) {
        SIZE_T got = 0;
        return ReadProcessMemory(static_cast<HANDLE>(process_), reinterpret_cast<LPCVOID>(address), out,
                                 sizeof(double), &got) &&
               got == sizeof(double);
    };

    const auto started = std::chrono::steady_clock::now();
    const std::uint64_t module_end = module_start + module_span;
    while (true) {
        std::vector<std::uint64_t> candidates;  // in scan order, so scan order decides ties
        for (const std::string& pattern : searched) {
            for (std::uint64_t hit : scan_hits(pattern, back_at, region_min, region_max)) {
                const bool in_module = module_start <= hit && hit < module_end;
                if (!in_module && std::find(candidates.begin(), candidates.end(), hit) == candidates.end())
                    candidates.push_back(hit);
            }
        }

        std::vector<std::pair<std::uint64_t, double>> first;
        for (std::uint64_t e : candidates) {
            double clock = 0;
            try {
                if (!holds_a_window(e, total_at, empty_window_s)) continue;
            } catch (const GameMemoryError&) {
                continue;  // an unreadable candidate
            }
            if (read_double(e + clock_at, &clock)) first.emplace_back(e, clock);
        }

        wait_capped(reread_gap, [] { return false; });

        for (const auto& [e, c0] : first) {
            double c1 = 0;
            if (!read_double(e + clock_at, &c1)) continue;
            if (std::abs(c1 - c0) > clock_moved_s) {
                engine_ = e;
                return e;
            }
        }

        const double waited = std::chrono::duration<double>(std::chrono::steady_clock::now() - started).count();
        if (waited >= search_cap.seconds) {
            std::ostringstream text;
            text << "no song's clock moved within " << search_cap.name << " (" << search_cap.seconds
                 << " s), so the engine search found no live engine";
            throw EngineSearchTimeout(text.str());
        }
        wait_capped(retry_pause, [] { return false; });
    }
}

void GameMemory::use_engine(std::uint64_t engine) { engine_ = engine; }

template <class T>
T GameMemory::field(const char* name) const {
    if (!engine_) throw GameMemoryError("no engine found yet; the engine search runs first");
    T value{};
    read_bytes(*engine_ + offsets_.at(name), &value, sizeof(value));
    return value;
}

namespace {

// A block of bytes read in one go, and the fields decoded from it by offset.
struct Block {
    std::vector<unsigned char> bytes;
    template <class T>
    T at(std::uint64_t offset) const {
        T value{};
        std::memcpy(&value, bytes.data() + offset, sizeof(value));
        return value;
    }
};

// The bytes from 0 to the end of the furthest of `fields` (offset, width).
std::size_t block_size(std::initializer_list<std::pair<std::uint64_t, std::size_t>> fields) {
    std::uint64_t last = 0;
    for (const auto& [offset, width] : fields) last = std::max<std::uint64_t>(last, offset + width);
    return static_cast<std::size_t>(last);
}

}  // namespace

// Ported from EngineModel.snapshot and decode_snapshot in
// tools/ch_probe/engine.py (removed; git show b205e16ed:tools/ch_probe/engine.py): every watched engine field from one read of the
// object, so the values belong to the same frame, then the clock object's
// fields from the walk clock_block makes.
SpRead GameMemory::sp_read() const {
    if (!engine_) throw GameMemoryError("no engine found yet; the engine search runs first");
    const std::uint64_t clock_at = offsets_.at("OFF_SONG_CLOCK");
    const std::uint64_t score_at = offsets_.at("OFF_SCORE");
    const std::uint64_t round_start_at = offsets_.at("OFF_ROUND_START");
    const std::uint64_t flags_at = offsets_.at("OFF_FLAGS");
    const std::uint64_t amount_at = offsets_.at("OFF_SP_AMOUNT");
    const std::uint64_t max_at = offsets_.at("OFF_SP_MAX");
    const std::uint64_t half_at = offsets_.at("OFF_SP_HALF");
    const std::uint64_t active_at = offsets_.at("OFF_SP_ACTIVE");
    const std::uint64_t mult_at = offsets_.at("OFF_SP_MULTIPLIER");
    const std::uint64_t end_at = offsets_.at("OFF_SP_END_TIME");
    const std::uint64_t overflow_at = offsets_.at("OFF_SP_OVERFLOW");
    const std::uint64_t listener_at = offsets_.at("OFF_ENGINE_LISTENER");

    Block engine;
    engine.bytes.resize(block_size({{clock_at, sizeof(double)},
                                    {score_at, sizeof(std::uint32_t)},
                                    {round_start_at, sizeof(double)},
                                    {flags_at, sizeof(std::uint32_t)},
                                    {amount_at, sizeof(std::uint64_t)},
                                    {max_at, sizeof(std::uint64_t)},
                                    {half_at, sizeof(std::uint64_t)},
                                    {active_at, sizeof(std::uint32_t)},
                                    {mult_at, sizeof(std::uint32_t)},
                                    {end_at, sizeof(double)},
                                    {overflow_at, sizeof(std::uint32_t)},
                                    {listener_at, sizeof(std::uint64_t)}}));
    read_bytes(*engine_, engine.bytes.data(), engine.bytes.size());

    SpRead r;
    r.clock_s = engine.at<double>(clock_at);
    r.score = engine.at<std::uint32_t>(score_at);
    r.round_start_s = engine.at<double>(round_start_at);
    r.flags = engine.at<std::uint32_t>(flags_at);
    r.sp_amount_u32 = engine.at<std::uint32_t>(amount_at);
    r.sp_amount_u64 = engine.at<std::uint64_t>(amount_at);
    r.sp_max_u32 = engine.at<std::uint32_t>(max_at);
    r.sp_max_u64 = engine.at<std::uint64_t>(max_at);
    r.sp_half_u64 = engine.at<std::uint64_t>(half_at);
    r.sp_active_byte = engine.at<std::uint8_t>(active_at);
    r.sp_active_u32 = engine.at<std::uint32_t>(active_at);
    r.sp_mult_byte = engine.at<std::uint8_t>(mult_at);
    r.sp_mult_u32 = engine.at<std::uint32_t>(mult_at);
    r.sp_end_s = engine.at<double>(end_at);
    r.sp_overflow_u32 = engine.at<std::uint32_t>(overflow_at);

    // The walk on docs/clone-hero/03-timing.md, TM-47: the engine's listener
    // (the drums player), its BasePlayer.gameManager, that manager's
    // GameManager.sync (the clock object, class #707). Walked on every read,
    // so a clock the game replaces is never read stale. A null pointer or a
    // failed read leaves the three fields NaN, as clock_block did; a name the
    // facts table lacks still refuses, as every other field does.
    const std::uint64_t player_manager = offsets_.at("BasePlayer.gameManager");
    const std::uint64_t manager_clock = offsets_.at("GameManager.sync");
    const std::uint64_t corr_at = offsets_.at("#707+0x18");
    const std::uint64_t audio_at = offsets_.at("#707+0x20");
    const std::uint64_t raw_at = offsets_.at("#707+0x38");
    try {
        const std::uint64_t player = engine.at<std::uint64_t>(listener_at);
        if (player == 0) return r;
        std::uint64_t manager = 0;
        read_bytes(player + player_manager, &manager, sizeof(manager));
        if (manager == 0) return r;
        std::uint64_t clock_object = 0;
        read_bytes(manager + manager_clock, &clock_object, sizeof(clock_object));
        if (clock_object == 0) return r;
        Block block;
        block.bytes.resize(
            block_size({{corr_at, sizeof(float)}, {audio_at, sizeof(double)}, {raw_at, sizeof(double)}}));
        read_bytes(clock_object, block.bytes.data(), block.bytes.size());
        r.audio_s = block.at<double>(audio_at);
        r.raw_s = block.at<double>(raw_at);
        r.corr_s = static_cast<double>(block.at<float>(corr_at));
    } catch (const GameMemoryError&) {
        // The watch goes on without the clock object's fields.
    }
    return r;
}

std::uint32_t GameMemory::dyn_threshold() const { return field<std::uint32_t>("OFF_DYN_THRESHOLD"); }

}  // namespace ch_host
