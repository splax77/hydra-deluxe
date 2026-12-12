#include "app/stagetour_library.h"

#include <optional>
#include <stdexcept>
#include <unordered_set>
#include <utility>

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
// with ", ", the form the leaderboard's charter column already shows several
// charters in (join_charters in net/dmbot_client.cpp). Throws when the field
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
        if (!out.empty()) out += ", ";
        out += name.get<std::string>();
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

}  // namespace

std::vector<store::ChartLibraryEntry> stage_tour_library_entries(const std::vector<uint8_t>& manifest_json,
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

    std::vector<store::ChartLibraryEntry> out;
    for (const stagetour::PackageSong& s : index.songs) {
        const auto it = songs->find(s.id);
        if (it == songs->end()) continue;  // the game lists the manifest's songs
        if (!it->is_object())
            throw std::runtime_error("The Stage Tour manifest's song " + s.id + " is not a section of fields.");
        const Json* song = section(*it, "Song", s.id);
        const Json* chart = section(*it, "Chart", s.id);
        if (hidden(chart, s.id)) continue;

        store::ChartLibraryEntry e;
        e.md5 = s.id;
        e.title = text_field(song, "Name", s.id);
        e.artist = text_field(song, "Artist", s.id);
        e.album = text_field(song, "Album", s.id);
        e.charter = names_field(chart, "Author", s.id);
        store::ChartTimingMeta timing;
        timing.length_ms = stated_length_ms(number_field(song, "SongLength", s.id));
        e.timing = timing;
        out.push_back(std::move(e));
    }
    return out;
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
    out.entries = stage_tour_library_entries(decryptor.manifest(index, *key), index);
    out.results_stamp =
        store::stage_tour_install_stamp(stagetour::kPackageVersion, stagetour::kChartVersion, steam_build_id);
    return out;
}

}  // namespace hydra::app
