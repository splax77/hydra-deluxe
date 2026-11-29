#include "report.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cstdint>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <map>
#include <set>
#include <utility>

#include "core/winstr.h"
#include "csv_text.h"
#include "quiet.h"
#include "recorder.h"

namespace ch_machine {

namespace {

// One billionth: the unit of every time (seconds) and CPU amount
// (milliseconds) the report reads.
constexpr int kPlaces = 9;
constexpr int64_t kNsPerMs = 1000000;  // billionths of a second in a millisecond

const char* const kNoRowsName = "(no rows)";
const char* const kNoName = "(no name)";
const char* const kLateMark =
    "across late samples: the span counts the recorder's lateness, so it is an upper bound on any wait";
const char* const kNoThreadRows = "no thread rows in the window";
const char* const kNoLongStep = "no clock step has an excess that long, so none is listed";
const char* const kSettings = "settings.ini";
// The [video] lines of settings.ini that hold the game's frame cap.
const char* const kVideoSection = "video";
const char* const kSettingsKeys[] = {"framerate", "vsync"};

// Empty on an ordinary row of samples.csv, so an empty one is no half row.
const std::set<std::string> kSampleOptional = {"clock_s", "clock_wall_before_s", "clock_wall_after_s", "stop_reason",
                                               "process_time_s"};
// The Idle process has no name, so an empty one is no half row either.
const std::set<std::string> kProcessOptional = {"name"};

struct Sample {
    int64_t number = 0;
    int64_t wall = 0;  // billionths of a second
    std::optional<int64_t> clock, before, after;
    int64_t recorder_pid = 0;
    int64_t period = 0;  // billionths of a second (the file holds ms)
    std::string stop_reason, process_time_s;
};

struct ProcessRow {
    int64_t sample = 0, pid = 0, parent_pid = 0;
    std::string name;
    int64_t cpu = 0;  // billionths of a second (the file holds ms)
    int64_t read_bytes = 0, write_bytes = 0, hard_faults = 0;
};

struct ThreadRow {
    int64_t sample = 0, pid = 0, tid = 0;
    std::string reads_as;
    int64_t switches = 0;
};

struct Recording {
    std::vector<Sample> samples;
    std::vector<ProcessRow> processes;
    std::vector<ThreadRow> threads;
    int64_t half_rows = 0;
    int64_t period() const { return samples.front().period; }
};

// Sample numbers as a set the size of the recording.
class Numbers {
public:
    void add(int64_t n) {
        if (n < 0) return;
        if (static_cast<size_t>(n) >= in_.size()) in_.resize(static_cast<size_t>(n) + 1, 0);
        in_[static_cast<size_t>(n)] = 1;
    }
    bool has(int64_t n) const { return n >= 0 && static_cast<size_t>(n) < in_.size() && in_[static_cast<size_t>(n)]; }
    bool empty() const { return std::find(in_.begin(), in_.end(), 1) == in_.end(); }

private:
    std::vector<char> in_;
};

struct Window {
    std::vector<Sample> samples;
    Numbers numbers;  // the samples stamped inside
    Numbers slices;   // the slices those samples end
    int64_t span = 0;
};

using Key = std::pair<std::optional<int64_t>, std::string>;  // (pid, name); no pid for a name no process had

std::string fmt(const char* format, double v) {
    char buf[96];
    std::snprintf(buf, sizeof buf, format, v);
    return buf;
}
std::string ms_text(int64_t ns, const char* format = "%.1f") {
    return fmt(format, static_cast<double>(ns) / static_cast<double>(kNsPerMs));
}
std::string wall_text(int64_t ns) { return fmt("%.3f", static_cast<double>(ns) / 1e9); }
std::string shown(double v) { return fmt("%g", v); }
std::string lower(std::string s) {
    for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}
std::string stem(const std::string& name) {
    const auto dot = name.rfind('.');
    return lower(dot == std::string::npos || dot == 0 ? name : name.substr(0, dot));
}
std::string shown_name(const std::string& name) { return name.empty() ? kNoName : name; }
double share(int64_t cpu, int64_t span) {
    return span == 0 ? 0.0 : static_cast<double>(cpu) / static_cast<double>(span) * 100.0;
}

// The whole rows of one file, by column name, and how many rows a terminated
// recorder left half written. Refuses a file that is missing or lacks a column.
template <size_t N>
std::vector<std::vector<std::string>> read_rows(const std::string& folder, const char* file,
                                                const std::array<const char*, N>& columns,
                                                const std::set<std::string>& optional, int64_t& half) {
    const std::string path = hydra::join_folder(folder, file);
    std::string text;
    try {
        text = hydra::read_file_text(path);
    } catch (const std::exception& e) {
        throw Refused("refused: could not read " + path + " (" + e.what() + ")");
    }
    std::vector<std::string> lines;
    size_t at = 0;
    while (at < text.size()) {
        size_t nl = text.find('\n', at);
        if (nl == std::string::npos) nl = text.size();
        lines.push_back(text.substr(at, nl - at));
        at = nl + 1;
    }
    bool whole = true;
    const std::vector<std::string> header = lines.empty() ? std::vector<std::string>{} : split_csv_line(lines[0], whole);
    std::vector<size_t> index;
    std::string missing;
    for (const char* c : columns) {
        const auto found = std::find(header.begin(), header.end(), c);
        if (found == header.end()) missing += (missing.empty() ? "" : ", ") + std::string(c);
        index.push_back(static_cast<size_t>(found - header.begin()));
    }
    if (!missing.empty()) throw Refused("refused: " + path + " has no column " + missing);
    std::vector<std::vector<std::string>> rows;
    for (size_t i = 1; i < lines.size(); ++i) {
        if (lines[i].empty() || lines[i] == "\r") continue;  // a blank line is no row
        const std::vector<std::string> cells = split_csv_line(lines[i], whole);
        std::vector<std::string> row;
        bool ok = whole;
        for (size_t c = 0; c < N && ok; ++c) {
            if (index[c] >= cells.size()) {
                ok = false;
                break;
            }
            if (cells[index[c]].empty() && !optional.count(columns[c])) ok = false;
            row.push_back(cells[index[c]]);
        }
        if (ok)
            rows.push_back(std::move(row));
        else
            ++half;
    }
    return rows;
}

std::optional<int64_t> optional_scaled(const std::string& text) {
    if (text.empty()) return std::nullopt;
    return parse_scaled(text, kPlaces);
}

template <typename Make>
auto parsed(const char* file, const std::vector<std::vector<std::string>>& rows, Make make) {
    std::vector<decltype(make(rows.front()))> out;
    out.reserve(rows.size());
    try {
        for (const auto& row : rows) out.push_back(make(row));
    } catch (const std::invalid_argument& e) {
        throw Refused(std::string("refused: ") + file + " holds a row that cannot be read (" + e.what() + ")");
    }
    return out;
}

int64_t whole_number(const std::string& text) { return parse_scaled(text, 0); }

Recording read_recording(const std::string& folder) {
    Recording rec;
    const auto sample_rows = read_rows(folder, kSamplesFile, kSamplesColumns, kSampleOptional, rec.half_rows);
    const auto process_rows = read_rows(folder, kProcessesFile, kProcessesColumns, kProcessOptional, rec.half_rows);
    const auto thread_rows = read_rows(folder, kThreadsFile, kThreadsColumns, {}, rec.half_rows);
    if (!sample_rows.empty())
        rec.samples = parsed(kSamplesFile, sample_rows, [](const std::vector<std::string>& r) {
            if (!r[6].empty() && (r[7].empty() || r[8].empty()))
                throw std::invalid_argument("sample " + r[0] + " has a clock reading with no wall stamps");
            Sample s;
            s.number = whole_number(r[0]);
            s.wall = parse_scaled(r[1], kPlaces);
            s.clock = optional_scaled(r[6]);
            s.before = optional_scaled(r[7]);
            s.after = optional_scaled(r[8]);
            s.recorder_pid = whole_number(r[9]);
            s.period = parse_scaled(r[10], kPlaces - 3);  // ms, as billionths of a second
            s.stop_reason = r[11];
            s.process_time_s = r[12];
            return s;
        });
    if (!process_rows.empty())
        rec.processes = parsed(kProcessesFile, process_rows, [](const std::vector<std::string>& r) {
            ProcessRow p;
            p.sample = whole_number(r[0]);
            p.pid = whole_number(r[1]);
            p.parent_pid = whole_number(r[2]);
            p.name = r[3];
            p.cpu = parse_scaled(r[4], kPlaces - 3);  // ms, as billionths of a second
            p.read_bytes = whole_number(r[5]);
            p.write_bytes = whole_number(r[6]);
            p.hard_faults = whole_number(r[7]);
            return p;
        });
    if (!thread_rows.empty())
        rec.threads = parsed(kThreadsFile, thread_rows, [](const std::vector<std::string>& r) {
            ThreadRow t;
            t.sample = whole_number(r[0]);
            t.pid = whole_number(r[1]);
            t.tid = whole_number(r[2]);
            t.reads_as = r[5];
            t.switches = whole_number(r[6]);
            return t;
        });
    return rec;
}

// The samples stamped from `start` to `end`, both included, and the slices
// they end. The first sample of a recording ends no slice.
Window window_of(const std::vector<Sample>& samples, std::optional<int64_t> start, std::optional<int64_t> end) {
    Window w;
    for (const Sample& s : samples)
        if ((!start || s.wall >= *start) && (!end || s.wall <= *end)) {
            w.samples.push_back(s);
            w.numbers.add(s.number);
        }
    for (size_t i = 1; i < samples.size(); ++i)
        if (w.numbers.has(samples[i].number)) {
            w.slices.add(samples[i].number);
            w.span += samples[i].wall - samples[i - 1].wall;
        }
    return w;
}

// What each process, as (pid, name), gained of `field` over these slices.
template <typename Field>
std::map<Key, int64_t> gained(const std::vector<const ProcessRow*>& rows, const Numbers& slices, Field field) {
    std::map<Key, int64_t> totals;
    for (const ProcessRow* row : rows)
        if (slices.has(row->sample)) totals[{row->pid, row->name}] += field(*row);
    return totals;
}

std::vector<const ProcessRow*> all_rows(const Recording& rec) {
    std::vector<const ProcessRow*> rows;
    rows.reserve(rec.processes.size());
    for (const ProcessRow& r : rec.processes) rows.push_back(&r);
    return rows;
}

int64_t cpu_of(const ProcessRow& r) { return r.cpu; }
int64_t read_of(const ProcessRow& r) { return r.read_bytes; }
int64_t write_of(const ProcessRow& r) { return r.write_bytes; }
int64_t faults_of(const ProcessRow& r) { return r.hard_faults; }

// The value of the one `key = value` line in [video], empty when there is
// none. Throws Refused-free text through `problem` when there is more than one.
std::optional<std::string> video_setting(const std::string& text, const std::string& key, std::string& problem) {
    std::vector<std::string> found;
    bool in_section = false;
    auto trim = [](const std::string& s) {
        const auto a = s.find_first_not_of(" \t\r");
        if (a == std::string::npos) return std::string();
        const auto b = s.find_last_not_of(" \t\r");
        return s.substr(a, b - a + 1);
    };
    std::vector<std::string> lines;
    for (size_t at = 0; at < text.size();) {
        size_t nl = text.find('\n', at);
        if (nl == std::string::npos) nl = text.size();
        lines.push_back(text.substr(at, nl - at));
        at = nl + 1;
    }
    for (std::string line : lines) {
        if (line.rfind("\xEF\xBB\xBF", 0) == 0) line = line.substr(3);
        const std::string t = trim(line);
        if (t.size() >= 2 && t.front() == '[' && t.back() == ']') {
            in_section = lower(trim(t.substr(1, t.size() - 2))) == kVideoSection;
            continue;
        }
        const auto eq = t.find('=');
        if (!in_section || eq == std::string::npos) continue;
        if (lower(trim(t.substr(0, eq))) == lower(key)) found.push_back(trim(t.substr(eq + 1)));
    }
    if (found.empty()) return std::nullopt;
    if (found.size() > 1) {
        problem = std::to_string(found.size()) + " `" + key + "` line in the [" + kVideoSection + "] section";
        return std::nullopt;
    }
    return found.front();
}

std::vector<std::string> settings_lines(const std::string& documents_dir) {
    const std::string path = hydra::join_folder(documents_dir, kSettings);
    std::string text;
    try {
        text = hydra::read_file_text(path);
    } catch (const std::exception& e) {
        return {std::string(kSettings) + ": could not read " + path + " (" + e.what() + ")"};
    }
    std::vector<std::string> out;
    for (const char* key : kSettingsKeys) {
        std::string problem;
        const auto value = video_setting(text, key, problem);
        if (!problem.empty())
            out.push_back(std::string(kSettings) + ": " + problem);
        else if (!value)
            out.push_back(std::string(kSettings) + ": no " + key + " line");
        else
            out.push_back(std::string(kSettings) + ": " + key + " = " + *value);
    }
    return out;
}

// The middle value, the mean of the two middle ones for an even count, in
// the same units.
double median(std::vector<int64_t> v) {
    std::sort(v.begin(), v.end());
    const size_t n = v.size();
    if (n % 2) return static_cast<double>(v[n / 2]);
    return (static_cast<double>(v[n / 2 - 1]) + static_cast<double>(v[n / 2])) / 2.0;
}

// statistics.quantiles' "inclusive" method: the p-th of 100 cut points.
double percentile_inclusive(std::vector<int64_t> v, int p) {
    std::sort(v.begin(), v.end());
    if (v.size() == 1) return static_cast<double>(v[0]);
    const int64_t n = 100;
    const int64_t m = static_cast<int64_t>(v.size()) - 1;
    const int64_t j = p * m / n;
    const int64_t delta = p * m - j * n;
    return (static_cast<double>(v[static_cast<size_t>(j)]) * static_cast<double>(n - delta) +
            static_cast<double>(v[static_cast<size_t>(j + 1)]) * static_cast<double>(delta)) /
           static_cast<double>(n);
}

std::vector<std::string> recording_lines(const RunLimits& limits, const Recording& rec, const std::string& folder,
                                         const Window& whole) {
    const auto& s = rec.samples;
    std::vector<std::string> lines{"recording: " + std::to_string(s.size()) + " samples, from wall " +
                                   wall_text(s.front().wall) + " to " + wall_text(s.back().wall)};
    const Sample& last = s.back();
    if (!last.stop_reason.empty())
        lines.push_back("recorder stopped: " + last.stop_reason + ", its own process time " + last.process_time_s + " s");
    else
        lines.push_back(
            "recorder stopped: not said, the last row of samples.csv is missing, so the recorder was probably terminated");
    if (rec.half_rows)
        lines.push_back("left out " + std::to_string(rec.half_rows) + " half-written row" + (rec.half_rows == 1 ? "" : "s"));

    const double gap_ms = limits.number("report_gap_ms");
    const int64_t gap_ns = static_cast<int64_t>(std::llround(gap_ms * static_cast<double>(kNsPerMs)));
    std::vector<int64_t> gaps;
    int64_t over = 0;
    for (size_t i = 1; i < s.size(); ++i) {
        gaps.push_back(s[i].wall - s[i - 1].wall);
        if (gaps.back() > gap_ns) ++over;
    }
    lines.push_back("gaps between samples: median " + fmt("%.1f", median(gaps) / static_cast<double>(kNsPerMs)) +
                    " ms, worst " + ms_text(*std::max_element(gaps.begin(), gaps.end())) + " ms, " +
                    std::to_string(over) + " over " + shown(gap_ms) + " ms (the recorder's own stalls)");

    const int64_t pid = s.front().recorder_pid;
    int64_t cpu = 0, wrote = 0;
    const auto rows = all_rows(rec);
    for (const auto& [key, ns] : gained(rows, whole.slices, cpu_of))
        if (key.first == pid) cpu += ns;
    for (const auto& [key, n] : gained(rows, whole.slices, write_of))
        if (key.first == pid) wrote += n;
    uint64_t size = 0;
    for (const char* name : {kSamplesFile, kProcessesFile, kThreadsFile})
        size += hydra::file_size_bytes(hydra::join_folder(folder, name));
    lines.push_back("recorder cost: pid " + std::to_string(pid) + ", " + fmt("%.1f", share(cpu, whole.span)) +
                    "% of one core over the recording");
    lines.push_back("recorder cost: wrote " + std::to_string(wrote) + " bytes, its three files hold " +
                    std::to_string(size) + " bytes");
    return lines;
}

// The worker's parent and that parent's parent, and the front's pid when the
// table's parent pids reach it.
std::vector<std::string> worker_lines(const Recording& rec, int64_t worker, std::optional<int64_t>& front) {
    std::map<int64_t, const ProcessRow*> table;
    for (const ProcessRow& r : rec.processes) table.emplace(r.pid, &r);
    const std::string w = "worker " + std::to_string(worker);
    if (!table.count(worker)) return {w + ": no row in " + kProcessesFile + ", so the front is not known"};
    const int64_t launcher = table[worker]->parent_pid;
    if (!table.count(launcher))
        return {w + ": its parent is pid " + std::to_string(launcher) + ", which has no row in " + kProcessesFile +
                ", so the front is not known"};
    const int64_t f = table[launcher]->parent_pid;
    const std::string front_name = table.count(f) ? shown_name(table[f]->name) : kNoRowsName;
    front = f;
    return {w + ": its parent is pid " + std::to_string(launcher) + " " + shown_name(table[launcher]->name),
            "front: pid " + std::to_string(f) + " " + front_name + ", the parent of pid " + std::to_string(launcher)};
}

using Roles = std::vector<std::pair<int64_t, std::vector<std::string>>>;  // in the order roles were given

const std::vector<std::string>* roles_of(const Roles& roles, int64_t pid) {
    for (const auto& [p, words] : roles)
        if (p == pid) return &words;
    return nullptr;
}

void add_role(Roles& roles, int64_t pid, const std::string& word) {
    for (auto& [p, words] : roles)
        if (p == pid) {
            words.push_back(word);
            return;
        }
    roles.push_back({pid, {word}});
}

std::string joined(const std::vector<std::string>& words) {
    std::string out;
    for (size_t i = 0; i < words.size(); ++i) out += (i ? " and " : "") + words[i];
    return out;
}

bool always_listed(const RunLimits& limits, const std::string& name) {
    if (is_compiler(limits, name)) return true;
    for (const std::string& r : limits.names("quiet_reported_names"))
        if (lower(r) == lower(name)) return true;
    return false;
}

std::vector<std::string> cpu_lines(const RunLimits& limits, const Recording& rec, const Window& whole,
                                   const Window& window, bool windowed, const Roles& roles) {
    const auto rows = all_rows(rec);
    const auto whole_ms = gained(rows, whole.slices, cpu_of);
    const auto window_ms = gained(rows, window.slices, cpu_of);
    std::set<Key> listed;
    for (const auto& [key, ns] : whole_ms)
        if (ns > 0) listed.insert(key);
    for (const ProcessRow& r : rec.processes)
        if (roles_of(roles, r.pid) || always_listed(limits, r.name)) listed.insert({r.pid, r.name});
    for (const auto& [pid, words] : roles) {
        bool any = false;
        for (const Key& k : listed) any = any || k.first == pid;
        if (!any) listed.insert({pid, kNoRowsName});
    }
    std::set<std::string> seen;
    for (const Key& k : listed) seen.insert(stem(k.second));
    std::vector<std::string> always = limits.names("quiet_compiler_names");
    for (const std::string& r : limits.names("quiet_reported_names")) always.push_back(r);
    for (const std::string& name : always)
        if (!seen.count(stem(name))) listed.insert({std::nullopt, name});

    const auto& shown_ms = windowed ? window_ms : whole_ms;
    auto get = [](const std::map<Key, int64_t>& m, const Key& k) {
        const auto f = m.find(k);
        return f == m.end() ? int64_t{0} : f->second;
    };
    std::vector<Key> order(listed.begin(), listed.end());
    std::sort(order.begin(), order.end(), [&](const Key& a, const Key& b) {
        const int64_t ga = get(shown_ms, a), gb = get(shown_ms, b);
        if (ga != gb) return ga > gb;
        const std::string la = lower(a.second), lb = lower(b.second);
        if (la != lb) return la < lb;
        return a.first.value_or(0) < b.first.value_or(0);
    });
    std::vector<std::string> lines{std::string("CPU share of one core, whole recording") +
                                   (windowed ? " then the window:" : ":")};
    for (const Key& key : order) {
        std::string shares = fmt("%6.1f%%", share(get(whole_ms, key), whole.span));
        if (windowed) shares += " " + fmt("%6.1f%%", share(get(window_ms, key), window.span));
        const std::string who = key.first ? "pid " + std::to_string(*key.first) + " " + shown_name(key.second)
                                          : "pid - " + key.second;
        const auto* words = key.first ? roles_of(roles, *key.first) : nullptr;
        const std::string label = words ? " (" + joined(*words) + ")" : "";
        lines.push_back("  " + shares + "  " + who + label);
    }
    return lines;
}

// The runs of consecutive sample numbers long enough to be a stretch.
std::vector<std::vector<int64_t>> ready_stretches(std::vector<int64_t> ready, int64_t min_length) {
    std::sort(ready.begin(), ready.end());
    std::vector<std::vector<int64_t>> runs;
    for (int64_t n : ready) {
        if (!runs.empty() && runs.back().back() + 1 == n)
            runs.back().push_back(n);
        else
            runs.push_back({n});
    }
    std::vector<std::vector<int64_t>> out;
    for (auto& run : runs)
        if (static_cast<int64_t>(run.size()) >= min_length) out.push_back(std::move(run));
    return out;
}

std::string stretch_text(const RunLimits& limits, const std::vector<std::vector<int64_t>>& stretches,
                         const std::map<int64_t, int64_t>& walls,
                         const std::map<int64_t, std::vector<const ProcessRow*>>& by_sample, const Numbers& slices,
                         const std::map<int64_t, int64_t>& switches, int64_t period) {
    if (stretches.empty()) return "no ready stretch";
    const std::vector<int64_t>* longest = &stretches.front();
    auto span = [&](const std::vector<int64_t>& run) { return walls.at(run.back()) - walls.at(run.front()); };
    for (const auto& run : stretches)
        if (span(run) > span(*longest)) longest = &run;
    // A sample's gain covers the slice before it, so the first one's came before the stretch.
    int64_t inside = 0;
    for (size_t i = 1; i < longest->size(); ++i) inside += switches.at((*longest)[i]);
    const double factor = limits.number("report_long_step_factor");
    bool late = false;
    for (size_t i = 1; i < longest->size(); ++i)
        late = late || static_cast<double>(walls.at((*longest)[i]) - walls.at((*longest)[i - 1])) >
                           factor * static_cast<double>(period);
    std::vector<const ProcessRow*> rows;
    for (int64_t n : *longest) {
        const auto f = by_sample.find(n);
        if (f != by_sample.end()) rows.insert(rows.end(), f->second.begin(), f->second.end());
    }
    const auto gains = gained(rows, slices, cpu_of);
    std::vector<std::pair<Key, int64_t>> sorted(gains.begin(), gains.end());
    std::sort(sorted.begin(), sorted.end(), [](const auto& a, const auto& b) {
        if (a.second != b.second) return a.second > b.second;
        return a.first < b.first;
    });
    std::string who;
    for (const auto& [key, ns] : sorted)
        if (ns > 0)
            who += (who.empty() ? "" : ", ") + std::string("pid ") + std::to_string(*key.first) + " " +
                   shown_name(key.second) + " " + ms_text(ns) + " ms";
    return "longest ready stretch: ready in " + std::to_string(longest->size()) + " consecutive samples spanning " +
           ms_text(span(*longest)) + " ms from wall " + wall_text(walls.at(longest->front())) + ", " +
           std::to_string(inside) + " context switch" + (inside == 1 ? "" : "es") + " gained inside" +
           (late ? std::string(", ") + kLateMark : std::string()) +
           ", CPU gained in those samples: " + (who.empty() ? "by nobody" : who);
}

std::vector<std::string> thread_lines(const RunLimits& limits, const Recording& rec, const Window& whole,
                                      const Window& window, const std::vector<int64_t>& pids, const Roles& roles) {
    std::map<int64_t, int64_t> walls;
    for (const Sample& s : rec.samples) walls[s.number] = s.wall;
    std::map<int64_t, std::vector<const ProcessRow*>> by_sample;
    for (const ProcessRow& r : rec.processes) by_sample[r.sample].push_back(&r);
    const int64_t min_length = static_cast<int64_t>(limits.number("report_ready_stretch_min"));
    std::vector<std::string> lines{"threads in the window, out of " + std::to_string(window.samples.size()) +
                                   " samples:"};
    for (int64_t pid : pids) {
        const std::string label = joined(*roles_of(roles, pid));
        std::map<int64_t, std::vector<const ThreadRow*>> by_tid;
        for (const ThreadRow& t : rec.threads)
            if (t.pid == pid && window.numbers.has(t.sample)) by_tid[t.tid].push_back(&t);
        if (by_tid.empty()) lines.push_back("  " + label + " pid " + std::to_string(pid) + ": " + kNoThreadRows);
        for (const auto& [tid, mine] : by_tid) {
            int64_t running = 0;
            std::vector<int64_t> ready;
            std::map<int64_t, int64_t> switches;
            for (const ThreadRow* t : mine) {
                if (t->reads_as == kRunning) ++running;
                if (t->reads_as == kReady) ready.push_back(t->sample);
                switches[t->sample] = t->switches;
            }
            const std::string stretch = stretch_text(limits, ready_stretches(ready, min_length), walls, by_sample,
                                                     whole.slices, switches, rec.period());
            lines.push_back("  " + label + " pid " + std::to_string(pid) + " thread " + std::to_string(tid) +
                            ": running " + std::to_string(running) + ", ready " + std::to_string(ready.size()) + ", " +
                            stretch);
        }
    }
    return lines;
}

struct ClockPair {
    const Sample* earlier;
    const Sample* later;
    int64_t step() const { return *later->clock - *earlier->clock; }
    int64_t wall_gap() const { return later->wall - earlier->wall; }
    int64_t excess() const { return step() - wall_gap(); }
};

// The pairs the clock section reads, and the samples the guard at the top of
// the plan's T6 section dropped. A dropped sample is out of the section, so
// its neighbours pair up; a sample with no clock ends the run, since no
// reading joins the two sides.
void clock_pairs(const std::vector<Sample>& samples, int64_t period, std::vector<ClockPair>& pairs,
                 std::vector<const Sample*>& dropped) {
    const Sample* earlier = nullptr;
    for (const Sample& s : samples) {
        if (!s.clock) {
            earlier = nullptr;
        } else if (*s.after - *s.before > period) {
            dropped.push_back(&s);
        } else {
            if (earlier) pairs.push_back({earlier, &s});
            earlier = &s;
        }
    }
}

// The clock's lead over wall time against its median offset, the way the run
// timing plan's row P36 measured it.
std::string lead_line(const std::vector<const Sample*>& kept) {
    std::vector<int64_t> offsets;
    for (const Sample* s : kept) offsets.push_back(*s->clock - s->wall);
    const double middle = median(offsets);
    size_t high = 0, low = 0;
    for (size_t i = 1; i < offsets.size(); ++i) {
        if (offsets[i] > offsets[high]) high = i;
        if (offsets[i] < offsets[low]) low = i;
    }
    auto rel = [&](size_t i) {
        return fmt("%+.1f", (static_cast<double>(offsets[i]) - middle) / static_cast<double>(kNsPerMs));
    };
    return "clock lead over wall time, against its median offset: largest " + rel(high) + " ms at wall " +
           wall_text(kept[high]->wall) + ", lowest " + rel(low) + " ms at wall " + wall_text(kept[low]->wall);
}

std::vector<std::string> clock_lines(const RunLimits& limits, const Recording& rec, const Window& window) {
    bool any = false;
    for (const Sample& s : rec.samples) any = any || s.clock.has_value();
    if (!any) return {"no clock in this recording"};
    const int64_t period = rec.period();
    std::vector<ClockPair> all_pairs;
    std::vector<const Sample*> all_dropped;
    clock_pairs(rec.samples, period, all_pairs, all_dropped);
    Numbers gone;
    size_t dropped = 0;
    for (const Sample* s : all_dropped) {
        gone.add(s->number);
        if (window.numbers.has(s->number)) ++dropped;
    }
    std::vector<const Sample*> kept;
    for (const Sample& s : window.samples)
        if (s.clock && !gone.has(s.number)) kept.push_back(&s);
    std::vector<ClockPair> pairs;
    for (const ClockPair& p : all_pairs)
        if (window.numbers.has(p.later->number)) pairs.push_back(p);

    std::vector<std::string> lines{"clock reads dropped, their two stamps over one period (" + ms_text(period, "%g") +
                                   " ms) apart: " + std::to_string(dropped)};
    if (kept.empty()) {
        lines.push_back("no clock readings left in the window");
        return lines;
    }
    lines.push_back(lead_line(kept));
    if (pairs.empty()) {
        lines.push_back("clock steps: none in the window");
        return lines;
    }
    std::vector<int64_t> steps;
    for (const ClockPair& p : pairs) steps.push_back(p.step());
    const int percentile = static_cast<int>(limits.number("report_step_percentile"));
    lines.push_back("clock steps: count " + std::to_string(steps.size()) + ", median " +
                    fmt("%.1f", median(steps) / static_cast<double>(kNsPerMs)) + " ms, " + std::to_string(percentile) +
                    "th percentile " +
                    fmt("%.1f", percentile_inclusive(steps, percentile) / static_cast<double>(kNsPerMs)) + " ms");

    const double limit = limits.number("report_long_step_factor") * static_cast<double>(period);
    std::vector<ClockPair> long_pairs;
    for (const ClockPair& p : pairs)
        if (static_cast<double>(std::llabs(p.excess())) > limit) long_pairs.push_back(p);
    lines.push_back("clock steps with an excess over " + fmt("%g", limit / static_cast<double>(kNsPerMs)) +
                    " ms by size: " + std::to_string(long_pairs.size()));
    if (!long_pairs.empty())
        lines.push_back(
            "largest of those, as detail (one step's excess can be the measurement; the lead above judges the game):");
    else
        lines.push_back(kNoLongStep);
    std::stable_sort(long_pairs.begin(), long_pairs.end(),
                     [](const ClockPair& a, const ClockPair& b) { return std::llabs(a.excess()) > std::llabs(b.excess()); });
    const size_t listed = static_cast<size_t>(limits.number("report_longest_listed"));
    for (size_t i = 0; i < long_pairs.size() && i < listed; ++i) {
        const ClockPair& p = long_pairs[i];
        lines.push_back("  wall " + wall_text(p.later->wall) + ": step " + ms_text(p.step()) + " ms, wall gap " +
                        ms_text(p.wall_gap()) + " ms, excess " + ms_text(p.excess(), "%+.1f") + " ms");
    }
    return lines;
}

std::vector<std::pair<Key, int64_t>> nonzero_by_process(const std::map<Key, int64_t>& gains) {
    std::vector<std::pair<Key, int64_t>> out;
    for (const auto& kv : gains)
        if (kv.second > 0) out.push_back(kv);
    std::sort(out.begin(), out.end(), [](const auto& a, const auto& b) {
        if (a.second != b.second) return a.second > b.second;
        return a.first < b.first;
    });
    return out;
}

std::vector<std::string> bytes_lines(const Recording& rec, const Window& window) {
    const auto rows = all_rows(rec);
    const auto read = gained(rows, window.slices, read_of);
    const auto wrote = gained(rows, window.slices, write_of);
    std::map<Key, int64_t> both = read;
    for (const auto& [k, n] : wrote) both[k] += n;
    auto get = [](const std::map<Key, int64_t>& m, const Key& k) {
        const auto f = m.find(k);
        return f == m.end() ? int64_t{0} : f->second;
    };
    std::vector<std::string> lines{"bytes by process in the window:"};
    for (const auto& [key, n] : nonzero_by_process(both))
        lines.push_back("  pid " + std::to_string(*key.first) + " " + shown_name(key.second) + ": read " +
                        std::to_string(get(read, key)) + ", wrote " + std::to_string(get(wrote, key)));
    if (lines.size() == 1) lines.push_back("  none");
    return lines;
}

std::vector<std::string> fault_lines(const Recording& rec, const Window& window) {
    const auto faults = gained(all_rows(rec), window.slices, faults_of);
    // Row P44 of the run timing plan: this column's field is not confirmed yet.
    std::vector<std::string> lines{"hard faults by process in the window (meaning unchecked):"};
    for (const auto& [key, n] : nonzero_by_process(faults))
        lines.push_back("  pid " + std::to_string(*key.first) + " " + shown_name(key.second) + ": " + std::to_string(n));
    if (lines.size() == 1) lines.push_back("  none");
    return lines;
}

}  // namespace

int64_t parse_scaled(const std::string& text, int places) {
    // Split into sign, digits and the power of ten of the last digit.
    size_t i = 0;
    bool negative = false;
    if (i < text.size() && (text[i] == '-' || text[i] == '+')) negative = text[i++] == '-';
    std::string digits;
    int point = -1;
    for (; i < text.size(); ++i) {
        const char c = text[i];
        if (std::isdigit(static_cast<unsigned char>(c)))
            digits += c;
        else if (c == '.' && point < 0)
            point = static_cast<int>(digits.size());
        else
            break;
    }
    int exponent = 0;
    if (i < text.size() && (text[i] == 'e' || text[i] == 'E')) {
        const std::string rest = text.substr(i + 1);
        size_t used = 0;
        try {
            exponent = std::stoi(rest, &used);
        } catch (const std::exception&) {
            used = 0;
        }
        if (used == 0 || used != rest.size()) throw std::invalid_argument("\"" + text + "\" is not a number");
        i = text.size();
    }
    if (digits.empty() || i != text.size()) throw std::invalid_argument("\"" + text + "\" is not a number");
    if (point < 0) point = static_cast<int>(digits.size());
    // The digit at index k stands for 10^(point - 1 - k + exponent); keep the
    // ones at or above 10^-places.
    const int keep = point + exponent + places;  // how many leading digits are whole units
    int64_t value = 0;
    for (int k = 0; k < std::max(keep, 0); ++k) {
        const int d = k < static_cast<int>(digits.size()) ? digits[static_cast<size_t>(k)] - '0' : 0;
        if (value > (INT64_MAX - d) / 10) throw std::invalid_argument("\"" + text + "\" is too large");
        value = value * 10 + d;
    }
    if (keep >= 0 && keep < static_cast<int>(digits.size()) && digits[static_cast<size_t>(keep)] >= '5') ++value;
    return negative ? -value : value;
}

std::string game_documents_dir() {
    return hydra::join_folder(hydra::join_folder(home_folder(), "Documents"), "Clone Hero");
}

std::vector<std::string> report_lines(const RunLimits& limits, const ReportOptions& o) {
    const Recording rec = read_recording(o.folder);
    const int64_t pid = o.pid;
    int64_t thread_samples = 0;
    for (const ThreadRow& t : rec.threads) thread_samples += t.pid == pid;
    const std::string first =
        "the recording holds " + std::to_string(thread_samples) + " thread samples for pid " + std::to_string(pid);
    if (!thread_samples)
        throw Refused(first + "\nrefused: no thread rows for pid " + std::to_string(pid) +
                      ", so this recording is not of that process");
    if (rec.samples.size() < 2)
        throw Refused(first + "\nrefused: " + kSamplesFile + " holds " + std::to_string(rec.samples.size()) +
                      " whole sample" + (rec.samples.size() == 1 ? "" : "s") + ", and a slice needs two");
    const Window whole = window_of(rec.samples, std::nullopt, std::nullopt);
    const Window window = window_of(rec.samples, o.from_ns, o.to_ns);
    if (window.slices.empty())
        throw Refused(first + "\nrefused: no slice ends in that window; the recording runs from wall " +
                      wall_text(rec.samples.front().wall) + " to " + wall_text(rec.samples.back().wall));
    const bool windowed = o.from_ns || o.to_ns;

    std::vector<std::string> lines{first};
    auto add = [&](const std::vector<std::string>& more) { lines.insert(lines.end(), more.begin(), more.end()); };
    add(settings_lines(o.documents_dir));
    add(recording_lines(limits, rec, o.folder, whole));

    Roles roles;
    add_role(roles, pid, "game");
    if (o.worker) {
        add_role(roles, *o.worker, "worker");
        std::optional<int64_t> front;
        add(worker_lines(rec, *o.worker, front));
        if (front) add_role(roles, *front, "front");
    }
    const int64_t recorder = rec.samples.front().recorder_pid;
    add_role(roles, recorder, "recorder");

    if (windowed)
        lines.push_back("window: wall " + wall_text(window.samples.front().wall) + " to " +
                        wall_text(window.samples.back().wall) + ", " + ms_text(window.span) + " ms of slices");
    else
        lines.push_back("window: the whole recording");
    add(cpu_lines(limits, rec, whole, window, windowed, roles));
    std::vector<int64_t> thread_pids;
    for (int64_t p : {pid, o.worker ? static_cast<int64_t>(*o.worker) : int64_t{-1}, recorder})
        if (p >= 0 && std::find(thread_pids.begin(), thread_pids.end(), p) == thread_pids.end()) thread_pids.push_back(p);
    add(thread_lines(limits, rec, whole, window, thread_pids, roles));
    add(clock_lines(limits, rec, window));
    add(bytes_lines(rec, window));
    add(fault_lines(rec, window));
    return lines;
}

int report_command(const std::vector<std::string>& args) {
    ReportOptions o;
    std::vector<std::string> positional;
    for (size_t i = 0; i < args.size(); ++i) {
        const std::string& a = args[i];
        if (a == "--worker" || a == "--from" || a == "--to") {
            if (i + 1 >= args.size()) throw std::invalid_argument(a + " needs a value");
            const std::string& v = args[++i];
            if (a == "--worker")
                o.worker = static_cast<uint32_t>(parse_scaled(v, 0));
            else if (a == "--from")
                o.from_ns = parse_scaled(v, kPlaces);
            else
                o.to_ns = parse_scaled(v, kPlaces);
        } else {
            positional.push_back(a);
        }
    }
    if (positional.size() != 2) throw std::invalid_argument("give the recorder's folder and the game's pid");
    o.folder = positional[0];
    o.pid = static_cast<uint32_t>(parse_scaled(positional[1], 0));
    o.documents_dir = game_documents_dir();
    try {
        const RunLimits limits = RunLimits::beside_exe();
        for (const std::string& line : report_lines(limits, o)) std::cout << line << "\n";
    } catch (const Refused& e) {
        std::cout << e.what() << std::endl;
        return 1;
    }
    std::cout.flush();
    return 0;
}

}  // namespace ch_machine
