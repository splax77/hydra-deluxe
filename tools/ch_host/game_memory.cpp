#include "game_memory.h"

#include "core/winstr.h"

#include <cstring>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <vector>

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <tlhelp32.h>

namespace ch_host {

namespace {

std::vector<std::string> split_tabs(const std::string& line) {
    std::vector<std::string> cols;
    std::string::size_type start = 0;
    while (true) {
        auto tab = line.find('\t', start);
        cols.push_back(line.substr(start, tab - start));
        if (tab == std::string::npos) break;
        start = tab + 1;
    }
    return cols;
}

// The facts table's columns, as dump_facts.py --tsv writes a field row: the
// build, the kind, the type's index, the type's name, the field's name, the
// method RVA (empty for a field), the field offset and the constant name.
constexpr std::size_t kColBuild = 0;
constexpr std::size_t kColKind = 1;
constexpr std::size_t kColOffset = 6;
constexpr std::size_t kColName = 7;

}  // namespace

FieldOffsets FieldOffsets::load(const std::string& table_path, const std::string& build) {
    std::ifstream in(hydra::os_path(std::filesystem::u8path(table_path)), std::ios::binary);
    if (!in) throw GameMemoryError("cannot read the facts table " + table_path);
    FieldOffsets result;
    std::string line;
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty() || line[0] == '#') continue;
        auto cols = split_tabs(line);
        if (cols.size() <= kColName) continue;
        if (cols[kColBuild] != build || cols[kColKind] != "field") continue;
        if (cols[kColName].empty() || cols[kColOffset].empty()) continue;
        try {
            result.offsets_[cols[kColName]] = std::stoull(cols[kColOffset], nullptr, 0);
        } catch (const std::exception&) {
            throw GameMemoryError("the facts table " + table_path + " has an offset that is not a number for " +
                                  cols[kColName] + ": " + cols[kColOffset]);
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

GameMemory::GameMemory(const std::string& process_name, FieldOffsets offsets) : offsets_(std::move(offsets)) {
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) throw GameMemoryError("cannot list the running processes");
    PROCESSENTRY32W entry{};
    entry.dwSize = sizeof(entry);
    std::wstring wanted(process_name.begin(), process_name.end());
    DWORD pid = 0;
    for (BOOL ok = Process32FirstW(snap, &entry); ok; ok = Process32NextW(snap, &entry)) {
        if (_wcsicmp(entry.szExeFile, wanted.c_str()) == 0) {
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

std::uint64_t GameMemory::find_engine(const Cap& cap) {
    // Not ported yet: the Python's capped engine search (sp_watch.find_engine_live).
    throw GameMemoryError("the engine search is not ported to the host yet (cap " + cap.name + ")");
}

void GameMemory::use_engine(std::uint64_t engine) { engine_ = engine; }

template <class T>
T GameMemory::field(const char* name) const {
    if (!engine_) throw GameMemoryError("no engine found yet; the engine search runs first");
    T value{};
    read_bytes(*engine_ + offsets_.at(name), &value, sizeof(value));
    return value;
}

SpRead GameMemory::sp_read() const {
    SpRead r;
    r.clock_s = field<double>("OFF_SONG_CLOCK");
    r.score = field<std::uint32_t>("OFF_SCORE");
    r.flags = field<std::uint32_t>("OFF_FLAGS");
    r.sp_amount = field<std::uint64_t>("OFF_SP_AMOUNT");
    r.sp_max = field<std::uint64_t>("OFF_SP_MAX");
    r.sp_half = field<std::uint64_t>("OFF_SP_HALF");
    r.sp_active = field<std::uint8_t>("OFF_SP_ACTIVE");
    r.sp_multiplier = field<std::uint8_t>("OFF_SP_MULTIPLIER");
    r.sp_end_time_s = field<double>("OFF_SP_END_TIME");
    r.sp_overflow = field<std::uint32_t>("OFF_SP_OVERFLOW");
    return r;
}

std::uint32_t GameMemory::dyn_threshold() const { return field<std::uint32_t>("OFF_DYN_THRESHOLD"); }

}  // namespace ch_host
