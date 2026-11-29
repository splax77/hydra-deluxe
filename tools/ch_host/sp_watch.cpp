// The Star Power tools: ch_sp_watch_start, ch_sp, ch_sp_watch_status,
// ch_sp_between, ch_sp_watch_stop and ch_sp_compare, ported from
// tools/ch_mcp/sp_tools.py (removed; git show b205e16ed:tools/ch_mcp/sp_tools.py). sp_watch.h says what a row is and what the host
// prints.
//
// The watch runs on its own thread and never takes the tools' lock, so a
// tool holding the lock never waits on it. ch_sp prints the latest read the
// thread made, so it never reads the game from a second thread and never
// waits on the engine search.

#include "sp_watch.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <limits>
#include <map>
#include <memory>
#include <mutex>
#include <thread>

#include "app/activation_number.h"
#include "core/winstr.h"
#include "csv_text.h"
#include "game_files.h"
#include "json.hpp"
#include "play_tools.h"
#include "read_tools.h"
#include "run_limits.h"
#include "run_state.h"
#include "tools.h"
#include "waits.h"
#include "watch_activations.h"

namespace ch_host::sp {

using nlohmann::json;

namespace {

constexpr double kMsPerS = 1000.0;  // seconds (the game's unit) to ms
double ms_of(const WatchRow& row) { return row.clock_s * kMsPerS; }
std::string ms_text_s(double s) { return format_ms(s * kMsPerS); }

std::string g_text(double v) {
    char buf[64];
    std::snprintf(buf, sizeof buf, "%g", v);
    return buf;
}

namespace wcol = ch_machine::watch_col;
const char* const kAmountCol = wcol::kAmount;
const char* const kMaxCol = wcol::kMax;
const char* const kHalfCol = wcol::kHalf;

std::string half_text(const WatchRow& row) {
    return row.half ? std::to_string(*row.half) : std::string("none (the watch file has no ") + kHalfCol + " column)";
}

std::uint64_t parse_uint(const std::string& cell, const std::string& path, const std::string& col) {
    try {
        std::size_t used = 0;
        const double v = std::stod(cell, &used);
        if (used != cell.size() || v < 0 || v != std::floor(v)) throw std::invalid_argument(cell);
        return static_cast<std::uint64_t>(v);
    } catch (const std::exception&) {
        throw std::runtime_error(path + ": column " + col + " holds \"" + cell + "\", not a whole number");
    }
}

double parse_real(const std::string& cell, const std::string& path, const std::string& col) {
    try {
        std::size_t used = 0;
        const double v = std::stod(cell, &used);
        if (used != cell.size()) throw std::invalid_argument(cell);
        return v;
    } catch (const std::exception&) {
        throw std::runtime_error(path + ": column " + col + " holds \"" + cell + "\", not a number");
    }
}

}  // namespace

const std::vector<std::string>& watch_columns() {
    static const std::vector<std::string> columns(std::begin(ch_machine::kWatchColumns),
                                                  std::end(ch_machine::kWatchColumns));
    return columns;
}

std::string watch_header() {
    std::string header;
    for (const std::string& col : watch_columns()) header += (header.empty() ? "" : ",") + col;
    return header;
}

WatchRow row_of(double wall_s, const SpRead& read) {
    WatchRow r;
    r.wall_s = wall_s;
    r.clock_s = read.clock_s;
    r.score = read.score;
    r.amount_u32 = read.sp_amount_u32;
    r.amount = read.sp_amount_u64;
    r.max_u32 = read.sp_max_u32;
    r.max = read.sp_max_u64;
    r.half = read.sp_half_u64;
    r.active = read.sp_active_byte;
    r.active_u32 = read.sp_active_u32;
    r.mult_byte = read.sp_mult_byte;
    r.multiplier = read.sp_mult_u32;
    r.end_s = read.sp_end_s;
    r.overflow = read.sp_overflow_u32;
    r.round_start_s = read.round_start_s;
    r.audio_s = read.audio_s;
    r.raw_s = read.raw_s;
    r.corr_s = read.corr_s;
    return r;
}

namespace {

// The row's cells after wall_s, in watch_columns order, as the CSV writes them.
std::vector<std::string> field_cells(const WatchRow& r) {
    using ch_machine::number_text;
    return {number_text(r.clock_s),
            std::to_string(r.score),
            std::to_string(r.amount_u32),
            std::to_string(r.amount),
            std::to_string(r.max_u32),
            std::to_string(r.max),
            r.half ? std::to_string(*r.half) : std::string(),
            std::to_string(r.active),
            std::to_string(r.active_u32),
            std::to_string(r.mult_byte),
            std::to_string(r.multiplier),
            number_text(r.end_s),
            std::to_string(r.overflow),
            number_text(r.round_start_s),
            number_text(r.audio_s),
            number_text(r.raw_s),
            number_text(r.corr_s)};
}

}  // namespace

bool same_fields(const WatchRow& a, const WatchRow& b) { return field_cells(a) == field_cells(b); }

std::string csv_line(const WatchRow& r) {
    std::string line = ch_machine::number_text(r.wall_s);
    for (const std::string& cell : field_cells(r)) line += "," + cell;
    return line;
}

std::vector<WatchRow> load_watch_rows(const std::string& path) {
    std::ifstream in(hydra::os_path(path));
    if (!in) throw std::runtime_error("cannot read " + path);
    std::string line;
    if (!std::getline(in, line)) throw std::runtime_error(path + " is empty");
    if (!line.empty() && line.back() == '\r') line.pop_back();
    bool whole = true;
    const std::vector<std::string> header = ch_machine::split_csv_line(line, whole);
    std::map<std::string, std::size_t> at;
    for (std::size_t i = 0; i < header.size(); ++i) at[header[i]] = i;
    // The columns an older watch file may lack (overlay_logs.py's (removed; git show b205e16ed:tools/ch_probe/experiments/overlay_logs.py) late
    // groups): the game's half and the clock object's three.
    const std::vector<std::string> late = {kHalfCol, wcol::kAudioS, wcol::kRawS, wcol::kCorrS};
    auto is_late = [&](const std::string& col) { return std::find(late.begin(), late.end(), col) != late.end(); };
    std::vector<std::string> missing;
    for (const std::string& col : watch_columns()) {
        if (!is_late(col) && !at.count(col)) missing.push_back(col);
    }
    if (!missing.empty()) {
        std::string list;
        for (const std::string& m : missing) list += (list.empty() ? "" : ", ") + m;
        throw std::runtime_error(path + " lacks the watcher columns " + list);
    }
    const bool has_half = at.count(kHalfCol) > 0;
    std::vector<WatchRow> rows;
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty()) continue;
        const std::vector<std::string> cells = ch_machine::split_csv_line(line, whole);
        auto cell = [&](const std::string& col) -> const std::string& {
            const std::size_t i = at.at(col);
            if (i >= cells.size()) throw std::runtime_error(path + ": a row is short of the column " + col);
            return cells[i];
        };
        auto u32 = [&](const char* col) {
            return static_cast<std::uint32_t>(parse_uint(cell(col), path, col));
        };
        // A clock object column the file lacks, or leaves empty, reads as NaN.
        auto clock_field = [&](const char* col) {
            if (!at.count(col) || cell(col).empty()) return std::numeric_limits<double>::quiet_NaN();
            return parse_real(cell(col), path, col);
        };
        WatchRow r;
        r.wall_s = parse_real(cell(wcol::kWallS), path, wcol::kWallS);
        r.clock_s = parse_real(cell(wcol::kClockS), path, wcol::kClockS);
        r.score = u32(wcol::kScore);
        r.amount_u32 = u32(wcol::kAmountU32);
        r.amount = parse_uint(cell(kAmountCol), path, kAmountCol);
        r.max_u32 = u32(wcol::kMaxU32);
        r.max = parse_uint(cell(kMaxCol), path, kMaxCol);
        if (has_half && !cell(kHalfCol).empty()) r.half = parse_uint(cell(kHalfCol), path, kHalfCol);
        r.active = u32(wcol::kActive);
        r.active_u32 = u32(wcol::kActiveU32);
        r.mult_byte = u32(wcol::kMultByte);
        r.multiplier = u32(wcol::kMult);
        r.end_s = parse_real(cell(wcol::kEndS), path, wcol::kEndS);
        r.overflow = u32(wcol::kOverflow);
        r.round_start_s = parse_real(cell(wcol::kRoundStartS), path, wcol::kRoundStartS);
        r.audio_s = clock_field(wcol::kAudioS);
        r.raw_s = clock_field(wcol::kRawS);
        r.corr_s = clock_field(wcol::kCorrS);
        rows.push_back(r);
    }
    return rows;
}

bool game_ready(const WatchRow& row) { return row.half && ch_machine::sp_amount_ready(*row.half, row.amount); }

bool is_active(const WatchRow& row) { return ch_machine::sp_flag_set(row.active); }

std::string format_ms(double ms) {
    char buf[64];
    std::snprintf(buf, sizeof buf, "%.1f ms", ms);
    return buf;
}

std::vector<Activation> find_activations(const std::vector<WatchRow>& rows) {
    std::vector<Activation> found;
    for (const ch_machine::ActivationRows& run :
         ch_machine::activation_rows(rows.size(), [&](std::size_t i) { return is_active(rows[i]); }))
        found.push_back({hydra::app::activation_number(found.size()), run.flip_row, run.drop_row});
    return found;
}

std::vector<Activation> flips_between(const std::vector<WatchRow>& rows, double start_ms, double end_ms) {
    std::vector<Activation> inside;
    for (const Activation& a : find_activations(rows)) {
        const double ms = ms_of(rows[a.flip_row]);
        if (start_ms <= ms && ms <= end_ms) inside.push_back(a);
    }
    return inside;
}

std::vector<Rise> phrase_rises(const std::vector<WatchRow>& rows) {
    std::vector<Rise> rises;
    for (std::size_t i = 1; i < rows.size(); ++i) {
        if (rows[i].amount > rows[i - 1].amount) rises.push_back({ms_of(rows[i]), rows[i - 1].amount, rows[i].amount});
    }
    return rises;
}

GapSummary gap_summary(const std::vector<WatchRow>& rows, double gap_ms, std::optional<long long> song_end_ms) {
    GapSummary s;
    std::optional<std::size_t> first, last;
    for (std::size_t i = 1; i < rows.size(); ++i) {
        if (song_end_ms && std::max(ms_of(rows[i - 1]), ms_of(rows[i])) > static_cast<double>(*song_end_ms)) continue;
        const double gap = (rows[i].wall_s - rows[i - 1].wall_s) * kMsPerS;
        if (gap <= gap_ms) continue;
        if (s.count == 0 || gap > s.longest_ms) s.longest_ms = gap;
        ++s.count;
        if (!first) first = i;
        last = i;
    }
    if (s.count > 0) {
        s.from_ms = ms_of(rows[*first - 1]);
        s.to_ms = ms_of(rows[*last]);
    }
    return s;
}

std::optional<std::size_t> first_ready(const std::vector<WatchRow>& rows) {
    for (std::size_t i = 0; i < rows.size(); ++i) {
        if (!is_active(rows[i]) && game_ready(rows[i])) return i;
    }
    return std::nullopt;
}

std::vector<std::string> sp_lines(const WatchRow& row) {
    std::vector<std::string> lines = {
        "engine clock: " + ms_text_s(row.clock_s),
        "amount: " + std::to_string(row.amount) + " (" + kAmountCol + ")",
        "max: " + std::to_string(row.max) + " (" + kMaxCol + ")",
        "game's half: " + half_text(row) + " (" + kHalfCol + ")"};
    if (row.max > 0) {
        char share[64];
        std::snprintf(share, sizeof share, "%.3f", static_cast<double>(row.amount) / static_cast<double>(row.max));
        lines.push_back(std::string("share of max: ") + share);
        lines.push_back(std::string("ready: ") + (game_ready(row) ? "yes, the amount is at or over the game's half"
                                                                  : "no, the amount is below the game's half"));
    } else {
        lines.push_back("share of max: none (max is 0)");
        lines.push_back("ready: unknown (max is 0)");
    }
    lines.push_back("active flag: " + std::to_string(row.active) + " (" + (is_active(row) ? "on" : "off") + ")");
    lines.push_back("end time: " + ms_text_s(row.end_s) + ", " + ms_text_s(row.end_s - row.clock_s) +
                    " ahead of the clock");
    lines.push_back("multiplier: " + std::to_string(row.multiplier));
    lines.push_back("overflow flag: " + std::to_string(row.overflow));
    return lines;
}

std::string activation_line(const std::vector<WatchRow>& rows, const Activation& act) {
    const WatchRow& flip = rows[act.flip_row];
    const std::string before =
        act.flip_row > 0 ? std::to_string(rows[act.flip_row - 1].multiplier) + " before" : "no row before";
    const std::string cleared =
        act.drop_row ? "cleared at " + ms_text_s(rows[*act.drop_row].clock_s) : "still set at the last row";
    return "  activation " + std::to_string(act.number) + " at " + ms_text_s(flip.clock_s) + ": multiplier " +
           before + ", " + std::to_string(flip.multiplier) + " on the flip row; end time at the flip " +
           ms_text_s(flip.end_s) + "; flag " + cleared;
}

std::string gap_line(const std::vector<WatchRow>& rows, double gap_ms, std::optional<long long> song_end_ms) {
    const GapSummary gaps = gap_summary(rows, gap_ms, song_end_ms);
    std::string line = "gaps over " + g_text(gap_ms) + " ms between samples: " + std::to_string(gaps.count);
    if (gaps.count > 0) {
        // A tenth of a ms when it has one, so a gap just over the threshold
        // never reads as the threshold itself.
        line += ", longest " + g_text(std::round(gaps.longest_ms * 10.0) / 10.0) + " ms, between " +
                format_ms(gaps.from_ms) + " and " + format_ms(gaps.to_ms);
    }
    if (!song_end_ms) line += " (song length not known: every row counted)";
    return line;
}

std::vector<std::string> between_lines(const std::vector<WatchRow>& rows, double start_ms, double end_ms) {
    std::vector<std::string> lines;
    const std::vector<Activation> flips = flips_between(rows, start_ms, end_ms);
    if (!flips.empty()) {
        lines.push_back("activations inside: " + std::to_string(flips.size()));
        for (const Activation& a : flips) lines.push_back(activation_line(rows, a));
    } else {
        lines.push_back("no activation inside");
    }
    std::vector<WatchRow> inside;
    for (const WatchRow& r : rows) {
        if (start_ms <= ms_of(r) && ms_of(r) <= end_ms) inside.push_back(r);
    }
    if (inside.empty()) {
        lines.push_back("no rows inside the window");
        return lines;
    }
    std::uint64_t highest = 0;
    for (const WatchRow& r : inside) highest = std::max(highest, r.amount);
    lines.push_back("rows inside: " + std::to_string(inside.size()) + "; highest " + kAmountCol + ": " +
                    std::to_string(highest) + "; " + kMaxCol + ": " + std::to_string(inside.front().max));
    const std::optional<std::size_t> ready = first_ready(inside);
    if (!ready) {
        lines.push_back("no row inside at the game's half with the flag clear");
    } else {
        const WatchRow& r = inside[*ready];
        lines.push_back("first row at the game's half with the flag clear: " + ms_text_s(r.clock_s) + " (" +
                        kAmountCol + " " + std::to_string(r.amount) + ", " + kHalfCol + " " + half_text(r) + ")");
    }
    return lines;
}

std::vector<std::string> since_lines(const std::vector<WatchRow>& rows, double since_ms) {
    std::vector<std::string> lines;
    std::vector<Activation> acts;
    for (const Activation& a : find_activations(rows)) {
        if (ms_of(rows[a.flip_row]) >= since_ms) acts.push_back(a);
    }
    lines.push_back("activations from " + g_text(since_ms) + " ms: " + std::to_string(acts.size()));
    for (const Activation& a : acts) lines.push_back(activation_line(rows, a));
    std::vector<Rise> rises;
    for (const Rise& r : phrase_rises(rows)) {
        if (r.ms >= since_ms) rises.push_back(r);
    }
    lines.push_back(std::string("rises of ") + kAmountCol + " from " + g_text(since_ms) + " ms: " +
                    std::to_string(rises.size()));
    for (const Rise& r : rises) {
        lines.push_back("  at " + format_ms(r.ms) + ": +" + std::to_string(r.after - r.before) + " (" +
                        std::to_string(r.before) + " -> " + std::to_string(r.after) + ")");
    }
    return lines;
}

StoppedCheck::StoppedCheck(double raw_s, double now_s, double stall_s, double jump_back_s)
    : last_raw_s_(raw_s), last_move_s_(now_s), stall_s_(stall_s), jump_back_s_(jump_back_s) {}

std::optional<std::string> StoppedCheck::check(double raw_s, double now_s) {
    char buf[160];
    if (raw_s < last_raw_s_ - jump_back_s_) {
        std::snprintf(buf, sizeof buf, "clock jumped back (%.2f -> %.2f s)", last_raw_s_, raw_s);
        return std::string(buf);
    }
    if (raw_s != last_raw_s_) {
        last_raw_s_ = raw_s;
        last_move_s_ = now_s;
        moved_ = true;
        return std::nullopt;
    }
    if (moved_ && now_s - last_move_s_ > stall_s_) {
        std::snprintf(buf, sizeof buf, "clock frozen at %.2f s for over %.0f s (song quit or paused)", raw_s, stall_s_);
        return std::string(buf);
    }
    return std::nullopt;
}

// ---- the watch and its tools ----------------------------------------------------

namespace {

const char* const kNoWatch = "no watcher has run; call ch_sp_watch_start";
const char* const kNoRead = "no engine read yet (the watcher is waiting for a moving clock)";
const char* const kWatchRunning = "a Star Power watch is already running; call ch_sp_watch_stop first";
const char* const kCsvPrefix = "sp_watch-";

double wall_now() {
    using namespace std::chrono;
    return duration<double>(system_clock::now().time_since_epoch()).count();
}

// What a run did: rows written, the first and last clock read, and why it
// stopped, in words.
struct Summary {
    int rows = 0;
    double first_clock_s = 0;
    double last_clock_s = 0;
    std::string reason;
};

// One ch_sp_watch_start run. The thread fills it under `mutex`; `finished`
// is set when the thread is about to return.
struct Watch {
    std::string csv_path;
    double cap_s = 0;
    // The song's length in ms, held here because ch_stop clears the open run
    // and a status call can come after it.
    std::optional<long long> song_end_ms;
    // The engine search to use; empty uses find_engine_once.
    EngineSearch find_engine;
    std::atomic<bool> stop{false};
    // Set when the watch is about to poll, or when it ended before that.
    std::atomic<bool> settled{false};
    std::atomic<bool> finished{false};
    // Woken when `settled` or `finished` is set, so a wait on either ends then.
    Waker waker;

    mutable std::mutex mutex;
    std::vector<WatchRow> rows;
    std::optional<WatchRow> latest;
    std::optional<std::uint64_t> engine;
    std::optional<Summary> summary;
    std::optional<std::string> no_engine;  // why the run ended with no engine found
    std::optional<std::string> error;
    bool csv_written = false;

    bool running() const { return !finished.load(); }

    std::string ended_line() const {
        if (running()) {
            std::lock_guard g(mutex);
            return "running: " + std::to_string(rows.size()) + " rows so far";
        }
        std::lock_guard g(mutex);
        if (error) return "ended: failed: " + *error;
        if (no_engine) return "ended: " + *no_engine;
        if (summary) {
            return "ended: " + summary->reason + "; rows written " + std::to_string(summary->rows) +
                   "; first clock " + ms_text_s(summary->first_clock_s) + ", last clock " +
                   ms_text_s(summary->last_clock_s);
        }
        return "ended: no result";
    }

    std::string csv_line_text() const {
        std::lock_guard g(mutex);
        if (csv_written) return "csv: " + csv_path;
        return "csv: " + csv_path + " (not written: the engine was never found)";
    }
};

std::mutex g_lock;  // the Star Power tools' own lock; the watch thread never takes it
std::shared_ptr<Watch> g_watch;
int g_count = 0;

// Poll the engine and write a row on each change, ported from
// sp_watch.watch: a row for the first read, for every read whose fields
// differ from the last row written, and once more at the end for the last
// read when it was not written already. The run stops on the first of: the
// clock stopping (StoppedCheck), a failed read, the cap, or ch_sp_watch_stop.
Summary watch_loop(Watch& w, GameMemory& memory, std::FILE* out) {
    const Cap poll = cap("SP_WATCH_POLL_S");
    const Cap stall = cap("STALL_S");
    const Cap jump_back = cap("JUMP_BACK_S");
    auto write = [&](const WatchRow& row) {
        const std::string text = csv_line(row) + "\n";
        std::fputs(text.c_str(), out);
        std::fflush(out);
        std::lock_guard g(w.mutex);
        w.rows.push_back(row);
    };
    auto read = [&]() {
        // The read comes first and the wall time after it, as the Python's
        // watch stamped a row (snapshot(), then now()); the order of two call
        // arguments is not fixed in C++.
        const SpRead snapshot = memory.sp_read();
        const WatchRow row = row_of(wall_now(), snapshot);
        std::lock_guard g(w.mutex);
        w.latest = row;
        return row;
    };
    const double start = wall_now();
    const WatchRow first = read();
    StoppedCheck stopped(first.clock_s, first.wall_s, stall.seconds, jump_back.seconds);
    write(first);
    Summary s;
    s.rows = 1;
    s.first_clock_s = first.clock_s;
    WatchRow last_written = first;
    WatchRow latest = first;
    bool latest_written = true;
    while (true) {
        if (wall_now() - start >= w.cap_s) {
            s.reason = "run cap of " + g_text(w.cap_s) + " s reached";
            break;
        }
        if (w.stop.load()) {
            s.reason = "stopped";
            break;
        }
        wait_capped(poll, [] { return false; });
        WatchRow row;
        try {
            row = read();
        } catch (const GameMemoryError& e) {
            s.reason = std::string("lost the engine (") + e.what() + ")";
            break;
        }
        latest = row;
        latest_written = false;
        if (const auto why = stopped.check(row.clock_s, row.wall_s)) {
            s.reason = *why;
            break;
        }
        if (!same_fields(row, last_written)) {
            write(row);
            ++s.rows;
            last_written = row;
            latest_written = true;
        }
    }
    if (!latest_written) {
        write(latest);
        ++s.rows;
    }
    s.last_clock_s = latest.clock_s;
    return s;
}

// The watch thread: open the game read-only at the attached build, find the
// engine and watch it.
void run_watch(Watch& w) {
    const std::optional<AttachFacts> facts = attach_facts();
    if (!facts) {
        std::lock_guard g(w.mutex);
        w.error = "nothing attached, so no build says where the fields are; call ch_attach first";
        return;
    }
    std::unique_ptr<GameMemory> memory;
    try {
        memory = std::make_unique<GameMemory>(run_state::kProcessName,
                                              FieldOffsets::load(facts->facts_table, facts->build));
    } catch (const std::exception& e) {
        std::lock_guard g(w.mutex);
        w.error = std::string("could not open the game: ") + e.what();
        return;
    }
    // A build-drift refusal ends the watch under its error end, named by its
    // type, as sp_tools._run_watch's did; only a search that finds no engine
    // ends it under no_engine.
    auto drift_error = [&w](const BuildMismatchError& e) {
        std::lock_guard g(w.mutex);
        w.error = std::string("BuildMismatchError: ") + e.what();
    };
    try {
        // The check on the watch's own read of the game, before any search,
        // as the Python ran it: an engine handed in, or one the attach
        // already found, is read by the RVAs the check vouches for. Any other
        // failure of it goes to watch_body's error end.
        memory->verify_targets();
    } catch (const BuildMismatchError& e) {
        drift_error(e);
        return;
    }
    std::uint64_t engine = 0;
    try {
        engine = w.find_engine ? w.find_engine() : find_engine_once(cap("ENGINE_SEARCH_CAP_S"));
    } catch (const BuildMismatchError& e) {
        drift_error(e);
        return;
    } catch (const GameMemoryError& e) {
        std::lock_guard g(w.mutex);
        w.no_engine = e.what();
        return;
    }
    memory->use_engine(engine);
    {
        std::lock_guard g(w.mutex);
        w.engine = engine;
    }
    const std::string parent = hydra::parent_folder(w.csv_path);
    if (!parent.empty()) std::filesystem::create_directories(hydra::os_path(parent));
    std::FILE* out = hydra::fopen_utf8(w.csv_path, L"wb");
    if (!out) throw std::runtime_error("cannot write " + w.csv_path);
    std::fputs((watch_header() + "\n").c_str(), out);
    std::fflush(out);
    {
        std::lock_guard g(w.mutex);
        w.csv_written = true;
    }
    w.settled = true;
    w.waker.wake();
    try {
        Summary s = watch_loop(w, *memory, out);
        std::fclose(out);
        std::lock_guard g(w.mutex);
        w.summary = s;
    } catch (...) {
        std::fclose(out);
        throw;
    }
}

void watch_body(std::shared_ptr<Watch> w) {
    try {
        run_watch(*w);
    } catch (const std::exception& e) {
        std::lock_guard g(w->mutex);
        w->error = e.what();
    } catch (...) {
        std::lock_guard g(w->mutex);
        w->error = "an error that is not a std::exception";
    }
    w->settled = true;
    w->finished = true;
    w->waker.wake();
}

// Tell the watch to stop at its next poll, wait at most READ_CAP_S for it,
// then say how it ended and where the CSV is.
std::vector<std::string> stop_lines(Watch& w) {
    w.stop = true;
    const Cap read_cap = cap("READ_CAP_S");
    wait_capped(read_cap, [&] { return w.finished.load(); }, &w.waker);
    if (w.running()) {
        return {"the Star Power watcher was still running after " + g_text(read_cap.seconds) +
                    " s (READ_CAP_S); it ends with the server",
                w.csv_line_text()};
    }
    return {"watcher " + w.ended_line(), w.csv_line_text()};
}

std::string joined(const std::vector<std::string>& lines) {
    std::string text;
    for (const std::string& l : lines) text += (text.empty() ? "" : "\n") + l;
    return text;
}

std::optional<std::string> text_arg(const json& args, const char* name) {
    if (args.contains(name) && args[name].is_string()) return args[name].get<std::string>();
    return std::nullopt;
}

std::optional<double> number_arg(const json& args, const char* name) {
    if (args.contains(name) && args[name].is_number()) return args[name].get<double>();
    return std::nullopt;
}

const char* const kNoSessionFolder =
    "no watch started: no run is open, so there is no session folder for the CSV";

// Where the next watch's CSV goes: `out` when it is absolute, else `out` or
// the next sp_watch-<n>.csv in the session folder; nullopt when a relative
// path needs a session folder and no run is open. g_lock is held.
std::optional<std::string> csv_path_for(const std::optional<std::string>& out) {
    if (out && hydra::os_path(*out).is_absolute()) return *out;
    const std::optional<std::string> dir = run_state::session_dir();
    if (!dir) return std::nullopt;
    return out ? hydra::join_folder(*dir, *out)
               : hydra::join_folder(*dir, kCsvPrefix + std::to_string(g_count + 1) + ".csv");
}

// Start the watch thread with `search` as its engine search (empty uses
// find_engine_once) and make it the current watch. g_lock is held.
std::shared_ptr<Watch> launch(const std::string& csv_path, double cap_s, EngineSearch search,
                              std::optional<long long> song_end_ms) {
    ++g_count;
    auto w = std::make_shared<Watch>();
    w->csv_path = csv_path;
    w->cap_s = cap_s;
    w->song_end_ms = song_end_ms;
    w->find_engine = std::move(search);
    g_watch = w;
    // Detached: the thread holds its own share of the watch and `finished`
    // says when it is done, so nothing joins it.
    std::thread(watch_body, w).detach();
    return w;
}

std::string watch_start(const json& args) {
    std::lock_guard lock(g_lock);
    if (g_watch && g_watch->running()) return kWatchRunning;
    const std::optional<std::string> song_folder = text_arg(args, "song_folder");
    const std::optional<std::string> out = text_arg(args, "out");
    double cap_s = 0;
    std::string cap_line;
    std::optional<long long> song_end_ms;
    if (!song_folder) {
        cap_s = cap("RUN_CAP_S").seconds;
        cap_line = "run cap: " + g_text(cap_s) + " s (RUN_CAP_S; no song folder given)";
        song_end_ms = run_state::song_length_ms();
    } else {
        // One read of the folder's facts gives the end for both the cap and
        // the gap line.
        try {
            song_end_ms = game_files::song_limits(*song_folder).song_length_ms;
        } catch (const std::exception& e) {
            return "no watch started: could not pick the run cap for " + *song_folder + ": " + e.what();
        }
        cap_s = run_state::cap_for_end(song_end_ms ? std::optional<double>(static_cast<double>(*song_end_ms))
                                                   : std::nullopt);
        cap_line = song_end_ms ? "run cap: " + g_text(cap_s) + " s (run_state::cap_for_end of Hydra's end for " +
                                     *song_folder + ")"
                               : "run cap: " + g_text(cap_s) + " s (default; no song length for " + *song_folder + ")";
    }
    const std::optional<std::string> csv_path = csv_path_for(out);
    if (!csv_path) return std::string(kNoSessionFolder) + "; give out as an absolute path";
    std::vector<std::string> lines;
    try {
        lines = run_state::ensure_backup();
    } catch (const std::exception& e) {
        return std::string("no watch started: the backup failed: ") + e.what();
    }
    launch(*csv_path, cap_s, nullptr, song_end_ms);
    lines.push_back("watching: waiting for a moving clock (cap " + g_text(cap("ENGINE_SEARCH_CAP_S").seconds) +
                    " s, ENGINE_SEARCH_CAP_S)");
    lines.push_back("csv: " + *csv_path);
    lines.push_back(cap_line);
    return joined(lines);
}

std::string sp_now() {
    std::lock_guard lock(g_lock);
    if (!g_watch) return kNoWatch;
    std::optional<WatchRow> latest;
    {
        std::lock_guard g(g_watch->mutex);
        latest = g_watch->latest;
    }
    std::vector<std::string> lines = latest ? sp_lines(*latest) : std::vector<std::string>{kNoRead};
    lines.push_back("watcher " + g_watch->ended_line());
    return joined(lines);
}

std::vector<WatchRow> rows_copy(const Watch& w) {
    std::lock_guard g(w.mutex);
    return w.rows;
}

std::string watch_status(const json& args) {
    std::lock_guard lock(g_lock);
    if (!g_watch) return kNoWatch;
    const double since_ms = number_arg(args, "since_ms").value_or(0);
    const std::vector<WatchRow> rows = rows_copy(*g_watch);
    std::optional<std::uint64_t> engine;
    {
        std::lock_guard g(g_watch->mutex);
        engine = g_watch->engine;
    }
    char hex[32] = "not found yet";
    if (engine) std::snprintf(hex, sizeof hex, "0x%llx", static_cast<unsigned long long>(*engine));
    // The gap line comes before the activations, so a cut reply keeps it.
    std::vector<std::string> lines = {"watcher " + g_watch->ended_line(), g_watch->csv_line_text(),
                                      "rows: " + std::to_string(rows.size()), std::string("engine: ") + hex,
                                      gap_line(rows, ch_machine::RunLimits::load(run_limits_path()).number("SP_GAP_MS"),
                                               g_watch->song_end_ms)};
    for (std::string& l : since_lines(rows, since_ms)) lines.push_back(std::move(l));
    return joined(lines);
}

std::string between(const json& args) {
    const std::optional<double> start_ms = number_arg(args, "start_ms");
    const std::optional<double> end_ms = number_arg(args, "end_ms");
    if (!start_ms || !end_ms) return "refused: give start_ms and end_ms";
    std::lock_guard lock(g_lock);
    if (!g_watch) return kNoWatch;
    const std::vector<WatchRow> rows = rows_copy(*g_watch);
    std::vector<std::string> lines = {"window: " + format_ms(*start_ms) + " to " + format_ms(*end_ms) + ", over " +
                                      std::to_string(rows.size()) + " rows (watcher " + g_watch->ended_line() + ")"};
    for (std::string& l : between_lines(rows, *start_ms, *end_ms)) lines.push_back(std::move(l));
    return joined(lines);
}

// The words hydra_replay's ch-sp-compare puts before a refusal's reason
// (guarded in tools/replay_ch_compare.cpp).
constexpr const char* kNotCompared = "not compared: ";

// The reason in a refusal hydra_replay printed: its last line
// (tools/replay_ch_compare.h says the reason comes last), without the words
// before it.
std::string refusal_reason(const std::string& said) {
    std::string last;
    std::size_t start = 0;
    while (start < said.size()) {
        std::size_t end = said.find('\n', start);
        if (end == std::string::npos) end = said.size();
        std::string line = said.substr(start, end - start);
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (!line.empty()) last = std::move(line);
        start = end + 1;
    }
    const std::string prefix = kNotCompared;
    if (last.rfind(prefix, 0) == 0) last.erase(0, prefix.size());
    return last;
}

// hydra_replay ch-sp-compare's report, printed as it came.
std::string compare(const json& args) {
    const std::optional<std::string> watch_csv = text_arg(args, "watch_csv");
    const std::optional<std::string> score_json = text_arg(args, "score_json");
    const std::optional<std::string> schedule_json = text_arg(args, "schedule_json");
    const std::optional<std::string> press_csv = text_arg(args, "press_csv");
    if (!watch_csv || !score_json || !schedule_json)
        return "compare refused: give watch_csv, score_json and schedule_json";
    // The Python refused while the play session ran: its files are still being written.
    if (play_running()) return "compare refused: the play session is still running; call ch_play_stop first";
    const std::string replay = hydra::join_folder(hydra::parent_folder(hydra::exe_path_utf8()), game_files::kReplayExe);
    std::vector<std::string> command = {"ch-sp-compare", "--watch", *watch_csv, "--score", *score_json,
                                        "--schedule", *schedule_json};
    if (press_csv) {
        command.push_back("--press-log");
        command.push_back(*press_csv);
    }
    try {
        // Its exit codes are tools/replay_ch_compare.h's. The codes ch_compare
        // (compare_tools.cpp) prints bare are printed bare here too, as they
        // came; any code past its refusal's is named with the lines.
        const game_files::ProgramRun run = game_files::run_program_exit(replay, command, "REPLAY_CAP_S");
        if (run.exit_code == 0 || run.exit_code == 1) return run.said;
        // A refusal: one line, as sp_tools.ch_sp_compare's "compare failed"
        // line was, with the reason hydra_replay gives last.
        if (run.exit_code == 2) return "compare failed: " + refusal_reason(run.said);
        return "hydra_replay ch-sp-compare exited " + std::to_string(run.exit_code) + ": " + run.said;
    } catch (const std::exception& e) {
        // It could not start, or its cap passed first.
        return std::string("compare failed: ") + e.what();
    }
}

json schema(json properties, json required = json::array()) {
    json s = {{"type", "object"}, {"properties", std::move(properties)}};
    if (!required.empty()) s["required"] = std::move(required);
    return s;
}

const ch_host::ToolFile kFile("sp_watch", [](ch_host::Registry& r) {
    r.add_tool({"ch_sp_watch_start",
                "Back up the Rewired key (as ch_start does) when no run holds a backup yet, then watch the engine's "
                "Star Power fields in the background: wait for a moving clock, then log every change to a CSV until "
                "the song stops, the run cap or ch_sp_watch_stop. song_folder, when given, sets the run cap from the "
                "song's length. out is the CSV; none means a new file in the session folder.",
                schema({{"song_folder", {{"type", "string"}}}, {"out", {{"type", "string"}}}}), nullptr,
                [](const json& args) { return mcp::ToolResult::ok(watch_start(args)); }});
    r.add_tool({"ch_sp",
                "The latest Star Power read the watcher made: the engine clock, the amount and its maximum, the "
                "game's own half and whether the amount has reached it, the active flag, the end time, the multiplier "
                "and the overflow flag. It never reads the game itself.",
                schema(json::object()), nullptr, [](const json&) { return mcp::ToolResult::ok(sp_now()); }});
    r.add_tool({"ch_sp_watch_status",
                "The watch's rows so far, every activation and every rise of the amount from since_ms on, the "
                "engine's address, how the watch ended, and a line with the gaps over SP_GAP_MS between samples, "
                "inside the song.",
                schema({{"since_ms", {{"type", "number"}}}}), nullptr,
                [](const json& args) { return mcp::ToolResult::ok(watch_status(args)); }});
    r.add_tool({"ch_sp_between",
                "Over the watch's rows: each activation whose flip lies between start_ms and end_ms, the highest "
                "amount read there, and the first read there at the game's half with the flag clear.",
                schema({{"start_ms", {{"type", "number"}}}, {"end_ms", {{"type", "number"}}}},
                       json::array({"start_ms", "end_ms"})),
                nullptr, [](const json& args) { return mcp::ToolResult::ok(between(args)); }});
    r.add_tool({"ch_sp_watch_stop", "Tell the Star Power watch to stop, then show how it ended and the CSV.",
                schema(json::object()), nullptr, [](const json&) { return mcp::ToolResult::ok(watch_stop()); }});
    r.add_tool({"ch_sp_compare",
                "Run hydra_replay ch-sp-compare on a watch CSV, the run's score JSON and schedule JSON and, when "
                "given, its press log, and print its lines unchanged. With no press_csv it uses the schedule's "
                "planned press times; its first line names which times it used. The host compares nothing itself.",
                schema({{"watch_csv", {{"type", "string"}}},
                        {"score_json", {{"type", "string"}}},
                        {"schedule_json", {{"type", "string"}}},
                        {"press_csv", {{"type", "string"}}}},
                       json::array({"watch_csv", "score_json", "schedule_json"})),
                nullptr, [](const json& args) { return mcp::ToolResult::ok(compare(args)); }});
    r.add_open_items([] {
        std::lock_guard lock(g_lock);
        std::vector<std::string> lines;
        if (g_watch && g_watch->running()) lines.push_back("star power watch: running");
        return lines;
    });
    // ch_stop stops a running watch before it closes the game.
    run_state::add_stop_hook("sp watch", [] {
        std::lock_guard lock(g_lock);
        if (!g_watch || !g_watch->running()) return std::vector<std::string>{};
        return std::vector<std::string>{"sp watch: " + [&] {
            std::string text;
            for (const std::string& l : stop_lines(*g_watch)) text += (text.empty() ? "" : "; ") + l;
            return text;
        }()};
    });
});

}  // namespace

RunWatch watch_for_run(double cap_s, EngineSearch find_engine, std::optional<long long> song_end_ms) {
    std::lock_guard lock(g_lock);
    if (g_watch && g_watch->running()) return {std::nullopt, kWatchRunning};
    if (!song_end_ms) song_end_ms = run_state::song_length_ms();
    const std::optional<std::string> csv_path = csv_path_for(std::nullopt);
    if (!csv_path) return {std::nullopt, kNoSessionFolder};
    const std::shared_ptr<Watch> w = launch(*csv_path, cap_s, std::move(find_engine), song_end_ms);
    // The search's own cap ends it; READ_CAP_S covers the scan that cap can
    // run over by.
    const Cap search = cap("ENGINE_SEARCH_CAP_S");
    const Cap read = cap("READ_CAP_S");
    const Cap settle{search.name + " + " + read.name, search.seconds + read.seconds};
    const WaitResult waited = wait_capped(settle, [&] { return w->settled.load(); }, &w->waker);
    std::optional<std::uint64_t> engine;
    bool failed = false;
    {
        std::lock_guard g(w->mutex);
        engine = w->engine;
        failed = w->error.has_value();
    }
    if (!waited.capped() && engine && !failed) return {engine, w->csv_line_text()};
    std::vector<std::string> lines;
    if (waited.capped()) {
        lines.push_back("the watch's engine search did not settle in " + g_text(settle.seconds) + " s (" +
                        settle.name + "); the watch was stopped");
    }
    for (std::string& l : stop_lines(*w)) lines.push_back(std::move(l));
    return {std::nullopt, joined(lines)};
}

std::string watch_stop() {
    std::lock_guard lock(g_lock);
    if (!g_watch) return kNoWatch;
    return joined(stop_lines(*g_watch));
}

}  // namespace ch_host::sp
