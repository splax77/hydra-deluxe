// hydra_replay video-check (replay_video.h).

#include "replay_video.h"

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <fstream>
#include <limits>
#include <optional>
#include <stdexcept>
#include <utility>

#include "app/analysis.h"    // analyze_chart_file
#include "app/config.h"      // Settings, kLegacyFillsFlag
#include "app/rules_file.h"  // load_tool_rules
#include "core/model.h"      // kNormalSpeedPercent, kMinSpeedPercent, kMaxSpeedPercent
#include "core/replay.h"     // replay_path
#include "core/unknown_option.h"
#include "core/winstr.h"     // os_path
#include "parse/song.h"      // load_songpath
#include "replay_json.h"     // result_json
#include "search/graph.h"    // fill_rule_for, fill_rule_name

namespace hydra {

namespace {

using ojson = nlohmann::ordered_json;

// What a part of the readings file that is not there is reported as.
constexpr const char* kNotPresent = "not present in the readings file";

// `key` of `readings` copied as given, or kNotPresent.
ojson copied_or_absent(const ojson& readings, const char* key) {
    const auto it = readings.find(key);
    return it == readings.end() ? ojson(kNotPresent) : *it;
}

// How many frames the readings file lists, and on how many of them a score
// and a disc number were read. A frame's shape is the walled tool's
// (reading_json in tools/fcvideo/hud.h): a value it could not read is not a
// number there, so only a number counts as read.
ojson frame_counts(const ojson& readings) {
    const auto it = readings.find("frames");
    if (it == readings.end()) return ojson(kNotPresent);
    if (!it->is_array()) return ojson("not read: the readings file's \"frames\" is not a list");
    int64_t score_read = 0;
    int64_t disc_read = 0;
    for (const ojson& f : *it) {
        if (!f.is_object()) continue;
        const auto s = f.find("score");
        if (s != f.end() && s->is_number()) ++score_read;
        const auto d = f.find("disc_number");
        if (d != f.end() && d->is_number()) ++disc_read;
    }
    ojson out;
    out["frames"] = it->size();
    out["score_read"] = score_read;
    out["disc_number_read"] = disc_read;
    return out;
}

// The engine part, when it cannot be worked out: why.
ojson engine_unavailable(const std::string& reason) {
    ojson out;
    out["status"] = "not available";
    out["reason"] = reason;
    return out;
}

// The playback speed the readings file declares: hydra_fcvideo read's
// --speed, as a fraction of full speed (Alignment::declared_speed in
// tools/fcvideo/align.h). Unset when the file states none.
std::optional<double> declared_speed(const ojson& readings) {
    const auto a = readings.find("alignment");
    if (a == readings.end() || !a->is_object()) return std::nullopt;
    const auto d = a->find("declared_speed");
    if (d == a->end() || !d->is_number()) return std::nullopt;
    return d->get<double>();
}

std::string number_text(double v) { return ojson(v).dump(); }

// What the engine says about the chart at the declared speed: the speed it
// timed the chart at, the best path's score and the score with no Star Power.
ojson engine_part(const ojson& readings, const std::string& chart, app::Settings s) {
    const std::optional<double> declared = declared_speed(readings);
    if (!declared)
        return engine_unavailable("the readings file states no playback speed (alignment.declared_speed)");

    // The app's Song speed setting is a whole percent (Settings::speed_percent).
    // The nearest one is tried, and it is used only when the engine's own
    // ratio for it (Song::set_speed_percent, read back through the song's
    // timing below) is the declared fraction exactly.
    const double nearest = std::isfinite(*declared) ? std::round(*declared * kNormalSpeedPercent) : 0.0;
    const bool fits_int = nearest >= 1.0 && nearest <= static_cast<double>(std::numeric_limits<int>::max());
    const int percent = fits_int ? static_cast<int>(nearest) : 0;
    if (!fits_int || app::Settings::clamp(&app::Settings::speed_percent, percent) != percent)
        return engine_unavailable("the declared playback speed " + number_text(*declared) +
                                  " is outside the app's Song speed setting (" + std::to_string(kMinSpeedPercent) +
                                  "% to " + std::to_string(kMaxSpeedPercent) + "%)");
    s.speed_percent = percent;

    // Priced the way `hydra_replay score` prices a run with no --acts.
    const Song song = load_songpath(chart, s.reading(), s.rules, fill_rule_for(s.legacy_fills));
    if (song.is_empty()) throw std::runtime_error("chart has no notes: " + chart);
    if (song.timing().speed_ratio() != *declared)
        return engine_unavailable("the declared playback speed " + number_text(*declared) +
                                  " is not a whole percent, and the app's Song speed setting is one");
    const ReplayResult no_sp = replay_path(song, {}, s.rules);

    // The best path, the way `hydra_replay dump` gives it (V-O12).
    const app::AnalysisResult analysis = app::analyze_chart_file(chart, s.to_analysis_settings());
    const nlohmann::json best = result_json(analysis.record);

    ojson out;
    out["speed_percent"] = song.speed_percent();
    out["best_path_score"] = ojson(best.at("score"));
    out["best_path"] = ojson(best.at("bestpath"));
    out["no_star_power_score"] = no_sp.final.total();
    return out;
}

}  // namespace

std::string not_available_line(const UnansweredRow& row) {
    return std::string("not available: row ") + row.id + " has no owner yet";
}

nlohmann::ordered_json read_readings_file(const std::string& path) {
    std::ifstream in(os_path(path), std::ios::binary);
    if (!in) throw std::runtime_error("cannot read the readings file: " + path);
    ojson doc;
    try {
        in >> doc;
    } catch (const std::exception& e) {
        throw std::runtime_error("the readings file " + path + " is not valid JSON: " + e.what());
    }
    if (!doc.is_object())
        throw std::runtime_error("the readings file " + path +
                                 " is not a JSON object; it should be what hydra_fcvideo read writes");
    return doc;
}

nlohmann::ordered_json video_check_json(const nlohmann::ordered_json& readings, const std::string& readings_path,
                                        const std::string& chart, const app::Settings& settings) {
    ojson out;
    out["stages"] = copied_or_absent(readings, "stages");

    ojson chart_part;
    chart_part["readings"] = readings_path;
    chart_part["chart"] = chart;
    chart_part["chartmode"] = settings.chartmode_key();
    chart_part["fill_rule"] = fill_rule_name(fill_rule_for(settings.legacy_fills), FillRuleNameStyle::Long);
    out["chart"] = std::move(chart_part);

    out["engine"] = engine_part(readings, chart, settings);

    ojson read_part;
    read_part["alignment"] = copied_or_absent(readings, "alignment");
    read_part["end_screen"] = copied_or_absent(readings, "end_screen");
    read_part["boxes"] = copied_or_absent(readings, "boxes");
    read_part["frames"] = frame_counts(readings);
    out["read"] = std::move(read_part);

    ojson rows = ojson::array();
    for (const UnansweredRow& r : kVideoCheckUnansweredRows) {
        ojson row;
        row["row"] = r.id;
        row["question"] = r.question;
        row["answer"] = not_available_line(r);
        rows.push_back(std::move(row));
    }
    out["not_available"] = std::move(rows);
    return out;
}

void write_ordered_json(const nlohmann::ordered_json& j, const std::string& out, bool pretty) {
    const std::string text = pretty ? j.dump(1, ' ') : j.dump();
    if (out.empty()) {
        std::fwrite(text.data(), 1, text.size(), stdout);
        std::fputc('\n', stdout);
        return;
    }
    std::ofstream f(os_path(out), std::ios::binary | std::ios::trunc);
    f << text << "\n";
    f.close();
    if (!f) throw std::runtime_error("could not write " + out);
    std::printf("wrote %s (%zu bytes)\n", out.c_str(), text.size());
}

const char* video_check_usage() {
    return "  hydra_replay video-check --readings <readings.json> --chart <file>\n"
           "                     [--legacy-fills] [--rules <file>] [--out <json>] [--pretty]\n"
           "video-check sets what hydra_fcvideo read wrote beside what the engine says\n"
           "about the chart at the playback speed the readings file declares, and\n"
           "prints \"not available\" for each question with no owner yet\n"
           "(tools/replay_video.h). It compares nothing.\n";
}

int run_video_check(const std::vector<std::string>& args, const EmitOrderedJson& emit) {
    std::string readings_path;
    std::string chart;
    std::string out;
    std::optional<std::string> rules_path;
    bool pretty = false;
    bool legacy_fills = false;
    for (size_t i = 2; i < args.size(); ++i) {
        const std::string& k = args[i];
        if (k == "--pretty") {
            pretty = true;
            continue;
        }
        if (k == app::kLegacyFillsFlag) {
            legacy_fills = true;
            continue;
        }
        if (k != "--readings" && k != "--chart" && k != "--rules" && k != "--out") {
            std::fprintf(stderr, "%s\n%s", unknown_option_line(k).c_str(), video_check_usage());
            return 2;
        }
        if (i + 1 >= args.size()) {
            std::fprintf(stderr, "missing value for %s\n", k.c_str());
            return 2;
        }
        const std::string& v = args[++i];
        if (k == "--readings") readings_path = v;
        else if (k == "--chart") chart = v;
        else if (k == "--rules") rules_path = v;
        else out = v;
    }
    if (readings_path.empty() || chart.empty()) {
        std::fprintf(stderr, "video-check takes --readings and --chart\n%s", video_check_usage());
        return 2;
    }

    app::Settings s;  // the app's defaults
    if (const int code = app::load_tool_rules(rules_path, s.rules)) return code;
    s.legacy_fills = legacy_fills;

    const nlohmann::ordered_json readings = read_readings_file(readings_path);
    emit(video_check_json(readings, readings_path, chart, s), out, pretty);
    return 0;
}

}  // namespace hydra
