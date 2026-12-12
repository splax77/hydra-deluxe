// hydra_stcheck: checks, on a machine with Stage Tour installed, that Hydra
// can read every song of the user's own install through the game's own
// AssetLoading.dll (stagetour/decryptor.h). It finds the install from Steam's
// folder, reads the package index and the key assets, then decrypts every
// chart and every song's whole audio stream in memory, and prints one line per
// song.
//
// usage: hydra_stcheck --scratch <empty folder> [--decode] [--flams]
//
// With --flams, the tool also counts, over every song and difficulty read
// with Pro Drums on, the notes in the chords the chart reader marks as flams
// (stagetour::StageTourChart::flam_chords), and prints one line per lane,
// named as the screen names a note (note_label in core/model.h). It prints
// the counts twice: once for the songs the game lists, as Hydra's Stage Tour
// library reads them from the manifest (app::stage_tour_library_entries), and
// once for every other song in the package.
//
// With --decode, each song's audio is also decoded through the game's own
// fmodstudio.dll (stagetour/fmod_decoder.h), and the tool prints, for each
// stream, the frames FMOD decoded against the frames the sound bank's header
// gives (stagetour/fsb5_reader.h), then a count of the streams where the two
// match. A song passes only when every one of its streams matches.
//
// The tool itself writes nothing but its report. While the DLL is loaded, the
// process's current folder and its TEMP and TMP folders are the scratch
// folder, so a file the DLL might leave behind lands there; the tool then
// reports whether the folder is still empty. Exit 0 when every song passed and
// the folder is empty, 1 when a song failed or a file was left, 2 when the
// check could not start.

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <chrono>
#include <cstdint>
#include <cstdio>
#include <exception>
#include <memory>
#include <string>
#include <unordered_set>
#include <utility>
#include <vector>

#include "app/stagetour_library.h"
#include "core/model.h"
#include "core/rules.h"
#include "core/winstr.h"
#include "parse/chart_reading.h"
#include "parse/song.h"
#include "parse/stagetour_chart.h"
#include "stagetour/decryptor.h"
#include "stagetour/fmod_decoder.h"
#include "stagetour/fsb5_reader.h"
#include "stagetour/key_assets.h"
#include "stagetour/package.h"
#include "stagetour/song_file.h"

namespace {

namespace st = hydra::stagetour;

// The six difficulties the game offers. The settings that offer them (task U3
// of the Stage Tour plan) are not written yet; this tool reads every one.
constexpr hydra::Difficulty kStageTourDifficulties[] = {
    hydra::Difficulty::Beginner, hydra::Difficulty::Easy,   hydra::Difficulty::Medium,
    hydra::Difficulty::Hard,     hydra::Difficulty::Expert, hydra::Difficulty::ExpertPlus};

void say(const std::string& line) {
    std::fwrite(line.data(), 1, line.size(), stdout);
    std::fputc('\n', stdout);
    std::fflush(stdout);
}

double seconds_since(std::chrono::steady_clock::time_point t0) {
    return std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
}

// Notes counted per lane, in the order the lanes were first seen.
using LaneCounts = std::vector<std::pair<std::string, size_t>>;

void add_one(LaneCounts& counts, const std::string& lane) {
    for (auto& [name, n] : counts)
        if (name == lane) {
            ++n;
            return;
        }
    counts.push_back({lane, 1});
}

// Every lane a Pro Drums chart can hold, each at zero, so a lane with no
// flam still prints its line: each colour's pad, and its cymbal where the
// colour can carry one (allows_cymbals).
LaneCounts every_lane() {
    LaneCounts counts;
    for (int v = static_cast<int>(hydra::NoteColor::Kick); v <= static_cast<int>(hydra::NoteColor::Green); ++v) {
        hydra::ChordNote note{};
        note.colortype = static_cast<hydra::NoteColor>(v);
        counts.push_back({hydra::note_label(note, true), 0});
        if (hydra::allows_cymbals(note.colortype)) {
            note.cymbaltype = hydra::NoteCymbalType::Cymbal;
            counts.push_back({hydra::note_label(note, true), 0});
        }
    }
    return counts;
}

// Each note of each chord `chart` marks as a flam, by its lane's name.
void count_flam_notes(const st::StageTourChart& chart, LaneCounts& counts) {
    for (const size_t i : chart.flam_chords)
        for (const hydra::ChordNote& note : chart.song.sequence.at(i).chord.note_list())
            add_one(counts, hydra::note_label(note, true));
}

// The flam counts for one group of songs: how many songs are in it, how many
// of those have a flam on some difficulty, and the notes in flam chords per
// lane.
struct FlamTally {
    size_t songs = 0;
    size_t songs_with_flam = 0;
    LaneCounts notes = every_lane();
};

void say_flam_tally(const FlamTally& t, const std::string& group) {
    say("songs with a flam on some difficulty, " + group + ": " + std::to_string(t.songs_with_flam) + " of " +
        std::to_string(t.songs));
    say("notes in flam chords, every difficulty, Pro Drums on, per lane, " + group + ":");
    for (const auto& [lane, count] : t.notes) say(lane + ": " + std::to_string(count));
}

int run(const std::vector<std::string>& args) {
    bool decode = false, flams = false, options_ok = args.size() >= 3 && args[1] == "--scratch";
    for (size_t k = 3; options_ok && k < args.size(); ++k) {
        if (args[k] == "--decode") decode = true;
        else if (args[k] == "--flams") flams = true;
        else options_ok = false;
    }
    if (!options_ok) {
        say("usage: hydra_stcheck --scratch <empty folder> [--decode] [--flams]");
        return 2;
    }
    FlamTally flams_listed, flams_unlisted;
    const std::string scratch = args[2];
    if (!hydra::is_directory_utf8(scratch)) {
        say("The scratch folder " + scratch + " does not exist.");
        return 2;
    }
    if (!hydra::list_dir(scratch).empty()) {
        say("The scratch folder " + scratch + " is not empty; give an empty one.");
        return 2;
    }

    const st::InstallSearch install = st::find_user_install();
    if (!install.found()) {
        say(install.reason);
        return 2;
    }
    const st::InstallFiles files = st::install_files(install.folder);
    const std::string& data = files.data_folder;
    const std::string& package = files.package;
    const std::string& dll = files.decryptor_dll;
    say("install: " + install.folder);

    const st::PackageIndex index = st::read_package_index_file(package);
    const st::KeyAssets assets = st::read_key_assets_files(data);
    for (const std::string& problem : assets.problems) say("key asset not read: " + problem);
    const std::vector<const st::KeyAsset*> keys = st::song_key_assets(index, assets);
    say("songs: " + std::to_string(index.songs.size()) + "; key assets read: " + std::to_string(assets.assets.size()));

    // Anything the DLL writes to the current folder or the temp folder lands
    // in the scratch folder.
    const std::wstring scratch_w = hydra::win32_path(scratch);
    if (!SetCurrentDirectoryW(scratch_w.c_str()) || !SetEnvironmentVariableW(L"TEMP", scratch_w.c_str()) ||
        !SetEnvironmentVariableW(L"TMP", scratch_w.c_str())) {
        say("Could not point the current and temp folders at the scratch folder (Windows error " +
            std::to_string(GetLastError()) + ").");
        return 2;
    }

    size_t charts_ok = 0, charts_parsed = 0, audio_ok = 0;
    size_t songs_decoded = 0, streams_total = 0, streams_match = 0;
    double chart_seconds = 0, audio_seconds = 0, decode_seconds = 0;
    {
        st::DllDecryptor decryptor(dll, package);
        std::unique_ptr<st::FmodDecoder> fmod;
        if (decode) fmod = std::make_unique<st::FmodDecoder>(files.fmod_dll);
        // The ids of the songs the game lists: each library entry's id is its
        // song's package id (ChartLibraryEntry::md5).
        std::unordered_set<std::string> listed_ids;
        if (flams) {
            const st::KeyAsset* manifest_key = st::find_key_asset(assets, index.manifest_key_asset_md5);
            if (manifest_key == nullptr) {
                say("None of the game's key assets decrypts the song package's manifest, so the flam counts "
                    "cannot be split into listed songs and the rest.");
                return 2;
            }
            for (const hydra::store::ChartLibraryEntry& e :
                 hydra::app::stage_tour_library_entries(decryptor.manifest(index, *manifest_key), index))
                listed_ids.insert(e.md5);
        }
        for (size_t i = 0; i < index.songs.size(); ++i) {
            const st::PackageSong& song = index.songs[i];
            FlamTally& tally = listed_ids.count(song.id) ? flams_listed : flams_unlisted;
            ++tally.songs;
            std::string line = song.id;
            try {
                const auto t0 = std::chrono::steady_clock::now();
                const std::vector<uint8_t> chart = decryptor.chart(song, *keys[i]);
                chart_seconds += seconds_since(t0);
                line += "\tchart " + std::to_string(chart.size()) + " bytes" + (chart.empty() ? ": empty" : "");
                if (!chart.empty()) ++charts_ok;
                // What the bytes hold is the chart reader's to check: every
                // difficulty, with Pro Drums on and off.
                std::string parsed = "parsed, no bytes left over";
                bool has_flam = false;
                for (const hydra::Difficulty d : kStageTourDifficulties)
                    for (const bool pro : {true, false}) {
                        hydra::ChartReading reading;
                        reading.difficulty = d;
                        reading.prodrums = pro;
                        try {
                            const st::StageTourChart read = st::read_stagetour_chart(chart, reading,
                                                                                     hydra::core::default_rules(),
                                                                                     hydra::kNotesOnlyFills);
                            // Pro Drums on keeps each cymbal apart from its pad.
                            if (flams && pro) {
                                count_flam_notes(read, tally.notes);
                                has_flam = has_flam || !read.flam_chords.empty();
                            }
                        } catch (const std::exception& e) {
                            if (parsed.rfind("parsed", 0) == 0) parsed = std::string("not parsed: ") + e.what();
                        }
                    }
                if (has_flam) ++tally.songs_with_flam;
                line += "; " + parsed;
                if (parsed.rfind("parsed", 0) == 0) ++charts_parsed;
            } catch (const std::exception& e) {
                line += std::string("\tchart failed: ") + e.what();
            }
            try {
                const auto t0 = std::chrono::steady_clock::now();
                const std::vector<uint8_t> audio = decryptor.audio(song, *keys[i]);
                audio_seconds += seconds_since(t0);
                const bool fsb5 = st::starts_fsb5(audio);
                line += "\taudio " + std::to_string(audio.size()) + " of " +
                        std::to_string(song.audio.cipher_length) + " bytes: " + (fsb5 ? "FSB5" : "no FSB5 header");
                if (fsb5) ++audio_ok;
                if (fmod && fsb5) {
                    try {
                        const std::vector<st::Fsb5Stream> header = st::read_fsb5_streams(audio);
                        const auto d0 = std::chrono::steady_clock::now();
                        const std::vector<st::DecodedPcm> pcm = fmod->decode(audio);
                        decode_seconds += seconds_since(d0);
                        bool all_match = pcm.size() == header.size();
                        if (!all_match)
                            line += "\tFMOD gives " + std::to_string(pcm.size()) + " streams, the header " +
                                    std::to_string(header.size());
                        for (size_t k = 0; k < pcm.size(); ++k) {
                            ++streams_total;
                            const bool same_name = k < header.size() && header[k].name == pcm[k].name;
                            const uint64_t want = k < header.size() ? header[k].frames : 0;
                            const bool match = same_name && pcm[k].frames == want;
                            if (match) ++streams_match;
                            all_match = all_match && match;
                            line += "\t" + pcm[k].name + " " + std::to_string(pcm[k].frames) + " of " +
                                    std::to_string(want) + " frames" + (same_name ? "" : " (header names it \"" +
                                    (k < header.size() ? header[k].name : std::string()) + "\")") +
                                    (match ? "" : ": differs");
                        }
                        if (all_match) ++songs_decoded;
                    } catch (const std::exception& e) {
                        line += std::string("\tdecode failed: ") + e.what();
                    }
                }
            } catch (const std::exception& e) {
                line += std::string("\taudio failed: ") + e.what();
            }
            say(line);
        }
    }  // the DLL is unloaded here, before the scratch folder is checked

    const std::vector<hydra::DirEntry> left = hydra::list_dir(scratch);
    for (const hydra::DirEntry& e : left) say("left in the scratch folder: " + e.name);
    const size_t n = index.songs.size();
    say("charts decrypted: " + std::to_string(charts_ok) + " of " + std::to_string(n) +
        ", in " + std::to_string(chart_seconds) + " s");
    say("charts parsed with no bytes left over: " + std::to_string(charts_parsed) + " of " + std::to_string(n));
    say("audio streams read whole with the FSB5 header: " + std::to_string(audio_ok) + " of " + std::to_string(n) +
        ", in " + std::to_string(audio_seconds) + " s");
    if (decode) {
        say("streams whose decoded frames match the header: " + std::to_string(streams_match) + " of " +
            std::to_string(streams_total) + ", in " + std::to_string(decode_seconds) + " s");
        say("songs with every stream decoded and matching: " + std::to_string(songs_decoded) + " of " +
            std::to_string(n));
    }
    if (flams) {
        say_flam_tally(flams_listed, "songs the game lists");
        say_flam_tally(flams_unlisted, "songs the game does not list");
    }
    say("files left in the scratch folder: " + std::to_string(left.size()));
    const bool decoded_ok = !decode || songs_decoded == n;
    return (charts_ok == n && charts_parsed == n && audio_ok == n && decoded_ok && left.empty()) ? 0 : 1;
}

}  // namespace

int main() {
    hydra::binary_stdio();
    try {
        return run(hydra::utf8_argv());
    } catch (const std::exception& e) {
        say(std::string("hydra_stcheck stopped: ") + e.what());
        return 2;
    }
}
