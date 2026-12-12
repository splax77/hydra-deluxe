#include "app/stagetour_library.h"

#include <optional>
#include <stdexcept>
#include <unordered_set>
#include <utility>

#include "core/model.h"              // counted
#include "core/strutil.h"            // append_name, to_lower_ascii
#include "app/song_length.h"         // stated_length_ms
#include "json.hpp"
#include "parse/stagetour_chart.h"   // kChartVersion
#include "store/stored_versions.h"  // stage_tour_install_stamp

namespace hydra::app {

namespace {

using Json = nlohmann::json;

// The section `key` of a song, or null when the song has none. Throws when
// it is there but is not an object.
const Json* section(const Json& song, const char* key, const std::string& id) {
    const auto it = song.find(key);
    if (it == song.end()) return nullptr;
    if (!it->is_object())
        throw std::runtime_error("The Stage Tour manifest's song " + id + " has a " + key +
                                 " that is not a section of fields.");
    return &*it;
}

// The text field `key` of `sec`, or empty when the field or the section is
// missing. Throws when it is there but is not text.
std::string text_field(const Json* sec, const char* key, const std::string& id) {
    if (sec == nullptr) return {};
    const auto it = sec->find(key);
    if (it == sec->end() || it->is_null()) return {};
    if (!it->is_string())
        throw std::runtime_error("The Stage Tour manifest's song " + id + " has a " + key + " that is not text.");
    return it->get<std::string>();
}

// The names field `key` of `sec` as one line of text, or empty when the field
// or the section is missing. The game reads such a field as a list of names,
// and takes a lone name written as text as a list of one
// (RebirthCommon.Song.JsonStringArrayConverter.Read). Several names are joined
// by append_name (core/strutil.h), the one joiner the leaderboard's Charter
// column uses too. Throws when the field
// is neither text nor a list, or the list holds something that is not text,
// as the game's reader does.
std::string names_field(const Json* sec, const char* key, const std::string& id) {
    if (sec == nullptr) return {};
    const auto it = sec->find(key);
    if (it == sec->end() || it->is_null()) return {};
    if (it->is_string()) return it->get<std::string>();
    const std::string refused =
        "The Stage Tour manifest's song " + id + " has a " + key + " that is not text or a list of text.";
    if (!it->is_array()) throw std::runtime_error(refused);
    std::string out;
    for (const Json& name : *it) {
        if (!name.is_string()) throw std::runtime_error(refused);
        append_name(out, name.get<std::string>());
    }
    return out;
}

// The number field `key` of `sec`, or none when the field or the section is
// missing. Throws when it is there but is not a number.
std::optional<double> number_field(const Json* sec, const char* key, const std::string& id) {
    if (sec == nullptr) return std::nullopt;
    const auto it = sec->find(key);
    if (it == sec->end() || it->is_null()) return std::nullopt;
    if (!it->is_number())
        throw std::runtime_error("The Stage Tour manifest's song " + id + " has a " + key +
                                 " that is not a number.");
    return it->get<double>();
}

// Whether the game leaves the song out of its song list: its Chart section's
// Hidden flag is true. A missing flag lists the song, as the game's does
// (SongContainer.LoadManifest).
bool hidden(const Json* chart, const std::string& id) {
    if (chart == nullptr) return false;
    const auto it = chart->find("Hidden");
    if (it == chart->end() || it->is_null()) return false;
    if (!it->is_boolean())
        throw std::runtime_error("The Stage Tour manifest's song " + id + " has a Hidden that is not true or false.");
    return it->get<bool>();
}

// Both lists one read of the manifest makes: the songs the game lists and
// the ones it hides.
struct ManifestSongs {
    std::vector<store::ChartLibraryEntry> listed;
    std::vector<HiddenSong> hidden;
};

ManifestSongs read_manifest_songs(const std::vector<uint8_t>& manifest_json,
                                  const stagetour::PackageIndex& index) {
    Json manifest;
    try {
        manifest = Json::parse(manifest_json.begin(), manifest_json.end());
    } catch (const Json::exception&) {
        throw std::runtime_error("The Stage Tour manifest is not JSON Hydra can read.");
    }
    const auto songs = manifest.is_object() ? manifest.find("Songs") : manifest.end();
    if (songs == manifest.end() || !songs->is_object())
        throw std::runtime_error("The Stage Tour manifest has no Songs section.");

    std::unordered_set<std::string> index_ids;
    for (const stagetour::PackageSong& s : index.songs) index_ids.insert(s.id);
    for (auto it = songs->begin(); it != songs->end(); ++it) {
        if (!index_ids.count(it.key()))
            throw std::runtime_error("The Stage Tour manifest lists the song " + it.key() +
                                     ", which the package's index does not hold.");
    }

    ManifestSongs out;
    for (const stagetour::PackageSong& s : index.songs) {
        const auto it = songs->find(s.id);
        if (it == songs->end()) continue;  // the game lists the manifest's songs
        if (!it->is_object())
            throw std::runtime_error("The Stage Tour manifest's song " + s.id + " is not a section of fields.");
        const Json* song = section(*it, "Song", s.id);
        const Json* chart = section(*it, "Chart", s.id);
        if (hidden(chart, s.id)) {
            out.hidden.push_back({text_field(song, "Name", s.id), text_field(song, "Artist", s.id)});
            continue;
        }

        store::ChartLibraryEntry e;
        e.md5 = s.id;
        e.title = text_field(song, "Name", s.id);
        e.artist = text_field(song, "Artist", s.id);
        e.album = text_field(song, "Album", s.id);
        e.charter = names_field(chart, "Author", s.id);
        store::ChartTimingMeta timing;
        timing.length_ms = stated_length_ms(number_field(song, "SongLength", s.id));
        e.timing = timing;
        out.listed.push_back(std::move(e));
    }
    return out;
}

}  // namespace

std::vector<store::ChartLibraryEntry> stage_tour_library_entries(const std::vector<uint8_t>& manifest_json,
                                                                 const stagetour::PackageIndex& index) {
    return read_manifest_songs(manifest_json, index).listed;
}

std::vector<HiddenSong> stage_tour_hidden_songs(const std::vector<uint8_t>& manifest_json,
                                                const stagetour::PackageIndex& index) {
    return read_manifest_songs(manifest_json, index).hidden;
}

std::string library_listed_line(size_t listed, const std::vector<HiddenSong>& hidden) {
    std::string line = counted(static_cast<int64_t>(listed), "song", "songs");
    if (hidden.empty()) return line;
    int64_t tutorials = 0;
    std::vector<std::string> parts;
    for (const HiddenSong& h : hidden)
        if (h.artist == kTutorialArtist) ++tutorials;
    if (tutorials == 1) parts.push_back("the tutorial");
    if (tutorials > 1) parts.push_back("the " + counted(tutorials, "tutorial", "tutorials"));
    for (const HiddenSong& h : hidden)
        if (h.artist != kTutorialArtist) parts.push_back("the " + to_lower_ascii(h.title));
    // "A", "A and B", "A, B and C".
    std::string left_out;
    for (size_t i = 0; i < parts.size(); ++i) {
        if (i > 0) left_out += i + 1 == parts.size() ? " and " : ", ";
        left_out += parts[i];
    }
    return line + "; " + left_out + " " + is_are(static_cast<int64_t>(hidden.size())) + " left out";
}

StageTourScan scan_stage_tour_package(const ByteSource& package, const stagetour::KeyAssets& keys, stagetour::Decryptor& decryptor,
                                      std::string_view steam_build_id) {
    if (steam_build_id.empty())
        throw std::runtime_error("Steam's app manifest for Stage Tour names no build id, so Hydra cannot tell "
                                 "when a game update makes its results stale.");
    const stagetour::PackageIndex index = stagetour::read_package_index(package);
    const stagetour::KeyAsset* key = stagetour::find_key_asset(keys, index.manifest_key_asset_md5);
    if (key == nullptr)
        throw std::runtime_error("None of the game's key assets decrypts the song package's manifest.");
    StageTourScan out;
    ManifestSongs songs = read_manifest_songs(decryptor.manifest(index, *key), index);
    out.entries = std::move(songs.listed);
    out.hidden = std::move(songs.hidden);
    out.results_stamp =
        store::stage_tour_install_stamp(stagetour::kPackageVersion, stagetour::kChartVersion, steam_build_id);
    return out;
}

}  // namespace hydra::app
