#include "replay_ch_compare.h"

#include <algorithm>
#include <cerrno>
#include <cmath>
#include <cstdlib>
#include <limits>
#include <map>
#include <set>
#include <sstream>
#include <stdexcept>

#include "json.hpp"

#include "app/activation_number.h"
#include "core/model.h"        // timing_within_limit
#include "core/note_window.h"  // kWindowBackMs
#include "core/timing.h"
#include "core/unknown_option.h"
#include "core/winstr.h"
#include "ch_machine/note_files.h"
#include "ch_machine/watch_activations.h"

namespace hydra::ch_compare {

// The watch file's column names (ch_machine/watch_activations.h owns them).
namespace wcol = ch_machine::watch_col;

namespace {

using json = nlohmann::json;

// A file that could not be read or compared, or a bad argument: the command
// prints its text as the last line and exits 2.
struct Refused : std::runtime_error {
    using std::runtime_error::runtime_error;
};

// ---- arguments -------------------------------------------------------------

// The flags after the command word: "--name value" pairs. A flag in
// `repeatable` may come more than once; any other flag twice, a flag with no
// value, or a flag not in `allowed` is refused.
std::map<std::string, std::vector<std::string>> parse_flags(const std::vector<std::string>& args,
                                                            const std::set<std::string>& allowed,
                                                            const std::set<std::string>& repeatable) {
    std::map<std::string, std::vector<std::string>> out;
    for (size_t i = 2; i < args.size(); ++i) {
        const std::string& k = args[i];
        if (!allowed.count(k)) throw Refused(unknown_option_line(k));
        if (i + 1 >= args.size()) throw Refused("missing value for " + k);
        std::vector<std::string>& v = out[k];
        if (!v.empty() && !repeatable.count(k)) throw Refused(k + " is given twice");
        v.push_back(args[++i]);
    }
    return out;
}

std::optional<std::string> flag(const std::map<std::string, std::vector<std::string>>& f,
                                const std::string& name) {
    const auto it = f.find(name);
    if (it == f.end()) return std::nullopt;
    return it->second.front();
}

std::string required(const std::map<std::string, std::vector<std::string>>& f,
                     const std::string& name, const std::string& command) {
    const std::optional<std::string> v = flag(f, name);
    if (!v) throw Refused(command + " needs " + name);
    return *v;
}

// ---- numbers as the files write them ----------------------------------------

std::optional<long long> whole_number(const std::string& t) {
    if (t.empty()) return std::nullopt;
    char* end = nullptr;
    errno = 0;
    const long long n = std::strtoll(t.c_str(), &end, 10);
    if (end != t.c_str() + t.size() || errno == ERANGE) return std::nullopt;
    return n;
}

std::optional<double> real_number(const std::string& t) {
    if (t.empty()) return std::nullopt;
    char* end = nullptr;
    errno = 0;
    const double v = std::strtod(t.c_str(), &end);
    if (end != t.c_str() + t.size() || errno == ERANGE) return std::nullopt;
    return v;
}

long long cell_whole(const CsvTable& t, size_t row, size_t col) {
    const std::string& c = t.rows[row][col];
    const std::optional<long long> n = whole_number(c);
    if (!n)
        throw Refused(t.path + " row " + std::to_string(row + 2) + ", column " + t.header[col] +
                      ": \"" + c + "\" is not a whole number");
    return *n;
}

double cell_real(const CsvTable& t, size_t row, size_t col) {
    const std::string& c = t.rows[row][col];
    const std::optional<double> v = real_number(c);
    if (!v)
        throw Refused(t.path + " row " + std::to_string(row + 2) + ", column " + t.header[col] +
                      ": \"" + c + "\" is not a number");
    return *v;
}

// A time in ms as the reports print it: one decimal.
std::string ms_text(double ms) {
    std::ostringstream s;
    s.setf(std::ios::fixed);
    s.precision(1);
    s << ms << " ms";
    return s.str();
}

// ---- files ---------------------------------------------------------------------

json read_json(const std::string& path) {
    std::string text;
    try {
        text = read_file_text(path);
    } catch (const std::exception& e) {
        throw Refused("cannot read " + path + ": " + e.what());
    }
    try {
        return json::parse(text);
    } catch (const std::exception& e) {
        throw Refused(path + " is not valid JSON: " + e.what());
    }
}

// The cells of one CSV line. A cell in double quotes may hold commas, and a
// doubled quote inside it is one quote.
std::vector<std::string> csv_cells(const std::string& line) {
    std::vector<std::string> out;
    std::string cell;
    bool quoted = false;
    for (size_t i = 0; i < line.size(); ++i) {
        const char ch = line[i];
        if (quoted) {
            if (ch == '"' && i + 1 < line.size() && line[i + 1] == '"') { cell += '"'; ++i; }
            else if (ch == '"') quoted = false;
            else cell += ch;
        } else if (ch == '"') {
            quoted = true;
        } else if (ch == ',') {
            out.push_back(std::move(cell));
            cell.clear();
        } else {
            cell += ch;
        }
    }
    out.push_back(std::move(cell));
    return out;
}

// One object field of the score or schedule file, refused by name when absent.
const json& field(const json& j, const std::string& name, const std::string& path) {
    if (!j.is_object() || !j.contains(name)) throw Refused(path + " has no \"" + name + "\"");
    return j.at(name);
}

}  // namespace

size_t CsvTable::column(const std::string& name) const {
    const auto it = std::find(header.begin(), header.end(), name);
    if (it == header.end()) throw Refused(path + " has no column " + name);
    return static_cast<size_t>(it - header.begin());
}

CsvTable read_csv(const std::string& path) {
    std::string text;
    try {
        text = read_file_text(path);
    } catch (const std::exception& e) {
        throw Refused("cannot read " + path + ": " + e.what());
    }
    CsvTable t;
    t.path = path;
    size_t start = 0;
    bool first = true;
    while (start < text.size()) {
        size_t end = text.find('\n', start);
        if (end == std::string::npos) end = text.size();
        std::string line = text.substr(start, end - start);
        start = end + 1;
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty()) continue;
        std::vector<std::string> cells = csv_cells(line);
        if (first) {
            t.header = std::move(cells);
            first = false;
            continue;
        }
        if (cells.size() != t.header.size())
            throw Refused(path + " row " + std::to_string(t.rows.size() + 2) + " has " +
                          std::to_string(cells.size()) + " cells; its header has " +
                          std::to_string(t.header.size()));
        t.rows.push_back(std::move(cells));
    }
    if (first) throw Refused(path + " is empty");
    return t;
}

std::vector<LoggedPress> read_press_log(const std::string& path) {
    const CsvTable t = read_csv(path);
    const size_t chord = t.column("index");
    const size_t judged = t.column("judged_ms");
    const size_t down = t.column("down_frame");
    std::vector<LoggedPress> out;
    out.reserve(t.rows.size());
    for (size_t r = 0; r < t.rows.size(); ++r) {
        LoggedPress p;
        p.chord = static_cast<int>(cell_whole(t, r, chord));
        if (!t.rows[r][judged].empty()) p.judged_ms = cell_real(t, r, judged);
        if (!t.rows[r][down].empty()) p.down_frame = cell_whole(t, r, down);
        out.push_back(p);
    }
    return out;
}

std::vector<FirstPress> first_presses(const std::vector<LoggedPress>& presses) {
    std::map<int, double> earliest;
    for (const LoggedPress& p : presses) {
        if (!p.judged_ms) continue;
        const auto it = earliest.find(p.chord);
        if (it == earliest.end()) earliest.emplace(p.chord, *p.judged_ms);
        else it->second = std::min(it->second, *p.judged_ms);
    }
    std::vector<FirstPress> out;
    out.reserve(earliest.size());
    for (const auto& [chord, ms] : earliest) out.push_back(FirstPress{chord, ms});
    return out;
}

std::vector<FirstPress> planned_first_presses(const std::string& schedule_path) {
    const json schedule = read_json(schedule_path);
    std::map<int, double> chord_ms;
    for (const json& c : field(schedule, "chords", schedule_path))
        chord_ms[field(c, "index", schedule_path).get<int>()] = field(c, "ms", schedule_path).get<double>();
    std::map<int, double> earliest;
    for (const json& p : field(schedule, "presses", schedule_path)) {
        const int chord = field(p, "chord", schedule_path).get<int>();
        const auto at = chord_ms.find(chord);
        if (at == chord_ms.end())
            throw Refused(schedule_path + ": a press names chord " + std::to_string(chord) +
                          ", which \"chords\" does not hold");
        const json& aim = field(p, "aim_ms", schedule_path);
        const double ms = aim.is_null()
            ? field(field(p, "band", schedule_path), "from_ms", schedule_path).get<double>()
            : at->second + aim.get<double>();
        const auto it = earliest.find(chord);
        if (it == earliest.end()) earliest.emplace(chord, ms);
        else it->second = std::min(it->second, ms);
    }
    std::vector<FirstPress> out;
    out.reserve(earliest.size());
    for (const auto& [chord, ms] : earliest) out.push_back(FirstPress{chord, ms});
    return out;
}

std::vector<HydraActivation> score_activations(const std::string& score_path) {
    const json score = read_json(score_path);
    std::map<long long, int> chord_at_tick;
    for (const json& c : field(score, "chords", score_path))
        chord_at_tick[field(c, "tick", score_path).get<long long>()] = field(c, "index", score_path).get<int>();
    std::vector<HydraActivation> out;
    for (const json& a : field(score, "activations", score_path)) {
        HydraActivation h;
        h.number = app::activation_number(out.size());
        h.act_tick = field(a, "act_tick", score_path).get<long long>();
        const auto it = chord_at_tick.find(h.act_tick);
        if (it != chord_at_tick.end()) h.chord = it->second;
        h.deact_ms = field(a, "deact_ms", score_path).get<double>();
        out.push_back(h);
    }
    return out;
}

std::optional<FirstPress> landing_chord(const std::vector<FirstPress>& firsts, double at_ms) {
    for (auto it = firsts.rbegin(); it != firsts.rend(); ++it)
        if (it->ms <= at_ms) return *it;
    return std::nullopt;
}

std::vector<GameActivation> game_activations(const CsvTable& watch) {
    const size_t flag_col = watch.column(wcol::kActive);
    auto active = [&](size_t r) { return ch_machine::sp_flag_set(cell_whole(watch, r, flag_col)); };
    std::vector<GameActivation> found;
    for (const ch_machine::ActivationRows& run : ch_machine::activation_rows(watch.rows.size(), active)) {
        GameActivation a;
        a.number = app::activation_number(found.size());
        a.flip_row = run.flip_row;
        a.drop_row = run.drop_row;
        found.push_back(a);
    }
    return found;
}

double watch_clock_ms(const CsvTable& watch, size_t row) {
    return cell_real(watch, row, watch.column(wcol::kClockS)) * 1000.0;
}

int path_number(int index) { return index + 1; }

namespace {

// ---- ch-compare ------------------------------------------------------------------

const char* clue_word(bool same) { return same ? kClueSame : kClueDiffers; }
const char* verdict_word(bool ok) { return ok ? "pass" : "FAIL"; }

std::string modifiers_text(const std::vector<std::string>& m) {
    if (m.empty()) return "none";
    std::string s;
    for (const std::string& x : m) s += (s.empty() ? "" : ", ") + x;
    return s;
}

int ch_compare(const std::vector<std::string>& args, std::ostream& out) {
    const auto f = parse_flags(args,
                               {"--stats", "--score", "--player-index", "--checksum", "--speed",
                                "--no-fail", "--modifier"},
                               {"--modifier"});
    const std::string stats_path = required(f, "--stats", "ch-compare");
    const std::string score_path = required(f, "--score", "ch-compare");
    int player = 0;
    if (const std::optional<std::string> p = flag(f, "--player-index")) {
        const std::optional<long long> n = whole_number(*p);
        if (!n || *n < 0 || *n > std::numeric_limits<int>::max())
            throw Refused("--player-index takes a whole number from 0, not \"" + *p + "\"");
        player = static_cast<int>(*n);
    }

    // What the run asked the game for. All of them or none: some given and
    // some not is refused before any file is read; none given fails the
    // settings line, since nothing then shows the game played what was asked.
    const std::optional<std::string> checksum = flag(f, "--checksum");
    const std::optional<std::string> speed_text = flag(f, "--speed");
    const std::optional<std::string> no_fail_text = flag(f, "--no-fail");
    const auto mods_it = f.find("--modifier");
    const std::vector<std::string> run_mods =
        mods_it == f.end() ? std::vector<std::string>{} : mods_it->second;
    const bool any = checksum || speed_text || no_fail_text || mods_it != f.end();
    if (any) {
        std::vector<std::string> missing;
        if (!checksum) missing.push_back("--checksum");
        if (!speed_text) missing.push_back("--speed");
        if (!no_fail_text) missing.push_back("--no-fail");
        if (!missing.empty())
            throw Refused("refused: give all of the run's settings, or none; missing: " +
                          modifiers_text(missing));
    }
    std::optional<long long> run_speed;
    std::optional<bool> run_no_fail;
    if (any) {
        run_speed = whole_number(*speed_text);
        if (!run_speed) throw Refused("--speed takes a whole percent, not \"" + *speed_text + "\"");
        if (*no_fail_text != "on" && *no_fail_text != "off")
            throw Refused("--no-fail takes on or off, not \"" + *no_fail_text + "\"");
        run_no_fail = *no_fail_text == "on";
    }

    const json stats = read_json(stats_path);
    const json& players = field(stats, "players", stats_path);
    if (!players.is_array() || player >= static_cast<int>(players.size()))
        throw Refused(stats_path + " has " + std::to_string(players.is_array() ? players.size() : 0) +
                      " players; player index " + std::to_string(player) + " is not one of them");
    const json& p = players.at(static_cast<size_t>(player));
    const json score = read_json(score_path);
    const json& counts = field(score, "counts", score_path);
    const json& final = field(score, "final", score_path);

    const std::string game_src = "(" + stats_path + ", players[" + std::to_string(player) + "])";
    const std::string hydra_src = "(" + score_path + ")";
    auto game_int = [&](const std::string& name) { return field(p, name, stats_path).get<long long>(); };
    auto hydra_int = [&](const json& j, const std::string& name) {
        return field(j, name, score_path).get<long long>();
    };

    // The counts: clues to where a run went off. None of them feeds the
    // verdict (D354 item 6).
    const long long notes = hydra_int(counts, "notes");
    const long long phrases = hydra_int(counts, "sp_phrases");
    for (const char* name : {"total_notes", "notes_hit"}) {
        const long long g = game_int(name);
        out << name << " (clue): " << clue_word(g == notes) << "; game " << g << " " << game_src
            << "; Hydra counts.notes " << notes << " " << hydra_src << "\n";
    }
    for (const char* name : {"sp_phrases_total", "sp_phrases_earned"}) {
        const long long g = game_int(name);
        out << name << " (clue): " << clue_word(g == phrases) << "; game " << g << " " << game_src
            << "; Hydra counts.sp_phrases " << phrases << " " << hydra_src << "\n";
    }

    // The settings guard: each of the four the game wrote against what the
    // run asked for.
    bool settings_ok = true;
    if (!any) {
        settings_ok = false;
        out << "checksum, playback_speed, no_fail, modifiers: FAIL; the run's settings were not "
               "given, so the game's cannot be checked against them\n";
    } else {
        const std::string game_checksum = field(stats, "checksum", stats_path).get<std::string>();
        const long long game_speed = field(stats, "playback_speed", stats_path).get<long long>();
        const bool game_no_fail = field(p, "no_fail", stats_path).get<bool>();
        const std::vector<std::string> game_mods =
            field(p, "modifiers", stats_path).get<std::vector<std::string>>();
        auto line = [&](const char* name, bool same, const std::string& game, const std::string& run) {
            settings_ok = settings_ok && same;
            out << name << ": " << verdict_word(same) << "; game " << game << " " << game_src
                << "; run " << run << "\n";
        };
        line("checksum", game_checksum == *checksum, game_checksum, *checksum);
        line("playback_speed", game_speed == *run_speed, std::to_string(game_speed),
             std::to_string(*run_speed));
        line("no_fail", game_no_fail == *run_no_fail, game_no_fail ? "on" : "off",
             *run_no_fail ? "on" : "off");
        line("modifiers", game_mods == run_mods, modifiers_text(game_mods), modifiers_text(run_mods));
    }

    // Which speed, chart mode and path Hydra's score was worked out for, as
    // the score file names them.
    const long long played = field(stats, "playback_speed", stats_path).get<long long>();
    const std::string mode = score.contains("chartmode") ? score.at("chartmode").get<std::string>() : "";
    if (!score.contains("speed_percent")) {
        out << "speed (clue): " << kClueUnknown << "; game playback_speed " << played << " " << game_src
            << "; Hydra's score names no speed_percent " << hydra_src << "\n";
    } else {
        const long long hs = score.at("speed_percent").get<long long>();
        out << "speed (clue): " << clue_word(played == hs) << "; game playback_speed " << played << " "
            << game_src << "; Hydra's score is for speed_percent " << hs << ", chart mode \"" << mode
            << "\" " << hydra_src << "\n";
    }
    if (score.contains("path_source")) {
        const json& ps = score.at("path_source");
        const int index = field(ps, "index", score_path).get<int>();
        out << "path (reported): Hydra's score is for path " << path_number(index) << " of "
            << field(ps, "file", score_path).get<std::string>() << " " << hydra_src << "\n";
    } else {
        out << "path (reported): Hydra's score names no path file " << hydra_src << "\n";
    }

    // The score: the one count that decides, with the settings (D354 item 6).
    // final.total is what `hydra_replay score` wrote from ReplayScore::total().
    const long long game_score = game_int("score");
    const long long hydra_total = hydra_int(final, "total");
    const bool score_ok = game_score == hydra_total;
    out << "score: " << verdict_word(score_ok) << "; game " << game_score << " " << game_src
        << "; Hydra final.total " << hydra_total << " " << hydra_src << "\n";

    const long long accents = game_int("accent_notes_hit");
    const long long ghosts = game_int("ghost_notes_hit");
    const long long h_accents = hydra_int(counts, "accents");
    const long long h_ghosts = hydra_int(counts, "ghosts");
    out << "accent_notes_hit, ghost_notes_hit (clue): "
        << clue_word(accents == h_accents && ghosts == h_ghosts) << "; game " << accents
        << " accents, " << ghosts << " ghosts " << game_src << "; Hydra counts.accents " << h_accents
        << ", counts.ghosts " << h_ghosts << " " << hydra_src << "\n";

    const long long acts = game_int("sp_activations");
    const long long h_acts = static_cast<long long>(field(score, "activations", score_path).size());
    out << "sp_activations (clue): " << clue_word(acts == h_acts) << "; game " << acts << " "
        << game_src << "; Hydra activations " << h_acts << " " << hydra_src << "\n";

    out << "base_score (reported): game base_score " << game_int("base_score") << ", note_score "
        << game_int("note_score") << " " << game_src << "; Hydra base_score "
        << field(score, "base_score", score_path).get<long long>() << " " << hydra_src << "\n";

    const bool pass = score_ok && settings_ok;
    out << "result: " << verdict_word(pass)
        << " (the score line and the settings lines decide; every clue line is information)\n";
    return pass ? 0 : 1;
}

// ---- ch-sp-compare ----------------------------------------------------------------

// Each watch row against the game's own can-activate test (SP-16 on
// docs/clone-hero/05-star-power.md): the flag clear and the amount at or past
// the game's half of the meter.
std::vector<bool> game_ready_rows(const CsvTable& w) {
    const size_t flag_col = w.column(wcol::kActive);
    const size_t half_col = w.column(wcol::kHalf);
    const size_t amount_col = w.column(wcol::kAmount);
    std::vector<bool> out(w.rows.size());
    for (size_t r = 0; r < w.rows.size(); ++r)
        out[r] = !ch_machine::sp_flag_set(cell_whole(w, r, flag_col)) &&
                 ch_machine::sp_amount_ready(cell_whole(w, r, half_col), cell_whole(w, r, amount_col));
    return out;
}

// The earliest first press among the chords after `chord` in chart order:
// from that press on, a flag belongs to a later chord (landing_chord). Unset
// when no later chord has one. `after_min[i]` is the earliest first press
// among firsts[i..].
std::optional<FirstPress> next_first_press(const std::vector<FirstPress>& firsts,
                                           const std::vector<size_t>& after_min,
                                           std::optional<int> chord) {
    size_t from = 0;
    if (chord) {
        const auto it = std::upper_bound(firsts.begin(), firsts.end(), *chord,
                                         [](int c, const FirstPress& f) { return c < f.chord; });
        from = static_cast<size_t>(it - firsts.begin());
    }
    if (from >= firsts.size()) return std::nullopt;
    return firsts[after_min[from]];
}

// The ready line's early-fill part, read from the schedule as written: when
// the activation's "early_fill" says its fill is an early fill
// ("e_critical"), the judge target of its ready chord's first "early_fill"
// press (the chord's ms plus the press's aim_ms). Which activations get that
// press, and where it goes, are tools/replay_schedule.h's; this works neither
// out. Empty when the file says the fill is not an early fill.
//
// The rule name the schedule writes on such a press (replay_schedule.cpp).
const char* const kEarlyFillRule = "early_fill";

std::string early_fill_text(const json& act, const json& schedule,
                            const std::map<int, std::pair<long long, double>>& chord_at,
                            const std::string& schedule_path) {
    if (!act.is_object() || !act.contains("early_fill"))
        return "; the schedule records no early fill for it (no \"early_fill\"), so no early-fill press is read";
    const json& ef = act.at("early_fill");
    if (!field(ef, "e_critical", schedule_path).get<bool>()) return "";
    const json& ready_chord = field(ef, "ready_chord", schedule_path);
    if (ready_chord.is_null())
        return "; its fill is an early fill, but the schedule names no ready chord (early_fill.ready_chord null)";
    const int chord = ready_chord.get<int>();
    const auto at = chord_at.find(chord);
    if (at == chord_at.end())
        return "; its fill is an early fill, but its ready chord " + std::to_string(chord) +
               " is not in the schedule's chords";
    for (const json& p : field(schedule, "presses", schedule_path)) {
        if (field(p, "chord", schedule_path).get<int>() != chord) continue;
        if (field(p, "rule", schedule_path).get<std::string>() != kEarlyFillRule) continue;
        const json& aim = field(p, "aim_ms", schedule_path);
        if (aim.is_null())
            return "; its fill is an early fill, and the early_fill press of chord " + std::to_string(chord) +
                   " has no aim_ms";
        return "; its fill is an early fill: the early_fill press of chord " + std::to_string(chord) +
               " judged at " + ms_text(at->second.second + aim.get<double>()) + " (the chord's ms plus its aim_ms)";
    }
    return "; its fill is an early fill, but the schedule holds no early_fill press of its ready chord " +
           std::to_string(chord);
}

int ch_sp_compare(const std::vector<std::string>& args, std::ostream& out) {
    const auto f = parse_flags(args, {"--watch", "--score", "--schedule", "--press-log"}, {});
    const std::string watch_path = required(f, "--watch", "ch-sp-compare");
    const std::string score_path = required(f, "--score", "ch-sp-compare");
    const std::string schedule_path = required(f, "--schedule", "ch-sp-compare");
    const std::optional<std::string> press_path = flag(f, "--press-log");

    const CsvTable watch = read_csv(watch_path);
    const std::vector<HydraActivation> hydra_acts = score_activations(score_path);
    const json schedule = read_json(schedule_path);
    const json& acts = field(schedule, "activations", schedule_path);
    const json& chords = field(schedule, "chords", schedule_path);

    std::map<int, std::pair<long long, double>> chord_at;  // index -> (tick, ms)
    for (const json& c : chords)
        chord_at[field(c, "index", schedule_path).get<int>()] = {
            field(c, "tick", schedule_path).get<long long>(), field(c, "ms", schedule_path).get<double>()};
    auto chord_text = [&](int index) {
        const auto it = chord_at.find(index);
        if (it == chord_at.end()) return "chord " + std::to_string(index) + " (not in the schedule)";
        return "chord " + std::to_string(index) + " (tick " + std::to_string(it->second.first) + ", " +
               ms_text(it->second.second) + ")";
    };

    // The press times a flag is landed by: the game's judged times from the
    // press log, or with none given the schedule's planned times.
    std::vector<FirstPress> firsts;
    if (press_path) {
        const std::vector<LoggedPress> presses = read_press_log(*press_path);
        firsts = first_presses(presses);
        size_t unjudged = 0;
        for (const LoggedPress& p : presses) unjudged += p.judged_ms ? 0 : 1;
        out << "press times: the game's judged times (judged_ms) from " << *press_path << ": "
            << firsts.size() << " chords with a judged time; " << unjudged
            << " press rows with none, whose chords no flag can belong to\n";
    } else {
        firsts = planned_first_presses(schedule_path);
        out << "press times: planned, from " << schedule_path << ": " << firsts.size()
            << " chords; no press log given, so a press the game judged a little before its plan can "
               "read as missed\n";
    }
    std::vector<size_t> after_min(firsts.size());
    for (size_t i = firsts.size(); i-- > 0;)
        after_min[i] = (i + 1 < firsts.size() && firsts[after_min[i + 1]].ms < firsts[i].ms)
                           ? after_min[i + 1] : i;

    const std::vector<GameActivation> game = game_activations(watch);
    std::vector<double> clocks(watch.rows.size());
    for (size_t r = 0; r < watch.rows.size(); ++r) clocks[r] = watch_clock_ms(watch, r);
    const size_t mult_col = watch.column(wcol::kMult);
    const size_t end_col = watch.column(wcol::kEndS);
    out << "activations: game " << game.size() << " (" << watch_path << "), Hydra " << hydra_acts.size()
        << " (" << score_path << ")\n";

    for (size_t k = 0; k < game.size(); ++k) {
        const GameActivation& a = game[k];
        const double flip_ms = clocks[a.flip_row];
        out << "activation " << a.number << " at " << ms_text(flip_ms) << ": ";
        if (a.flip_row == 0) {
            out << "already on at the watch's first row; its start was not seen\n";
            continue;
        }
        const std::optional<FirstPress> landed = landing_chord(firsts, flip_ms);
        if (landed) out << chord_text(landed->chord) << ", its first press at " << ms_text(landed->ms);
        else out << "no chord pressed at or before the flag turned on";
        if (k < hydra_acts.size()) {
            const HydraActivation& want = hydra_acts[k];
            out << "; Hydra's activation " << want.number << ": ";
            if (!want.chord) {
                out << "on no chord of the score (act_tick " << want.act_tick << ")\n";
            } else {
                out << chord_text(*want.chord) << "; "
                    << (landed && landed->chord == *want.chord ? "the same chord" : "another chord") << "\n";
            }
        } else {
            out << "; Hydra's path has no activation " << app::activation_number(k) << "\n";
        }

        // The shown multiplier on the row before the flip and on the flip
        // row, and the first row it reads doubled (kStarPowerMultiplier)
        // before a later chord's first press.
        const long long before = cell_whole(watch, a.flip_row - 1, mult_col);
        const long long on_flip = cell_whole(watch, a.flip_row, mult_col);
        const std::optional<int> landed_chord_index =
            landed ? std::optional<int>(landed->chord) : std::optional<int>();
        const std::optional<FirstPress> next = next_first_press(firsts, after_min, landed_chord_index);
        std::optional<size_t> doubled;
        for (size_t r = a.flip_row; r < watch.rows.size(); ++r) {
            if (next && clocks[r] >= next->ms) break;
            if (cell_whole(watch, r, mult_col) == before * kStarPowerMultiplier) { doubled = r; break; }
        }
        out << "  multiplier: " << before << " on the row before, " << on_flip << " on the flip row; ";
        if (doubled) out << "first " << before * kStarPowerMultiplier << " at " << ms_text(clocks[*doubled]);
        else out << "never " << before * kStarPowerMultiplier << " before "
                 << (next ? chord_text(next->chord) + "'s first press at " + ms_text(next->ms) : "the last row");
        out << "\n";

        // Where the flag cleared, beside where Hydra's Star Power is over as
        // played (the schedule's window_end_ms) and its deactivation node
        // (the score's deact_ms).
        out << "  flag ";
        if (a.drop_row) out << "cleared at " << ms_text(clocks[*a.drop_row]);
        else out << "still set at the last row";
        out << ", the game's end time on the last set row "
            << ms_text(cell_real(watch, a.drop_row ? *a.drop_row - 1 : watch.rows.size() - 1, end_col) * 1000.0);
        if (k < acts.size()) {
            const json& we = field(acts.at(k), "window_end_ms", schedule_path);
            out << "; Hydra's Star Power over at "
                << (we.is_null() ? std::string("no time (window_end_ms null)") : ms_text(we.get<double>()));
        }
        if (k < hydra_acts.size())
            out << (k < acts.size() ? ", " : "; Hydra's ") << "deactivation node "
                << ms_text(hydra_acts[k].deact_ms);
        out << "\n";
    }
    for (size_t k = game.size(); k < hydra_acts.size(); ++k) {
        const HydraActivation& want = hydra_acts[k];
        out << "Hydra's activation " << want.number << " ("
            << (want.chord ? chord_text(*want.chord)
                           : "on no chord of the score (act_tick " + std::to_string(want.act_tick) + ")")
            << "): the game made no activation " << want.number << "\n";
    }

    // The ready lines: for each of Hydra's activations, its ready point from
    // the schedule beside the first row the game was ready, between the
    // chord of the activation before it (or the song's start) and its own.
    const size_t amount_col = watch.column(wcol::kAmount);
    const size_t half_col = watch.column(wcol::kHalf);
    const std::vector<bool> ready_rows = game_ready_rows(watch);
    double since_ms = 0.0;
    for (size_t k = 0; k < acts.size(); ++k) {
        const json& act = acts.at(k);
        const json& ready = field(act, "sp_ready_ms", schedule_path);
        const std::string hydra = ready.is_null()
            ? std::string("no ready point in the schedule")
            : "Hydra ready at " + ms_text(ready.get<double>()) + " (the schedule's sp_ready_ms)";
        out << "ready for activation " << app::activation_number(k) << ": " << hydra
            << early_fill_text(act, schedule, chord_at, schedule_path) << "; ";
        const json& wc = field(act, "chord", schedule_path);
        const auto it = wc.is_null() ? chord_at.end() : chord_at.find(wc.get<int>());
        if (it == chord_at.end()) {
            out << "its chord is not in the schedule, so no game row was read\n";
            continue;
        }
        const double until_ms = it->second.second;
        std::optional<size_t> first_ready;
        for (size_t r = 0; r < watch.rows.size(); ++r) {
            if (clocks[r] < since_ms || clocks[r] > until_ms) continue;
            if (ready_rows[r]) { first_ready = r; break; }
        }
        if (first_ready)
            out << "the game first ready at " << ms_text(clocks[*first_ready]) << " (" << wcol::kAmount << " "
                << watch.rows[*first_ready][amount_col] << ", " << wcol::kHalf << " " << watch.rows[*first_ready][half_col]
                << ")\n";
        else
            out << "the game was not ready before its chord\n";
        since_ms = until_ms;
    }
    return 0;
}

// ---- ch-hit-report -------------------------------------------------------------------

std::string frame_presses_text(const std::map<long long, std::vector<int>>& by_frame,
                               std::optional<long long> frame) {
    const auto it = frame ? by_frame.find(*frame) : by_frame.end();
    if (it == by_frame.end()) return "no press went down on its frame";
    std::string s = it->second.size() > 1 ? "its frame's presses were for chord " : "its frame's press was for chord ";
    for (size_t i = 0; i < it->second.size(); ++i) s += (i ? ", " : "") + std::to_string(it->second[i]);
    return s;
}

int ch_hit_report(const std::vector<std::string>& args, std::ostream& out) {
    const auto f = parse_flags(args, {"--hits", "--misses", "--press-log"}, {});
    const std::string hits_path = required(f, "--hits", "ch-hit-report");
    const std::string press_path = required(f, "--press-log", "ch-hit-report");
    const std::optional<std::string> misses_path = flag(f, "--misses");

    // The presses by the frame they went down on, in the log's order.
    std::map<long long, std::vector<int>> by_frame;
    for (const LoggedPress& p : read_press_log(press_path))
        if (p.down_frame) by_frame[*p.down_frame].push_back(p.chord);

    const CsvTable hits = read_csv(hits_path);
    const size_t kind = hits.column("kind");
    const size_t frame = hits.column("frame");
    const size_t clock = hits.column("engine_clock_s");
    auto row_frame = [&](const CsvTable& t, size_t r, size_t col) -> std::optional<long long> {
        if (t.rows[r][col].empty()) return std::nullopt;
        return cell_whole(t, r, col);
    };
    auto at_text = [&](size_t r) {
        const std::string& fr = hits.rows[r][frame];
        return "frame " + (fr.empty() ? std::string("none") : fr) + ", clock " + hits.rows[r][clock] + " s";
    };

    std::vector<std::string> unpressed, overhits, breaks, activations;
    std::vector<size_t> break_rows;  // worded once every miss is read
    size_t hit_count = 0;
    std::map<long long, std::vector<std::string>> beside;  // frame -> misses and overhits on it
    for (size_t r = 0; r < hits.rows.size(); ++r) {
        const std::string& k = hits.rows[r][kind];
        const std::optional<long long> fr = row_frame(hits, r, frame);
        if (k == "hit") {
            ++hit_count;
            if (!fr || !by_frame.count(*fr))
                unpressed.push_back("hit: note at " + hits.rows[r][hits.column("note_time_s")] + " s, pad " +
                                    hits.rows[r][hits.column("pad")] + ", flags " +
                                    hits.rows[r][hits.column("flags")] + "; " + at_text(r) + "; " +
                                    frame_presses_text(by_frame, fr));
        } else if (k == "overhit") {
            overhits.push_back("pads " + hits.rows[r][hits.column("pads")] + "; " + at_text(r) + "; " +
                               frame_presses_text(by_frame, fr));
            if (fr) beside[*fr].push_back("the overhit of pads " + hits.rows[r][hits.column("pads")]);
        } else if (k == "combo_break") {
            break_rows.push_back(r);
        } else if (k == "activation") {
            activations.push_back("meter " + hits.rows[r][hits.column("meter")] + "; " + at_text(r) + "; " +
                                  frame_presses_text(by_frame, fr));
        } else {
            throw Refused(hits_path + " row " + std::to_string(r + 2) + " has kind \"" + k +
                          "\", which is none of hit, overhit, combo_break, activation");
        }
    }

    std::vector<std::string> miss_lines;
    if (misses_path) {
        const CsvTable misses = read_csv(*misses_path);
        const size_t mframe = misses.column("frame");
        for (size_t r = 0; r < misses.rows.size(); ++r) {
            const std::optional<long long> fr = row_frame(misses, r, mframe);
            const std::string& outcome = misses.rows[r][misses.column("outcome")];
            const std::string note = misses.rows[r][misses.column("note_time_ms")];
            const std::string pad = misses.rows[r][misses.column("pad")];
            miss_lines.push_back(outcome + ", note at " + note + " ms, pad " + pad + " (" +
                                 misses.rows[r][misses.column("pad_word")] + "); frame " +
                                 (fr ? std::to_string(*fr) : std::string("none")) + ", clock " +
                                 misses.rows[r][misses.column("engine_clock_ms")] + " ms; " +
                                 frame_presses_text(by_frame, fr));
            if (fr) beside[*fr].push_back("the " + outcome + " row of the note at " + note + " ms on pad " + pad);
        }
    }
    for (const size_t r : break_rows) {
        const std::optional<long long> fr = row_frame(hits, r, frame);
        const auto it = fr ? beside.find(*fr) : beside.end();
        std::string line = "streak " + hits.rows[r][hits.column("streak_before")] + " broken; " + at_text(r) + ": ";
        if (it == beside.end()) {
            line += "no miss trace row or overhit on its frame";
        } else {
            line += "beside ";
            for (size_t i = 0; i < it->second.size(); ++i) line += (i ? "; " : "") + it->second[i];
        }
        breaks.push_back(std::move(line));
    }

    out << "Hit report: " << hit_count << " hits, " << overhits.size() << " overhits, " << breaks.size()
        << " combo breaks, " << activations.size() << " activations (" << hits_path << "); "
        << miss_lines.size() << " miss trace rows ("
        << (misses_path ? *misses_path : std::string("no miss trace given")) << "); presses on "
        << by_frame.size() << " frames (" << press_path << ")\n";
    auto section = [&](const char* title, const std::vector<std::string>& lines) {
        out << title << ": " << lines.size() << "\n";
        for (const std::string& l : lines) out << "  " << l << "\n";
    };
    section("Hits with no press down on their frame", unpressed);
    section("Overhits", overhits);
    section("Miss trace rows", miss_lines);
    section("Combo breaks", breaks);
    section("Activations", activations);
    return 0;
}

// ---- ch-note-counts ----------------------------------------------------------------

// The song times of a note trace's calls, in ms, in the order the agent sent
// them. Each line of the trace log is one Frida message; a call is a `send`
// payload carrying `call` and `songTime` (agent/trace.ts owns the shape),
// and songTime is in seconds, the game's unit.
std::vector<double> trace_call_ms(const std::string& path) {
    std::string text;
    try {
        text = read_file_text(path);
    } catch (const std::exception& e) {
        throw Refused("cannot read " + path + ": " + e.what());
    }
    std::vector<double> out;
    std::istringstream lines(text);
    std::string line;
    int number = 0;
    while (std::getline(lines, line)) {
        ++number;
        if (line.find_first_not_of(" \t\r") == std::string::npos) continue;
        const json message = json::parse(line, nullptr, false);
        if (message.is_discarded())
            throw Refused(path + " line " + std::to_string(number) + " is not valid JSON");
        if (!message.is_object() || !message.contains("payload")) continue;
        const json& payload = message["payload"];
        if (!payload.is_object() || !payload.contains("call")) continue;
        if (!payload.contains("songTime") || !payload["songTime"].is_number())
            throw Refused(path + " line " + std::to_string(number) + " is a call with no numeric songTime");
        out.push_back(payload["songTime"].get<double>() * 1000.0);
    }
    return out;
}

// The times of a note list, in ms, in list order.
std::vector<double> note_ms(const std::vector<ch_machine::FileNote>& notes) {
    std::vector<double> out;
    for (const ch_machine::FileNote& n : notes) out.push_back(n.ms);
    return out;
}

// The note times of a probe song's manifest.json, in ms (ch_machine/note_files.h
// reads the list).
std::vector<double> manifest_note_ms(const std::string& path) {
    const json manifest = read_json(path);
    try {
        return note_ms(ch_machine::manifest_notes(manifest, path, ch_machine::NoteIndex::optional));
    } catch (const ch_machine::NoteFileError& e) {
        throw Refused(e.what());
    }
}

// The chord times of a `hydra_replay score` file, in ms, one note per chord
// (ch_machine/note_files.h reads the list).
std::vector<double> score_note_ms(const std::string& path) {
    const json score = read_json(path);
    try {
        return note_ms(ch_machine::score_chords(score, path, ch_machine::NoteIndex::optional));
    } catch (const ch_machine::NoteFileError& e) {
        throw Refused(e.what());
    }
}

// Whether any of `others` lies within the note window's back edge of `t`,
// either side. The limit and the comparison are Hydra's (note_window.h's
// kWindowBackMs, model.h's timing_within_limit).
bool any_within_window(double t, const std::vector<double>& others) {
    for (const double o : others)
        if (timing_within_limit(std::fabs(t - o), kWindowBackMs)) return true;
    return false;
}

int ch_note_counts(const std::vector<std::string>& args, std::ostream& out) {
    const auto f = parse_flags(args, {"--trace", "--manifest", "--score", "--since"}, {});
    const std::string trace_path = required(f, "--trace", "ch-note-counts");
    // The notes come from a probe song's manifest or from a score file: one of
    // the two, never both.
    const std::optional<std::string> manifest_path = flag(f, "--manifest");
    const std::optional<std::string> score_path = flag(f, "--score");
    if (manifest_path.has_value() == score_path.has_value())
        throw Refused("ch-note-counts needs exactly one of --manifest <manifest.json> and --score <score.json>");
    long long since = 0;
    if (const std::optional<std::string> s = flag(f, "--since")) {
        const std::optional<long long> n = whole_number(*s);
        if (!n || *n < 0) throw Refused("--since needs a whole number of 0 or more, not \"" + *s + "\"");
        since = *n;
    }
    const std::vector<double> calls = trace_call_ms(trace_path);
    const std::vector<double> notes = manifest_path ? manifest_note_ms(*manifest_path) : score_note_ms(*score_path);
    const size_t first = std::min(calls.size(), static_cast<size_t>(since));
    const std::vector<double> counted(calls.begin() + static_cast<std::ptrdiff_t>(first), calls.end());

    // A call is within the window of its nearest note exactly when it is
    // within the window of some note, so no line-up is needed here.
    int calls_within = 0;
    for (const double c : counted)
        if (any_within_window(c, notes)) ++calls_within;
    int notes_alone = 0;
    for (const double n : notes)
        if (!any_within_window(n, calls)) ++notes_alone;

    std::ostringstream limit;
    limit << kWindowBackMs;
    out << "calls within " << limit.str() << " ms of their nearest note (kWindowBackMs): " << calls_within << " of "
        << counted.size() << "\n";
    out << "notes with no call within " << limit.str() << " ms: " << notes_alone << " of " << notes.size() << "\n";
    return 0;
}

// Runs one command, turning a refusal or an unreadable file into exit 2.
int guarded(int (*command)(const std::vector<std::string>&, std::ostream&),
            const std::vector<std::string>& args, std::ostream& out) {
    try {
        return command(args, out);
    } catch (const json::exception& e) {
        out << "not compared: a file holds a field of the wrong kind: " << e.what() << "\n";
        return 2;
    } catch (const std::exception& e) {
        out << "not compared: " << e.what() << "\n";
        return 2;
    }
}

}  // namespace

int run_ch_compare(const std::vector<std::string>& args, std::ostream& out) {
    return guarded(ch_compare, args, out);
}

int run_ch_sp_compare(const std::vector<std::string>& args, std::ostream& out) {
    return guarded(ch_sp_compare, args, out);
}

int run_ch_hit_report(const std::vector<std::string>& args, std::ostream& out) {
    return guarded(ch_hit_report, args, out);
}

int run_ch_note_counts(const std::vector<std::string>& args, std::ostream& out) {
    return guarded(ch_note_counts, args, out);
}

const char* ch_compare_usage() {
    return "  hydra_replay ch-compare --stats <scorestats.json> --score <score.json>\n"
           "                     [--player-index N] [--checksum <md5> --speed N --no-fail on|off\n"
           "                     [--modifier NAME]...]\n"
           "  hydra_replay ch-sp-compare --watch <sp_watch.csv> --score <score.json>\n"
           "                     --schedule <schedule.json> [--press-log <press.csv>]\n"
           "  hydra_replay ch-hit-report --hits <hits.csv> --press-log <press.csv>\n"
           "                     [--misses <misses.csv>]\n"
           "  hydra_replay ch-note-counts --trace <trace.jsonl>\n"
           "                     (--manifest <manifest.json> | --score <score.json>) [--since N]\n"
           "ch-compare passes a Clone Hero run when the game's score equals the score\n"
           "file's final.total and the game played the checksum, speed, no-fail and\n"
           "modifiers the run asked for (D354 item 6); its other lines are clues.\n"
           "ch-sp-compare lines up the watch's Star Power flags with the score's\n"
           "activations and the schedule's ready points, landing each flag by the press\n"
           "log's judged times or, with no press log, the schedule's planned ones;\n"
           "ch-hit-report joins the hit and miss traces\n"
           "to the presses by frame. Both state what the files hold and exit 0.\n";
}

}  // namespace hydra::ch_compare
