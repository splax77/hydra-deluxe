#include "app/stagetour_song.h"

#include <algorithm>
#include <functional>
#include <stdexcept>
#include <utility>

#include "parse/stagetour_chart.h"  // read_stagetour_chart
#include "search/graph.h"           // fill_rule_for
#include "search/pather.h"          // analyze_chart

namespace hydra::app {

namespace {

stagetour::SongSource::Decrypt g_stage_tour_decrypt = stagetour::SongSource::Decrypt::Dll;

}  // namespace

void set_stage_tour_decrypt_for_test(stagetour::SongSource::Decrypt decrypt) { g_stage_tour_decrypt = decrypt; }

stagetour::SongSource::Decrypt stage_tour_decrypt() { return g_stage_tour_decrypt; }

stagetour::InstallSearch find_stage_tour_install(const Settings& settings) {
    return stagetour::find_user_install(settings.stage_tour_folder);
}

stagetour::InstallSearch require_stage_tour_install(const Settings& settings) {
    stagetour::InstallSearch found = find_stage_tour_install(settings);
    if (!found.found()) throw std::runtime_error(found.reason);
    return found;
}

std::string unlisted_song_sentence(std::string_view song_id) {
    return "The game lists no song with the id \"" + std::string(song_id) + "\".";
}

KindedError unlisted_song_error(std::string_view song_id) {
    return KindedError(ErrorKind::AlreadyPlain, unlisted_song_sentence(song_id));
}

const ScanItem* find_listed_song(const std::vector<ScanItem>& entries, std::string_view song_id) {
    const auto it = std::find_if(entries.begin(), entries.end(),
                                 [&](const ScanItem& e) { return e.md5 == song_id; });
    return it == entries.end() ? nullptr : &*it;
}

Song read_stage_tour_song(const std::vector<uint8_t>& file, const AnalysisSettings& settings) {
    return stagetour::read_stagetour_chart(file, settings.reading(), settings.rules,
                                           fill_rule_for(settings.legacy_fills))
        .song;
}

ItemAnalyzer stage_tour_item_analyzer(stagetour::SongSource& source, std::mutex& source_lock) {
    return [&source, &source_lock](const ScanItem& item, const AnalysisSettings& settings,
                                   const std::function<void(float)>& on_progress) {
        std::vector<uint8_t> file;
        {
            const std::lock_guard<std::mutex> hold(source_lock);
            file = source.song_file(item.md5);
        }
        Song song = read_stage_tour_song(file, settings);
        HydraRecord record = analyze_chart(song, settings, on_progress);
        return AnalysisResult{std::move(record), std::move(song)};
    };
}

}  // namespace hydra::app
