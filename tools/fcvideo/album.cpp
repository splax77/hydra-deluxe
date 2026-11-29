#include "album.h"

#include <cmath>
#include <sstream>
#include <stdexcept>

#include "core/strutil.h"
#include "core/winstr.h"

namespace fcvideo {

namespace {

// The shown names the README's song-start rule is written in. `hydra_replay
// score` prints the name Clone Hero shows, and Clone Hero 1.1.0.6142's list
// (data/clone-hero-1.1.0.6142-section-names.tsv) shows the README's marker
// intro as "Intro", outro and practice_outro as "Outro", and verse_1a as
// "Verse 1a".
constexpr const char* kIntroShown = "Intro";
constexpr const char* kOutroShown = "Outro";
constexpr const char* kVerse1aShown = "Verse 1a";

// The README's gap: a song start is taken only when it is more than a minute
// after the last song started.
constexpr double kMinSongGapMs = 60000.0;

// Whether section i opens a new song by the README's rule, before the gap is
// checked: it is an intro, or a verse 1a whose previous section is an outro.
bool opens_song(const std::vector<ScoreSection>& s, size_t i) {
    if (s[i].name == kIntroShown) return true;
    return s[i].name == kVerse1aShown && i > 0 && s[i - 1].name == kOutroShown;
}

std::optional<double> song_length(const AlbumSong& s) {
    if (!s.end_ms) return std::nullopt;
    return *s.end_ms - s.start_ms;
}

}  // namespace

std::vector<ScoreSection> sections_from_score(const nlohmann::json& score) {
    auto it = score.find("sections");
    if (it == score.end() || !it->is_array()) throw std::runtime_error("score's JSON has no \"sections\" list");
    std::vector<ScoreSection> out;
    for (const nlohmann::json& s : *it) {
        if (!s.is_object() || !s.contains("tick") || !s.contains("ms") || !s.contains("name") ||
            !s["tick"].is_number() || !s["ms"].is_number() || !s["name"].is_string())
            throw std::runtime_error("a section in score's JSON lacks its tick, ms or name");
        out.push_back(ScoreSection{s["tick"].get<long long>(), s["ms"].get<double>(), s["name"].get<std::string>()});
    }
    return out;
}

std::vector<AlbumSong> split_songs(const std::vector<ScoreSection>& sections, std::optional<double> chart_end_ms) {
    std::vector<AlbumSong> songs;
    AlbumSong first;
    first.number = 1;
    if (!sections.empty() && sections.front().ms <= 0) first.first_section = 0;
    songs.push_back(first);
    for (size_t i = 0; i < sections.size(); ++i) {
        if (!opens_song(sections, i)) continue;
        if (sections[i].ms - songs.back().start_ms <= kMinSongGapMs) continue;
        songs.back().end_ms = sections[i].ms;
        AlbumSong next;
        next.number = songs.back().number + 1;
        next.start_ms = sections[i].ms;
        next.first_section = i;
        songs.push_back(next);
    }
    songs.back().end_ms = chart_end_ms;
    return songs;
}

std::vector<SiblingIni> read_siblings(const std::string& album_folder) {
    std::vector<SiblingIni> out;
    const std::string parent = hydra::parent_folder(hydra::trim_trailing_separators(album_folder));
    if (parent.empty()) return out;
    for (const hydra::DirEntry& e : hydra::list_dir(parent)) {
        if (!e.is_dir) continue;
        const std::string folder = hydra::join_folder(parent, e.name);
        if (hydra::same_folder(folder, album_folder)) continue;
        const std::string ini = hydra::join_folder(folder, "song.ini");
        if (!hydra::file_exists_utf8(ini)) continue;
        SiblingIni s;
        s.path = ini;
        std::istringstream in(hydra::read_file_text(ini));
        std::string line;
        while (std::getline(in, line)) {
            std::optional<hydra::IniPair> kv = hydra::split_ini_line(line);
            if (!kv) continue;
            const std::string key = hydra::to_lower_ascii(kv->key);
            if (key == "name" && !s.name) s.name = kv->whole_value;
            else if (key == "track" && !s.track) {
                std::optional<double> v = hydra::parse_finite_number(kv->value);
                if (v && *v == std::floor(*v)) s.track = static_cast<int>(*v);
            } else if (key == "song_length" && !s.song_length_ms) {
                s.song_length_ms = hydra::parse_finite_number(kv->value);
            }
        }
        out.push_back(std::move(s));
    }
    return out;
}

void name_songs(std::vector<AlbumSong>& songs, const std::vector<SiblingIni>& siblings) {
    for (AlbumSong& song : songs) {
        std::vector<const SiblingIni*> claims;
        for (const SiblingIni& s : siblings)
            if (s.track && *s.track == song.number && s.name) claims.push_back(&s);
        if (claims.empty()) {
            song.name_note = "no song.ini beside the album chart names track " + std::to_string(song.number);
            continue;
        }
        if (claims.size() == 1) {
            song.name = *claims[0]->name;
            song.name_source = claims[0]->path;
            continue;
        }
        std::optional<double> own = song_length(song);
        if (!own) {
            song.name_note = std::to_string(claims.size()) + " charts claim track " + std::to_string(song.number) +
                             " and this song's own length is not known";
            continue;
        }
        const SiblingIni* best = nullptr;
        double best_gap = 0;
        bool tie = false;
        bool unmeasured = false;
        for (const SiblingIni* c : claims) {
            if (!c->song_length_ms) {
                unmeasured = true;
                continue;
            }
            double gap = std::fabs(*c->song_length_ms - *own);
            if (!best || gap < best_gap) {
                best = c;
                best_gap = gap;
                tie = false;
            } else if (gap == best_gap) {
                tie = true;
            }
        }
        if (!best || tie || unmeasured) {
            song.name_note = std::to_string(claims.size()) + " charts claim track " + std::to_string(song.number) +
                             (unmeasured ? " and one has no song_length" : " and their lengths do not pick one");
            continue;
        }
        song.name = *best->name;
        song.name_source = best->path;
    }
}

nlohmann::ordered_json album_json(const std::vector<AlbumSong>& songs) {
    using nlohmann::ordered_json;
    ordered_json out = ordered_json::array();
    for (const AlbumSong& s : songs) {
        ordered_json j;
        j["song"] = s.number;
        j["start_ms"] = s.start_ms;
        j["end_ms"] = s.end_ms ? ordered_json(*s.end_ms) : ordered_json(nullptr);
        j["first_section"] = s.first_section ? ordered_json(*s.first_section) : ordered_json(nullptr);
        j["name"] = s.name ? ordered_json(*s.name) : ordered_json("unknown");
        j["name_source"] = s.name_source ? ordered_json(*s.name_source) : ordered_json(nullptr);
        if (!s.name_note.empty()) j["name_note"] = s.name_note;
        out.push_back(std::move(j));
    }
    return out;
}

}  // namespace fcvideo
