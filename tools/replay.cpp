// hydra_replay — price an arbitrary Star Power path, chord by chord.
//
// The GUI only ever shows the paths the search found. This tool answers the
// other question: "what is MY path worth, and where does each point come
// from?" It has four modes.
//
//   score     Walk a chart under a list of activation windows and dump every
//             chord with its own score breakdown, its running totals, and
//             whether it fell under Star Power. The windows come either from
//             --acts, typed by hand, or from --path, read straight out of a
//             file `dump` or `target` wrote so that nothing is retyped and
//             the squeeze-out offsets survive.
//   dump      Analyze the chart and print the paths the engine found, with
//             each activation's deactivation node resolved to a tick — the
//             input `score` wants.
//   target    Hand the engine an activation set -- "activate at exactly these
//             fill ticks and nowhere else" -- and get that path back priced the
//             engine's own way, with deactivation nodes, SP meters and squeeze
//             variants stamped as usual. Given whole windows (--path or --acts,
//             as score takes them) it pins each window's end too and returns
//             just that path. What `dump` gives you for the paths a search
//             happened to keep, this gives you for the path you name.
//   selfcheck Re-analyze the test corpus, replay every path the engine found,
//             and prove the replay's six score categories match the engine's
//             own. This is what keeps `score` honest. It also hands each path
//             back to target as a full pin, which must return it unchanged.
//
// The scoring itself lives in core/replay.h so this tool and tests/test_replay
// share one implementation.

#include <algorithm>
#include <cctype>
#include <cerrno>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <stdexcept>
#include <exception>
#include <filesystem>
#include <fstream>
#include <limits>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "json.hpp"

#include "app/analysis.h"
#include "app/config.h"
#include "app/dynamics_breakdown.h"
#include "app/ini_errors.h"
#include "app/rules_file.h"
#include "core/model.h"
#include "core/replay.h"
#include "core/squeeze_rating.h"
#include "core/strutil.h"
#include "core/unknown_option.h"
#include "core/winstr.h"
#include "replay_json.h"
#include "replay_far.h"
#include "replay_find.h"
#include "replay_schedule.h"
#include "replay_ch_compare.h"
#include "corpus_util.h"
#include "parse/chart_files.h"
#include "parse/song.h"
#include "search/pather.h"

using namespace hydra;
using json = nlohmann::json;

namespace {

// ---- argument plumbing ---------------------------------------------------

struct Args {
    std::string command;
    std::string chart;
    std::string out;
    // The setting flags. Each is absent until typed: settings_from starts
    // from app::Settings, the app's own defaults, and changes only these.
    std::optional<std::string> cap;
    std::optional<std::string> ms;
    std::optional<std::string> depth_mode;
    std::optional<int> depth;
    std::optional<std::string> efill;
    std::optional<std::string> speed;
    std::optional<std::string> margin;  // --margin: schedule only (schedule::margin_from_flag)
    bool rooms = false;  // --rooms: schedule only (schedule::rooms_json)
    bool safe_paths = false;  // --safe-paths: the app's "Safe paths" on
    std::optional<bool> prodrums;
    std::optional<bool> bass2x;
    std::optional<bool> noteshuffle;
    std::optional<std::string> difficulty;
    std::string acts;
    std::string path;   // a dump/target JSON file to read a path out of
    int index = 0;      // which entry of that file's "paths" array
    std::string ticks;
    bool pretty = false;
    bool legacy_fills = false;
    std::optional<std::string> rules_path;  // --rules; unset = app::default_rules_path()
    core::Rules rules;       // loaded once in main, before any command runs
};

void usage() {
    std::printf(
        "hydra_replay — score an arbitrary Star Power path, engine-exactly.\n\n"
        "  hydra_replay score --chart <file> [--acts \"actTick:deactTick[:sqoutMs],...\"]\n"
        "                     [--path <dump-or-target.json>] [--index N]\n"
        "                     [--out <json>] [--pretty] [--prodrums 0|1] [--bass2x 0|1]\n"
        "                     [--difficulty expert|hard|medium|easy]\n"
        "                     [--speed N] [--safe-paths]\n"
        "  hydra_replay dump  --chart <file> [--cap N] [--efill N]\n"
        "                     [--ms N|off] [--depth-mode scores|points] [--depth N]\n"
        "                     [--out <json>] [--pretty] [--legacy-fills]\n"
        "                     [--speed N] [--safe-paths]\n"
        "  hydra_replay target --chart <file> [--ticks \"t1,t2,...\"]\n"
        "                     [--acts \"actTick:deactTick[:sqoutMs],...\"]\n"
        "                     [--path <dump-or-target.json>] [--index N] [--cap N]\n"
        "                     [--efill N]\n"
        "                     [--out <json>] [--pretty] [--prodrums 0|1] [--bass2x 0|1]\n"
        "                     [--difficulty expert|hard|medium|easy] [--legacy-fills]\n"
        "                     [--speed N] [--safe-paths]\n"
        "  hydra_replay schedule --chart <file> --path <dump-or-target.json> [--index N]\n"
        "                     [--out <json>] [--pretty]\n"
        "                     [--prodrums 0|1] [--bass2x 0|1] [--legacy-fills]\n"
        "                     [--speed N] [--safe-paths] [--margin N | --rooms]\n"
        "  hydra_replay selfcheck [--chart <file>] [--verbose]\n"
        "  hydra_replay limits [--song <folder>] [--out <json>] [--pretty]\n"
        "%s\n"
        "%s\n"
        "schedule writes the press schedule the auto-player sends for one path of\n"
        "a dump: each activation's SP-end steps and the chord each end moves with,\n"
        "each squeeze's end, anchor and stored ratios, and each chord's window side,\n"
        "gems and the windows that paid it (tools/replay_schedule.h). Each press\n"
        "has a range from its engine band and the margin, cut by the pad order and\n"
        "its chord's group order; each squeeze's anchor is judged inside the span\n"
        "its ends leave every press, on the equal split when the span holds it.\n"
        "A skipped fill's chord sends the gems kept_gems there names.\n"
        "--margin N, read by schedule only, is the safety margin in played ms\n"
        "every press but an anchor keeps after the first point it can be\n"
        "judged and before any Star Power end or fill deadline that must judge\n"
        "it. Without it the margin is %.0f ms (kDefaultMarginMs, the user's\n"
        "ruling). It takes a number of ms, 0 or more, a fraction such as 0.35\n"
        "included; a negative number or text that is not a number is refused.\n"
        "The file records it as \"margin_ms\". When some press has no time\n"
        "left, the schedule stops and names every such press at once.\n"
        "--rooms, read by schedule only, prints each press's earliest and\n"
        "latest judge time at margin 0 instead of the schedule, the press with\n"
        "the least time first. It cannot be given with --margin.\n"
        "Omitting both --acts and --path scores the chart with no Star Power\n"
        "anywhere. --path reads a path straight out of a file dump or target\n"
        "wrote, so nothing is retyped and no field is lost -- in particular the\n"
        "squeeze-out offset, which an --acts string typed by hand usually drops\n"
        "and which is worth real points. --index picks the entry of that file's\n"
        "\"paths\" array (default 0). --path and --acts cannot both be given.\n"
        "A typed SqOut offset is matched to the nearest phrase chord within %.0f ms of the deact node and the chord used is printed on stderr; an exact tie between chords, or a chord the engine would never squeeze out, is refused.\n"
        "Where a window ends on a Star Power phrase note but carries no\n"
        "squeeze-out offset, score prints a warning: the score is right if the\n"
        "player did not squeeze that note out, and high if they did. The\n"
        "warnings are also in the JSON, as \"warnings\".\n"
        "score's JSON also carries \"sections\": the chart's practice sections, "
        "each with tick, ms, and name.\n"
        "Each chord's \"measure\" holds \"label\", its position written as the\n"
        "app's screens write it (like m28.3.120), and \"decimal\", the measures\n"
        "counted from the chart's start. A chord that carries a fill also has\n"
        "\"fill_start\", the tick its fill starts at.\n"
        "dump analyzes the chart every time and reads no database; its JSON\n"
        "field \"source\" is always \"analyzed\".\n"
        "target asks the engine to price one specific path. With --ticks it\n"
        "activates at exactly those fills and nowhere else, and every way of\n"
        "ending each activation comes back; on a long chart that can run for a\n"
        "very long time. With --path or --acts, read the way score reads them,\n"
        "each window's end is pinned too (and its squeeze-out, when the window\n"
        "names one), so exactly that path comes back, fast. Give one of the three.\n"
        "A typed SqOut offset is matched to its chord as score matches it, and\n"
        "\"pins\" in the JSON lists what each window was pinned to.\n"
        "Its JSON carries dump's \"paths\" shape plus \"realized\"; when that is\n"
        "false, \"failed_tick\" names the activation of the first window no path\n"
        "realizes, \"realized_prefix\" how many of the leading windows one does,\n"
        "and \"failed_reason\" what broke (TargetResult in search/pather.h).\n"
        "--legacy-fills prices the chart under Clone Hero 1.0's fill deadline,\n"
        "which is what a 1.0 run was played under, the same as the app's\n"
        "\"1.0 fills\" setting.\n"
        "--efill N prices the chart under an early fill window of N ms, the\n"
        "same as the app's \"Early fill window\" setting; without it the run\n"
        "uses that setting's default. A number outside the setting's range is\n"
        "pulled to its nearest edge, as the app's box does.\n"
        "score, dump and target take --noteshuffle 0|1: price the chart as Clone\n"
        "Hero 1.1's Note Shuffle modifier rearranges it, the same as the app's\n"
        "\"Note Shuffle\" setting.\n"
        "Every command but selfcheck takes --speed N: time the chart at a song\n"
        "speed of N percent, the same as the app's \"Song speed\" setting; without\n"
        "it the run uses that setting's default. A number outside the setting's\n"
        "range is pulled to its nearest edge, as the app's box does; 0 or below,\n"
        "or text that is not a whole number, is refused.\n"
        "Every command but selfcheck takes --safe-paths: search with the app's\n"
        "\"Safe paths\" setting on. Without it the setting is off.\n"
        "dump, score and schedule write the speed the chart was timed at as\n"
        "\"speed_percent\" and the Safe paths setting as \"safe_paths\".\n"
        "limits writes the engine's song speed limits and normal speed\n"
        "(core/model.h). Given --song, a song folder, it also writes the notes\n"
        "file the library scan would pick there, whether its song.ini says Pro\n"
        "Drums, the song's id and its length as \"song_length_ms\" at normal\n"
        "speed (cmd_limits names each owner). It takes no\n"
        "other flag, --rules included.\n"
        "Every command takes --rules <file>: the rule choices to price under\n"
        "(default: hydra_rules.ini next to the exe). A bad file exits with 2.\n"
        "JSON is printed compact by default; --pretty indents it.\n",
        hydra::find_usage(), hydra::far_usage(), hydra::schedule::kDefaultMarginMs, kSqueezeWindowMs);
}

// ---- strict flag numbers -------------------------------------------------

// A flag's number, whole-string, or nothing. std::atoi would turn "1x" into 1
// and "abc" into 0 and run under a number nobody typed.
std::optional<long long> strict_flag_number(const std::string& v) {
    const std::string t = trim(v);
    char* end = nullptr;
    errno = 0;
    const long long n = std::strtoll(t.c_str(), &end, 10);
    if (t.empty() || end != t.c_str() + t.size() || errno == ERANGE) return std::nullopt;
    return n;
}

// The value of a setting flag that holds a number. A number past the setting's
// range is settings_from's to pull in, so this refuses only what fits no int.
int setting_flag_number(const std::string& flag, const std::string& v) {
    const std::optional<long long> n = strict_flag_number(v);
    if (!n || *n < std::numeric_limits<int>::min() || *n > std::numeric_limits<int>::max())
        throw std::runtime_error(flag + " takes a whole number, not \"" + v + "\"");
    return static_cast<int>(*n);
}

// ---- shared settings -----------------------------------------------------

// The app's settings with the typed flags applied. A flag not given keeps the
// app's default, so this tool keys and prices a run exactly as the app does.
app::Settings settings_from(const Args& a) {
    using app::Settings;
    Settings s;  // the app's defaults
    s.rules = a.rules;
    if (a.prodrums) s.view_prodrums = *a.prodrums;
    if (a.bass2x) s.view_bass2x = *a.bass2x;
    if (a.noteshuffle) s.view_noteshuffle = *a.noteshuffle;
    // Settings::difficulty() reads the word, an unknown one as Expert.
    if (a.difficulty) s.view_difficulty = *a.difficulty;

    if (a.cap) {
        // A whole number out of range lands on its nearest edge in the clamp
        // below, as the Settings box does (D270 call 1). Text that is not a
        // whole number is refused. What text is a whole number:
        // app::parse_whole_number, which both settings files read through too.
        const std::optional<int> cap = app::parse_whole_number(*a.cap);
        if (!cap) {
            // The range's bottom, from the clamp that owns it.
            const int lowest = Settings::clamp(&Settings::sp_cap, std::numeric_limits<int>::min());
            throw std::runtime_error("--cap takes a whole number of bars, " +
                                     std::to_string(lowest) + " or more (" +
                                     std::to_string(kCloneHeroSpCap) +
                                     " is Clone Hero's rule), not \"" + *a.cap + "\"");
        }
        s.sp_cap = *cap;
    }

    if (a.ms) {
        if (*a.ms == "off") s.mslimit_enabled = false;
        else { s.mslimit_enabled = true; s.mslimit_value = setting_flag_number("--ms", *a.ms); }
    }

    if (a.depth_mode) s.depth_mode = *a.depth_mode == "points" ? 1 : 0;
    if (a.depth) s.depth_value = *a.depth;
    if (a.efill) s.early_fill_window_ms = setting_flag_number("--efill", *a.efill);

    if (a.speed) {
        const int speed = setting_flag_number("--speed", *a.speed);
        // A percent of 0 or below names no speed at all (Song::set_speed_percent
        // refuses it too), so it is refused here, not pulled up to the range.
        if (speed <= 0)
            throw std::runtime_error("--speed takes a whole percent above 0, not \"" + *a.speed + "\"");
        s.speed_percent = speed;
    }

    // Safe paths goes through Settings, so the search and the record key
    // carry it together, as the app's "Safe paths" setting does.
    if (a.safe_paths) s.safe_paths = true;

    // The 1.0 fill rule goes through Settings, so the search and the record
    // key carry it together, as the app's "1.0 fills" setting does.
    s.legacy_fills = a.legacy_fills;

    // Every number lands in its range the way the app's own settings do
    // (--depth -1 reads as 0, --ms 900 as 500). Settings::clamp owns the ranges.
    for (int Settings::* field : {&Settings::sp_cap, &Settings::mslimit_value,
                                  &Settings::depth_mode, &Settings::depth_value,
                                  &Settings::early_fill_window_ms, &Settings::speed_percent})
        s.*field = Settings::clamp(field, s.*field);
    return s;
}

void emit(const json& j, const std::string& out, bool pretty) {
    const std::string text = pretty ? j.dump(1, ' ') : j.dump();
    if (out.empty()) {
        std::fwrite(text.data(), 1, text.size(), stdout);
        std::fputc('\n', stdout);
        return;
    }
    std::ofstream f(hydra::os_path(out), std::ios::binary | std::ios::trunc);
    f << text << "\n";
    std::printf("wrote %s (%zu bytes)\n", out.c_str(), text.size());
}

// ---- score ---------------------------------------------------------------

// A strict, whole-string std::strtoll: no leading/trailing junk, no empty
// field. `what` and `item` name the offending piece in the exception, so a
// typo in --acts says exactly which field and which item it broke on rather
// than printing a silently wrong score.
int64_t strict_ll(const std::string& field, const std::string& what,
                  const std::string& item) {
    const std::string t = trim(field);
    if (t.empty())
        throw std::runtime_error("--acts item '" + item + "' has an empty " +
                                 what);
    char* end = nullptr;
    errno = 0;
    const long long v = std::strtoll(t.c_str(), &end, 10);
    if (end != t.c_str() + t.size() || errno == ERANGE)
        throw std::runtime_error("--acts item '" + item + "' has a bad " +
                                 what + " '" + t + "'");
    return v;
}

double strict_d(const std::string& field, const std::string& what,
                const std::string& item) {
    const std::string t = trim(field);
    if (t.empty())
        throw std::runtime_error("--acts item '" + item + "' has an empty " +
                                 what);
    char* end = nullptr;
    errno = 0;
    const double v = std::strtod(t.c_str(), &end);
    if (end != t.c_str() + t.size() || errno == ERANGE)
        throw std::runtime_error("--acts item '" + item + "' has a bad " +
                                 what + " '" + t + "'");
    return v;
}

// "12:3456,7890:9012" -> windows. Throws on anything malformed: a silently
// dropped or misparsed activation would print a wrong score with no hint
// why. Each field is parsed strictly (strtoll/strtod with an end-pointer
// check after trimming spaces); leftover characters, an empty field, a
// negative tick, or a deactivation before its activation all throw, naming
// the offending item.
std::vector<ReplayWindow> parse_acts(const std::string& spec) {
    std::vector<ReplayWindow> out;
    size_t i = 0;
    while (i < spec.size()) {
        size_t comma = spec.find(',', i);
        if (comma == std::string::npos) comma = spec.size();
        std::string item = spec.substr(i, comma - i);
        i = comma + 1;
        item = trim(item);
        if (item.empty()) continue;

        const size_t colon = item.find(':');
        if (colon == std::string::npos)
            throw std::runtime_error("--acts item '" + item +
                                     "' is not actTick:deactTick");
        const std::string rest = item.substr(colon + 1);
        const size_t colon2 = rest.find(':');
        const std::string deact_field = rest.substr(0, colon2);

        ReplayWindow w;
        w.act_tick = strict_ll(item.substr(0, colon), "act tick", item);
        w.deact_tick = strict_ll(deact_field, "deact tick", item);
        if (w.act_tick < 0)
            throw std::runtime_error("--acts item '" + item +
                                     "' has a negative act tick");
        if (w.deact_tick < 0)
            throw std::runtime_error("--acts item '" + item +
                                     "' has a negative deact tick");
        if (w.deact_tick < w.act_tick)
            throw std::runtime_error("--acts item '" + item +
                                     "' has deact tick before act tick");
        // Optional third field: the SqOut phrase note's ms offset from the
        // deactivation node, which `dump` prints for a squeeze-out activation.
        if (colon2 != std::string::npos)
            w.sqout_offset_ms =
                strict_d(rest.substr(colon2 + 1), "sqout offset", item);
        out.push_back(w);
    }
    return out;
}

// --index, read by strict_flag_number: a loose read would price the first path
// as if that were what was asked for.
int parse_index(const std::string& v) {
    const std::optional<long long> n = strict_flag_number(v);
    if (!n || *n < 0 || *n > 1000000)
        throw std::runtime_error("--index '" + v +
                                 "' is not a whole path number");
    return static_cast<int>(*n);
}

// Read one path out of the JSON `dump` or `target` wrote. The conversion to
// windows itself lives in replay_json.h so tests can pin it; this only opens
// the file and picks the entry out of the "paths" array. Every failure names
// the file and the index, because "score came out wrong" is much harder to
// notice than "that file does not have a path 7".
std::vector<ReplayWindow> windows_from_file(const std::string& file, int index) {
    std::ifstream in(hydra::os_path(file), std::ios::binary);
    if (!in) throw std::runtime_error("cannot read --path file: " + file);

    json doc;
    try {
        in >> doc;
    } catch (const std::exception& e) {
        throw std::runtime_error("--path file " + file +
                                 " is not valid JSON: " + e.what());
    }
    if (!doc.is_object() || !doc.contains("paths") || !doc["paths"].is_array())
        throw std::runtime_error("--path file " + file +
                                 " has no \"paths\" array; it should be the "
                                 "JSON that dump or target writes");

    const json& paths = doc["paths"];
    if (index < 0 || static_cast<size_t>(index) >= paths.size())
        throw std::runtime_error("--path file " + file + " holds " +
                                 std::to_string(paths.size()) +
                                 " path(s), so --index " +
                                 std::to_string(index) + " is out of range");

    try {
        return windows_from_json(paths[index]);
    } catch (const std::exception& e) {
        throw std::runtime_error("--path file " + file + ", index " +
                                 std::to_string(index) + ": " + e.what());
    }
}

// The windows --acts or --path names, read the one way score and target
// both read them. The caller has already refused more than one of them.
// A window that names its squeeze-out by an offset alone is resolved
// (resolve_window_sqout), with a note on stderr saying which chord was used,
// so a typo cannot quietly price or pin a different squeeze-out. When the
// resolve refuses, main prints "error: ..." and exits 1.
std::vector<ReplayWindow> windows_from_args(const Args& a, const Song& song) {
    std::vector<ReplayWindow> windows =
        a.path.empty() ? parse_acts(a.acts) : windows_from_file(a.path, a.index);
    for (ReplayWindow& w : windows) {
        const std::optional<SqOutNote> n = resolve_window_sqout(song, w);
        if (!n) continue;
        std::fprintf(stderr,
                     "note: window %lld:%lld SqOut %.2f ms -> phrase chord at "
                     "tick %lld (%.2f ms from the deact node)\n",
                     (long long)w.act_tick, (long long)w.deact_tick,
                     *w.sqout_offset_ms, (long long)n->tick, n->offset_ms);
    }
    return windows;
}

// `s` is settings_from(a), built once in main.
int cmd_score(const Args& a, const app::Settings& s) {
    if (a.chart.empty()) { usage(); return 2; }
    if (!a.path.empty() && !a.acts.empty())
        throw std::runtime_error(
            "--path and --acts each name a path to score; give one or the "
            "other, not both");

    Song song = load_songpath(a.chart, s.reading(), s.rules, fill_rule_for(s.legacy_fills));
    if (song.is_empty()) {
        std::fprintf(stderr, "chart has no notes: %s\n", a.chart.c_str());
        return 1;
    }

    const std::vector<ReplayWindow> windows = windows_from_args(a, song);
    const ReplayResult r = replay_path(song, windows, s.rules);

    // Say so when a window could be hiding a squeeze-out. The score is left
    // exactly as it is: only the player knows whether they squeezed.
    const std::vector<std::string> warnings =
        ambiguous_window_warnings(song, r, windows, s.rules);
    for (const std::string& w : warnings)
        std::fprintf(stderr, "warning: %s\n", w.c_str());

    json acts = json::array();
    for (const ReplayWindow& w : windows) {
        // Each tick's time too, through the chart's own timing, so a reader
        // with no chord on the deactivation node still has the node's time.
        json one{{"act_tick", w.act_tick},
                 {"deact_tick", w.deact_tick},
                 {"act_ms", song.timing().timecode(w.act_tick).ms()},
                 {"deact_ms", song.timing().timecode(w.deact_tick).ms()}};
        if (w.sqout_offset_ms) one["sqout_offset_ms"] = *w.sqout_offset_ms;
        if (w.sqout_tick) one["sqout_tick"] = *w.sqout_tick;
        acts.push_back(one);
    }

    json chords = json::array();
    for (const ReplayChord& c : r.chords) {
        // One gem's JSON, the same writer the schedule uses.
        json notes = json::array();
        for (const ReplayNote& n : c.notes) notes.push_back(schedule::replay_note_json(n));
        json cum = score_json(c.cum);
        cum["total"] = c.cum.total();
        // The windows that paid this chord, as the replay recorded them
        // (ReplayChord::paid_by).
        json paid_by = json::array();
        for (const ReplayPayment& p : c.paid_by)
            paid_by.push_back(json{{"act_tick", p.act_tick},
                                   {"deact_tick", p.deact_tick},
                                   {"offset_ms", p.offset_ms}});
        json chord{
            {"index", c.index},
            {"tick", c.tick},
            {"ms", c.ms},
            {"measure", json{{"label", c.position}, {"decimal", c.measures_decimal}}},
            {"chord_code", c.chord_code},
            {"notes", notes},
            {"is_fill", c.is_fill},
            {"is_solo", c.is_solo},
            {"is_sp_phrase_end", c.is_sp_phrase_end},
            {"combo_before", c.combo_before},
            {"multiplier", c.multiplier},
            {"multiplier_after", c.multiplier_after},
            {"in_sp", c.in_sp},
            {"points", score_json(c.points)},
            {"cum", cum},
            {"cum_onscreen_total", c.cum_onscreen_total},
            {"multiplier_shown", c.multiplier_shown},
            {"paid_by", paid_by},
        };
        const SongTimestamp& ts = song.sequence[static_cast<size_t>(c.index)];
        if (ts.activation_length) chord["fill_start"] = fill_start_tick(c.tick, *ts.activation_length);
        chords.push_back(std::move(chord));
    }

    json final = score_json(r.final);
    final["total"] = r.final.total();

    json sections = json::array();
    for (const SongSection& sec : song.practice_sections)
        sections.push_back(json{{"tick", sec.tick},
                                {"ms", song.timing().timecode(sec.tick).ms()},
                                {"name", sec.name}});

    // The chart's accents and ghosts: every note that counts under this run's
    // 2x Bass setting, as the Dynamics tab's Totals read them.
    const app::DynamicsCounts played = app::count_dynamics(song).played_total(s.effective_bass2x());

    json out{{"chart", a.chart},
             {"chartmode", s.chartmode_key()},
             {"speed_percent", song.speed_percent()},
             {"resolution", song.tick_resolution()},
             {"base_score", r.final.chart_base_score()},
             {"counts", json{{"notes", song.note_count()},
                             {"sp_phrases", song.sp_phrase_count()},
                             {"accents", played.accent},
                             {"ghosts", played.ghost}}},
             {"safe_paths", s.safe_paths},
             {"activations", acts},
             {"chords", chords},
             {"final", final},
             {"sections", sections},
             {"warnings", warnings}};
    // Only when the path came from a file, so a caller can tell a file-read
    // path from a hand-typed one without guessing.
    if (!a.path.empty())
        out["path_source"] = json{{"file", a.path}, {"index", a.index}};

    emit(out, a.out, a.pretty);
    return 0;
}

// ---- dump ----------------------------------------------------------------

// `s` is settings_from(a). With --legacy-fills it analyzes under Clone Hero
// 1.0's fill deadline (docs/adr/0010). dump reads no database (D87): the paths
// come from app::analyze_chart_file, the same analysis a click in the app runs.
// It only prints; nothing is stored.
int cmd_dump(const Args& a, const app::Settings& s) {
    if (a.chart.empty()) { usage(); return 2; }

    const std::string hyhash = app::hash_chart_file(a.chart);
    if (hyhash.empty()) {
        std::fprintf(stderr, "cannot hash chart: %s\n", a.chart.c_str());
        return 1;
    }

    const app::AnalysisResult analysis =
        app::analyze_chart_file(a.chart, s.to_analysis_settings());
    const HydraRecord& rec = analysis.record;

    // "source" is always "analyzed". It stays in the JSON so scripts that read
    // it still work.
    emit(json{{"hydra_replay_build", schedule::replay_build()},
              {"hyhash", hyhash},
              {"chartmode", s.chartmode_key()},
              {"speed_percent", analysis.song.speed_percent()},
              {"safe_paths", s.safe_paths},
              {"source", "analyzed"},
              {"sp_cap", rec.sp_cap ? *rec.sp_cap : -1},
              {"song_length_ms", schedule::song_length_json(
                                     app::chart_timing_meta(std::nullopt, a.chart), analysis.song)},
              {"result", result_json(rec)},
              {"paths", paths_json(rec.all_paths(), analysis.song.timing())}},
         a.out, a.pretty);
    return 0;
}

// ---- target --------------------------------------------------------------

// "129600,296160,..." -> ticks. Strict like parse_acts: a comma-separated list
// of non-negative integers, spaces trimmed, anything else throws naming the
// offending item. A misparsed tick would silently ask the engine for a
// different path than the one the user meant.
std::vector<int64_t> parse_ticks(const std::string& spec) {
    std::vector<int64_t> out;
    size_t i = 0;
    while (i < spec.size()) {
        size_t comma = spec.find(',', i);
        if (comma == std::string::npos) comma = spec.size();
        std::string item = trim(spec.substr(i, comma - i));
        i = comma + 1;
        if (item.empty()) continue;
        const int64_t t = strict_ll(item, "tick", item);
        if (t < 0)
            throw std::runtime_error("--ticks item '" + item +
                                     "' is a negative tick");
        out.push_back(t);
    }
    return out;
}

// `s` is settings_from(a), built once in main.
int cmd_target(const Args& a, const app::Settings& s) {
    if (a.chart.empty()) { usage(); return 2; }
    if ((!a.ticks.empty()) + (!a.path.empty()) + (!a.acts.empty()) > 1)
        throw std::runtime_error(
            "--ticks, --path and --acts each name the path to find; give one of them");

    const std::string hyhash = app::hash_chart_file(a.chart);
    const std::vector<int64_t> ticks = parse_ticks(a.ticks);

    Song song = load_songpath(a.chart, s.reading(), s.rules, fill_rule_for(s.legacy_fills));
    if (song.is_empty()) {
        std::fprintf(stderr, "chart has no notes: %s\n", a.chart.c_str());
        return 1;
    }

    // --ticks pins activations only; --path and --acts pin whole windows,
    // read exactly as score reads them.
    std::vector<PinnedWindow> windows;
    if (a.path.empty() && a.acts.empty()) {
        windows = activation_pins(ticks);
    } else {
        // "pins" in the JSON shows the squeeze-out chord each window used.
        windows = pinned_windows(song, windows_from_args(a, song));
    }

    // With --legacy-fills, s prices under Clone Hero 1.0's fill deadline.
    // target only ever prints; nothing is stored.
    const SearchSettings cfg = s.to_analysis_settings();
    TargetResult found = search_target(song, cfg, windows);
    HydraRecord rec;
    rec.paths = std::move(found.paths);

    // When the windows are unrealizable, search_target has already named the
    // one that broke and why. Its cost is one graph build plus one search per
    // run, a binary search's worth of runs; a run with every window's end
    // pinned walks the graph once.
    const bool realized = !rec.paths.empty();
    std::vector<int64_t> act_ticks;
    // What each window was pinned to; -1 for a value not pinned, as dump
    // writes a missing one.
    json pins = json::array();
    for (const PinnedWindow& w : windows) {
        act_ticks.push_back(w.act_tick);
        pins.push_back(json{{"act_tick", w.act_tick},
                            {"deact_tick", w.deact_tick.value_or(-1)},
                            {"check_sqout", w.check_sqout},
                            {"sqout_tick", w.squeezed_out.value_or(-1)}});
    }

    emit(json{{"hyhash", hyhash},
              {"chartmode", s.chartmode_key()},
              {"source", "target"},
              {"sp_cap", cfg.sp_cap},
              {"ticks", a.ticks.empty() ? act_ticks : ticks},
              {"pins", pins},
              {"result", result_json(rec)},
              {"paths", paths_json(rec.all_paths(), song.timing())},
              {"realized", realized},
              {"failed_tick", found.failed_tick.value_or(-1)},
              {"failed_reason", found.failed_reason},
              {"realized_prefix", found.realized_prefix}},
         a.out, a.pretty);
    return 0;
}

// ---- schedule ------------------------------------------------------------

// `s` is settings_from(a). The path comes off the dump the way score reads
// it (windows_from_args); schedule::schedule_for_windows pins it through the
// engine and writes the file. Each refusal is one line, which main prints as
// "error: ..." with exit 1.
int cmd_schedule(const Args& a, const app::Settings& s) {
    if (a.chart.empty()) { usage(); return 2; }
    if (const std::optional<std::string> r = schedule::path_flag_refusal(a.path))
        throw std::runtime_error(*r);
    if (!a.acts.empty())
        throw std::runtime_error("schedule reads its path from --path, not --acts");
    if (const std::optional<std::string> r = schedule::rooms_margin_refusal(a.rooms, a.margin))
        throw std::runtime_error(*r);
    const double margin_ms = a.rooms ? 0.0 : schedule::margin_from_flag(a.margin);

    {
        std::ifstream in(hydra::os_path(a.path), std::ios::binary);
        if (!in) throw std::runtime_error("cannot read --path file: " + a.path);
        json doc;
        try {
            in >> doc;
        } catch (const std::exception& e) {
            throw std::runtime_error("--path file " + a.path + " is not valid JSON: " + e.what());
        }
        if (const std::optional<std::string> r = schedule::no_path_refusal(doc, a.path))
            throw std::runtime_error(*r);
    }

    Song song = load_songpath(a.chart, s.reading(), s.rules, fill_rule_for(s.legacy_fills));
    if (song.is_empty()) {
        std::fprintf(stderr, "chart has no notes: %s\n", a.chart.c_str());
        return 1;
    }

    const std::vector<ReplayWindow> windows = windows_from_args(a, song);
    json out = schedule::schedule_for_windows(song, s.to_analysis_settings(), windows, margin_ms);
    if (a.rooms) out = schedule::rooms_json(out);
    out["chart"] = a.chart;
    out["chartmode"] = s.chartmode_key();
    out["path_source"] = json{{"file", a.path}, {"index", a.index}};
    out["song_length_ms"] = schedule::song_length_json(app::chart_timing_meta(std::nullopt, a.chart), song);
    emit(out, a.out, a.pretty);
    return 0;
}

// ---- selfcheck -----------------------------------------------------------

struct Tally {
    int charts = 0;
    int paths = 0;
    int pass = 0;
    int fail = 0;
    int skipped = 0;
    // The second check: each path handed back to target as a full pin
    // (full_pin_mismatch).
    int pinned_pass = 0;
    int pinned_fail = 0;
};

bool g_verbose = false;

void check_chart(const std::string& path, const core::Rules& rules, Tally* tally) {
    // The GUI's defaults, straight from app::Settings, under the rules this
    // run loaded.
    app::Settings defaults;
    defaults.rules = rules;
    const app::AnalysisSettings cfg = defaults.to_analysis_settings();

    std::optional<Song> song_opt;
    try {
        song_opt.emplace(
            load_songpath(path, cfg.reading(), cfg.rules, fill_rule_for(cfg.legacy_fills)));
    } catch (const std::exception& e) {
        std::printf("SKIP %s (%s)\n", path.c_str(), e.what());
        ++tally->skipped;
        return;
    }
    const Song& song = *song_opt;
    if (song.is_empty()) { ++tally->skipped; return; }

    HydraRecord rec;
    try {
        rec = analyze_chart(song, cfg);
    } catch (const std::exception& e) {
        std::printf("SKIP %s (%s)\n", path.c_str(), e.what());
        ++tally->skipped;
        return;
    }
    ++tally->charts;

    int index = 0, chart_fail = 0, chart_pinned_fail = 0;
    for (const Path* p : rec.all_paths()) {
        const int i = index++;
        ++tally->paths;

        // target must hand this path back, alone and the same, from a full
        // pin of its windows.
        std::string pin_diff;
        try {
            pin_diff = full_pin_mismatch(song, cfg, *p);
        } catch (const std::exception& e) {
            pin_diff = std::string("target threw: ") + e.what();
        }
        if (pin_diff.empty()) {
            ++tally->pinned_pass;
        } else {
            ++tally->pinned_fail;
            if (++chart_pinned_fail <= 5)
                std::printf("FAIL target %s\n     path %d [%s]: %s\n", path.c_str(), i,
                            p->pathstring().c_str(), pin_diff.c_str());
        }

        const PathReplay pr = replay_stored_path(song, *p, rules);
        const std::vector<ReplayWindow>& windows = pr.windows;
        const ReplayResult& r = pr.result;
        const ReplayScore& want = pr.stored;

        std::string diffs;
        if (!pr.totals_match()) {
            for (const ReplayScoreField& f : kReplayScoreFields) {
                const int64_t got = r.final.*(f.member);
                const int64_t wanted = want.*(f.member);
                if (got == wanted) continue;
                if (!diffs.empty()) diffs += ", ";
                diffs += std::string(f.name) + " " + std::to_string(got) + " vs " +
                         std::to_string(wanted) + " (" + std::to_string(got - wanted) + ")";
            }
        }
        if (!pr.all_windows())
            diffs += (diffs.empty() ? "" : ", ") + std::string("only ") +
                     std::to_string(windows.size()) + " of " +
                     std::to_string(pr.activations) +
                     " activations resolved";

        if (g_verbose) {
            std::printf("path %d [%s] windows:", i, p->pathstring().c_str());
            for (const ReplayWindow& w : windows)
                std::printf(" %lld:%lld", (long long)w.act_tick,
                            (long long)w.deact_tick);
            std::printf("\n");
        }
        if (diffs.empty()) {
            ++tally->pass;
        } else {
            ++tally->fail;
            ++chart_fail;
            if (chart_fail <= 5) {
                std::printf("FAIL %s\n     path %d [%s]: %s\n", path.c_str(), i,
                            p->pathstring().c_str(), diffs.c_str());
                // The path's activations, so a mismatch names the
                // activation whose deactivation node was not recovered.
                const ActivationWalk acts = p->walk_activations();
                for (size_t k = 0; k < acts.size(); ++k) {
                    const Activation& act = acts[k];
                    const int64_t act_tick = act.timecode.ticks();
                    const int64_t nominal = act.nominal_end().value_or(-1);
                    std::printf(
                        "       act %zu: tick %lld  deact %lld  nominal %lld  "
                        "sp_meter %d  skips %d  backends %zu  sqinouts %zu\n",
                        k, (long long)act_tick,
                        (long long)act.deact_tick().value_or(-1),
                        (long long)nominal, act.sp_meter(),
                        act.skips(), act.backends.size(),
                        act.sqinouts.size());
                }
            }
        }
    }
    if (chart_fail > 5)
        std::printf("     ...and %d more failing paths in this chart\n",
                    chart_fail - 5);
    if (chart_pinned_fail > 5)
        std::printf("     ...and %d more paths target failed on in this chart\n",
                    chart_pinned_fail - 5);
    std::fflush(stdout);
}

int cmd_selfcheck(const Args& a) {
    Tally tally;
    if (!a.chart.empty()) {
        check_chart(a.chart, a.rules, &tally);
    } else {
        for (const std::string& p : corpus::chart_paths()) check_chart(p, a.rules, &tally);
    }
    std::printf(
        "\nselfcheck: %d chart(s), %d path(s) — PASS %d, FAIL %d (%d chart(s) "
        "skipped)\n",
        tally.charts, tally.paths, tally.pass, tally.fail, tally.skipped);
    std::printf("target: %d path(s) pinned, PASS %d, FAIL %d\n",
                tally.pinned_pass + tally.pinned_fail, tally.pinned_pass, tally.pinned_fail);
    return tally.fail == 0 && tally.pinned_fail == 0 ? 0 : 1;
}

// ---- limits --------------------------------------------------------------

// What the Clone Hero host asks Hydra before a launch, each value from its
// one owner: the song speed constants in core/model.h; the notes file
// pick_notes_entry chooses in the folder's listing (the library scan asks
// the same function); ChartDrumKeys::pro_drums from chart_drum_keys_beside;
// the id hash_chart_file gives; and the length app::song_length_ms gives
// (song_length_ms, null when the chart states none). `args` is
// the whole command line. A bad flag exits 2; a folder with no notes file,
// or a notes file with no id, is refused with exit 1.
int cmd_limits(const std::vector<std::string>& args) {
    std::string song_dir, out;
    bool pretty = false;
    for (size_t i = 2; i < args.size(); ++i) {
        const std::string& k = args[i];
        if (k == "--pretty") { pretty = true; continue; }
        if (k != "--song" && k != "--out") {
            std::fprintf(stderr, "%s\n", hydra::unknown_option_line(k).c_str());
            usage();
            return 2;
        }
        if (i + 1 >= args.size()) {
            std::fprintf(stderr, "missing value for %s\n", k.c_str());
            return 2;
        }
        (k == "--song" ? song_dir : out) = args[++i];
    }

    json j{{"min_speed_percent", kMinSpeedPercent},
           {"max_speed_percent", kMaxSpeedPercent},
           {"normal_speed_percent", kNormalSpeedPercent}};
    if (!song_dir.empty()) {
        const std::vector<DirEntry> listing = list_dir(song_dir);
        const DirEntry* pick = pick_notes_entry(listing);
        if (!pick) throw std::runtime_error("no notes file in song folder: " + song_dir);
        const std::string notes = join_folder(song_dir, pick->name);
        const std::string hyhash = app::hash_chart_file(notes);
        if (hyhash.empty()) throw std::runtime_error("cannot read the song's id from " + notes);
        j["song"] = song_dir;
        j["notes_file"] = notes;
        j["pro_drums"] = chart_drum_keys_beside(notes).pro_drums;
        j["hyhash"] = hyhash;
        // The song's length at normal speed under the app's default settings,
        // from app::song_length_ms (D75, D255) as the other commands write
        // it; null when the chart gives none.
        const app::Settings s = settings_from(Args{});
        const Song song = load_songpath(notes, s.reading(), s.rules, fill_rule_for(s.legacy_fills));
        j["song_length_ms"] =
            schedule::song_length_json(app::chart_timing_meta(std::nullopt, notes), song);
    }
    emit(j, out, pretty);
    return 0;
}

}  // namespace

int main() {
    const std::vector<std::string> args = hydra::utf8_argv();
    const int argc = static_cast<int>(args.size());
    if (argc < 2) { usage(); return 2; }
    // find reads its own options from the whole command line.
    if (args[1] == "find") {
        try {
            return hydra::run_find(args, emit);
        } catch (const std::exception& e) {
            std::fprintf(stderr, "error: %s\n", e.what());
            return 1;
        }
    }
    // far-squeezes reads its own options from the whole command line.
    if (args[1] == "far-squeezes") {
        try {
            return hydra::run_far(args, emit);
        } catch (const std::exception& e) {
            std::fprintf(stderr, "error: %s\n", e.what());
            return 1;
        }
    }
    if (args[1] == "ch-compare") return hydra::ch_compare::run_ch_compare(args, std::cout);
    if (args[1] == "ch-sp-compare") return hydra::ch_compare::run_ch_sp_compare(args, std::cout);
    if (args[1] == "ch-hit-report") return hydra::ch_compare::run_ch_hit_report(args, std::cout);
    if (args[1] == "ch-note-counts") return hydra::ch_compare::run_ch_note_counts(args, std::cout);
    // limits reads its own options from the whole command line.
    if (args[1] == "limits") {
        try {
            return cmd_limits(args);
        } catch (const std::exception& e) {
            std::fprintf(stderr, "error: %s\n", e.what());
            return 1;
        }
    }

    Args a;
    a.command = args[1];
    for (int i = 2; i < argc; ++i) {
        const std::string k = args[i];
        auto next = [&]() -> std::string {
            if (i + 1 >= argc) throw std::runtime_error("missing value for " + k);
            return args[++i];
        };
        // An on/off flag reads its value the way the app's settings file does.
        auto next_on_off = [&]() -> bool {
            const std::string v = next();
            const std::optional<bool> on = parse_bool(v);
            if (!on) throw std::runtime_error(k + " takes 0 or 1, not \"" + v + "\"");
            return *on;
        };
        try {
            if (k == "--chart") a.chart = next();
            else if (k == "--rules") a.rules_path = next();
            else if (k == "--out") a.out = next();
            else if (k == "--cap") a.cap = next();
            else if (k == "--ms") a.ms = next();
            else if (k == "--depth-mode") a.depth_mode = next();
            else if (k == "--depth") a.depth = setting_flag_number(k, next());
            else if (k == "--efill") a.efill = next();
            else if (k == "--margin") a.margin = next();
            else if (k == "--rooms") a.rooms = true;
            else if (k == "--speed") a.speed = next();
            else if (k == "--safe-paths") a.safe_paths = true;
            else if (k == "--acts") a.acts = next();
            else if (k == "--path") a.path = next();
            // Parsed strictly: std::atoi turns a typo into 0, which would
            // quietly price the wrong path instead of saying anything.
            else if (k == "--index") a.index = parse_index(next());
            else if (k == "--ticks") a.ticks = next();
            else if (k == "--verbose") g_verbose = true;
            else if (k == "--prodrums") a.prodrums = next_on_off();
            else if (k == "--bass2x") a.bass2x = next_on_off();
            else if (k == "--noteshuffle") a.noteshuffle = next_on_off();
            else if (k == "--difficulty") a.difficulty = next();
            else if (k == "--pretty") a.pretty = true;
            else if (k == app::kLegacyFillsFlag) a.legacy_fills = true;
            else { std::fprintf(stderr, "%s\n", hydra::unknown_option_line(k).c_str()); usage(); return 2; }
        } catch (const std::exception& e) {
            std::fprintf(stderr, "%s\n", e.what());
            return 2;
        }
    }

    if (const int code = app::load_tool_rules(a.rules_path, a.rules)) return code;

    // A bad setting flag (a --cap that is not a whole number) is a bad argument:
    // exit 2, like the others, before any command runs.
    app::Settings s;
    try {
        s = settings_from(a);
    } catch (const std::exception& e) {
        std::fprintf(stderr, "%s\n", e.what());
        return 2;
    }

    try {
        if (a.command == "score") return cmd_score(a, s);
        if (a.command == "dump") return cmd_dump(a, s);
        if (a.command == "target") return cmd_target(a, s);
        if (a.command == "schedule") return cmd_schedule(a, s);
        if (a.command == "selfcheck") return cmd_selfcheck(a);
    } catch (const std::exception& e) {
        std::fprintf(stderr, "error: %s\n", e.what());
        return 1;
    }
    usage();
    return 2;
}
