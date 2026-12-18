// hydra_stcheck: checks, on a machine with Stage Tour installed, that Hydra
// can read every song of the user's own install through the game's own
// AssetLoading.dll (stagetour/decryptor.h). It finds the install from Steam's
// folder and reads the package index and the key assets. Then it runs the
// library scan twice (app::StageTourSongs::scan), which also fills Hydra's
// store of decrypted charts (app/stagetour_chart_store.h), and prints after
// each scan how many charts it decrypted, how many times it opened the
// decryptor, how long it took, and the store folder's file count and size.
// Last it reads every chart through StageTourSongs::song_file, which reads it
// from the store when the store holds it, and every song's whole audio stream
// in memory, and prints one line per song.
//
// usage: hydra_stcheck --scratch <empty folder> [--fresh-store] [--decode] [--flams] [--song <id>]...
//
// With --fresh-store, Stage Tour's database path (app::PathOverrides) is put
// in the scratch folder, so the store (app::stage_tour_chart_folder, which
// follows that path) starts empty there and the user's own store is not
// touched. Without it, the scans fill the user's own store and remove the
// stored charts the package no longer holds, as the app's own scan does.
//
// With --song (app::kSongFlag), the tool checks only the songs named, each by
// its package index id; it may be given more than once.
//
// With --flams, the tool also counts, over every song read on Expert+ with
// Pro Drums on, the notes in the chords the chart reader marks as flams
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
// --decode also checks the path the Preview plays a Stage Tour track by. Each
// track is rebuilt as an Ogg Vorbis file (stagetour/fsb5_vorbis.h) and read to
// the end through the Preview's reader (audio::decode_audio, which opens it with
// open_stem_reader). The tool prints, per track, the setup header id the bank
// stores, the layer count, the channel count, the frames read against FMOD's,
// and the largest difference between the two decodes in 16-bit steps. That
// difference is printed and not judged. A track passes when it rebuilds and
// opens, its channel count, sample rate and frames equal FMOD's, and it seeks
// as the StemReader contract says (audio/stem_reader.h): a block read after a
// seek to the middle frame, and again after a seek back to frame 0, equals the
// same frames of the straight-through read exactly. A track that does not
// rebuild prints the rebuild's own reason. A song passes this check only when
// every one of its tracks does.
//
// The tool reads Stage Tour's settings file through app::load_tool_settings,
// so a refused file stops the run before anything opens.
//
// The tool itself writes nothing but its report and the store's files. While
// the DLL is loaded, the process's current folder and its TEMP and TMP folders
// are the scratch folder, so a file the DLL might leave behind lands there;
// the tool then reports whether the folder is still empty, the store folder
// --fresh-store put there aside. Exit 0 when every song passed and the folder
// is empty, 1 when a song failed or a file was left, 2 when the check could
// not start.

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <exception>
#include <limits>
#include <memory>
#include <optional>
#include <string>
#include <unordered_set>
#include <utility>
#include <vector>

#include "app/config.h"     // PathOverrides, stage_tour_chart_folder
#include "app/game_flag.h"  // kSongFlag
#include "app/stagetour_library.h"
#include "app/stagetour_song.h"  // open_stage_tour_songs, release_stage_tour_songs
#include "audio/decode.h"
#include "audio/stem_reader.h"
#include "audio/stream_mix.h"  // StreamMix::kBlockFrames, the Preview's read block
#include "core/fill_rule.h"  // FillDeadlineRule
#include "core/model.h"
#include "core/rules.h"
#include "core/winstr.h"
#include "parse/chart_reading.h"
#include "parse/song.h"
#include "parse/stagetour_chart.h"
#include "stagetour/decryptor.h"
#include "stagetour/fmod_decoder.h"
#include "stagetour/fsb5_reader.h"
#include "stagetour/fsb5_vorbis.h"
#include "stagetour/key_assets.h"
#include "stagetour/package.h"
#include "stagetour/song_file.h"
#include "store/chart_hash.h"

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
// of those have a flam, and the notes in flam chords per lane, on Expert+.
struct FlamTally {
    size_t songs = 0;
    size_t songs_with_flam = 0;
    LaneCounts notes = every_lane();
};

void say_flam_tally(const FlamTally& t, const std::string& group) {
    say("songs with a flam on Expert+, " + group + ": " + std::to_string(t.songs_with_flam) + " of " +
        std::to_string(t.songs));
    say("notes in flam chords, Expert+, Pro Drums on, per lane, " + group + ":");
    for (const auto& [lane, count] : t.notes) say(lane + ": " + std::to_string(count));
}

std::string hex32(uint32_t v) {
    char text[16];
    std::snprintf(text, sizeof(text), "0x%08X", v);
    return text;
}

// Sample `i` of `pcm` (counted across its channels) in 16-bit steps. A float
// sample of 1 is full scale, the 16-bit range's half, in the floats the
// Preview's Vorbis reader gives (stb_vorbis's own, audio/vorbis_reader.cpp), so
// both decodes are put on that scale.
constexpr double kStepsPerUnit = -static_cast<double>(std::numeric_limits<int16_t>::min());
double fmod_sample_steps(const st::DecodedPcm& pcm, size_t i) {
    if (pcm.format == st::PcmFormat::Int16) {
        int16_t v = 0;
        std::memcpy(&v, pcm.samples.data() + i * sizeof v, sizeof v);
        return v;
    }
    float v = 0;
    std::memcpy(&v, pcm.samples.data() + i * sizeof v, sizeof v);
    return static_cast<double>(v) * kStepsPerUnit;
}

std::string format_shape(int64_t channels, int64_t rate, int64_t frames) {
    return hydra::counted(channels, "channel", "channels") + " at " + std::to_string(rate) + " Hz, " +
           std::to_string(frames) + " frames";
}

// Seeks `reader` to `frame` and reads one Preview block. Empty when the block
// equals the same frames of the straight-through read `whole`; otherwise what
// differed.
std::string seek_mismatch(hydra::audio::StemReader& reader, const hydra::audio::DecodedAudio& whole,
                          int64_t frame) {
    constexpr int64_t kBlock = hydra::audio::StreamMix::kBlockFrames;
    const size_t ch = static_cast<size_t>(whole.channels);
    const int64_t want = std::min(kBlock, whole.frames() - frame);
    std::vector<float> block(static_cast<size_t>(kBlock) * ch);
    reader.seek(frame);
    const int64_t got = reader.read(block.data(), kBlock);
    const std::string where = "a read after a seek to frame " + std::to_string(frame);
    if (got != want)
        return where + " gave " + std::to_string(got) + " frames, and the straight-through read has " +
               std::to_string(want) + " there: seek differs";
    for (size_t j = 0; j < static_cast<size_t>(got) * ch; ++j)
        if (block[j] != whole.samples[static_cast<size_t>(frame) * ch + j])
            return where + " differs from the straight-through read at frame " +
                   std::to_string(frame + static_cast<int64_t>(j / ch)) + ", channel " + std::to_string(j % ch) +
                   ": seek differs";
    return {};
}

// What the check of one rebuilt track found.
struct RebuiltTrack {
    std::string text;
    bool pass = false;
};

// Rebuilds the track `stream` of `bank`, reads it through the Preview's reader
// and compares it with FMOD's decode of the same track.
RebuiltTrack check_rebuilt(const std::vector<uint8_t>& bank, const st::Fsb5Stream& stream,
                           const st::DecodedPcm& fmod) {
    RebuiltTrack r;
    r.text = "rebuilt: setup id " + (stream.setup_id ? hex32(*stream.setup_id) : std::string("none stored")) +
             ", " + hydra::counted(stream.layers, "layer", "layers") + ", " +
             hydra::counted(stream.channels, "channel", "channels");
    try {
        std::vector<uint8_t> ogg = st::fsb5_stream_ogg_vorbis(bank, stream);
        const hydra::audio::DecodedAudio whole = hydra::audio::decode_audio(ogg);
        bool pass = true;
        r.text += "; read " + format_shape(whole.channels, whole.sample_rate, whole.frames()) + ", FMOD " +
                  format_shape(fmod.channels, fmod.sample_rate, static_cast<int64_t>(fmod.frames));
        if (whole.channels != static_cast<int>(fmod.channels) ||
            whole.sample_rate != static_cast<int>(fmod.sample_rate) ||
            whole.frames() != static_cast<int64_t>(fmod.frames)) {
            r.text += ": differs";
            pass = false;
        }
        if (whole.channels == static_cast<int>(fmod.channels)) {
            const size_t fmod_samples = fmod.samples.size() / st::pcm_sample_bytes(fmod.format);
            const size_t n = std::min(whole.samples.size(), fmod_samples);
            double largest = 0;
            for (size_t j = 0; j < n; ++j)
                largest = std::max(largest, std::fabs(static_cast<double>(whole.samples[j]) * kStepsPerUnit -
                                                      fmod_sample_steps(fmod, j)));
            char text[64];
            std::snprintf(text, sizeof(text), "%g", largest);
            r.text += std::string("; largest difference from FMOD ") + text + " 16-bit steps";
        } else {
            r.text += "; samples not compared, because the channel counts differ";
        }
        hydra::audio::StemBytes bytes;
        bytes.owned = std::move(ogg);
        const std::unique_ptr<hydra::audio::StemReader> reader = hydra::audio::open_stem_reader(std::move(bytes));
        std::string seek = seek_mismatch(*reader, whole, whole.frames() / 2);
        if (seek.empty()) seek = seek_mismatch(*reader, whole, 0);
        if (seek.empty()) {
            r.text += "; seeks to the middle and back to the start match";
        } else {
            r.text += "; " + seek;
            pass = false;
        }
        r.pass = pass;
    } catch (const std::exception& e) {
        r.text += std::string(": failed: ") + e.what();
    }
    return r;
}

// One library scan through `songs` (StageTourSongs::scan), timed, and one line
// saying what it cost by the handle's own counts and what the store folder
// `store_folder` holds after it: its files and their bytes. `which` numbers the
// scan in the line.
hydra::app::StageTourScan scan_and_say(hydra::app::StageTourSongs& songs, const std::string& store_folder,
                                       int which) {
    const uint64_t opens = songs.decryptor_opens();
    const uint64_t decrypted = songs.charts_decrypted();
    const auto t0 = std::chrono::steady_clock::now();
    hydra::app::StageTourScan scan = songs.scan();
    const double took = seconds_since(t0);
    const uint64_t opened_now = songs.decryptor_opens() - opens;
    const uint64_t decrypted_now = songs.charts_decrypted() - decrypted;
    size_t files = 0;
    uint64_t bytes = 0;
    for (const hydra::DirEntry& e : hydra::list_dir(store_folder))
        if (!e.is_dir) {
            ++files;
            bytes += e.size;
        }
    say("scan " + std::to_string(which) + ": decrypted " + std::to_string(decrypted_now) + " of the " +
        std::to_string(songs.index().songs.size()) + " charts in the package index, opened the decryptor " +
        hydra::counted(static_cast<int64_t>(opened_now), "time", "times") + ", in " + std::to_string(took) +
        " s; the store folder holds " + hydra::counted(static_cast<int64_t>(files), "file", "files") + ", " +
        std::to_string(bytes) + " bytes");
    return scan;
}

int run(const std::vector<std::string>& args) {
    bool decode = false, flams = false, fresh_store = false,
         options_ok = args.size() >= 3 && args[1] == "--scratch";
    std::unordered_set<std::string> wanted;  // the --song ids; empty means every song
    for (size_t k = 3; options_ok && k < args.size(); ++k) {
        if (args[k] == "--decode") decode = true;
        else if (args[k] == "--flams") flams = true;
        else if (args[k] == "--fresh-store") fresh_store = true;
        else if (args[k] == hydra::app::kSongFlag && k + 1 < args.size() && !args[k + 1].empty())
            wanted.insert(args[++k]);
        else options_ok = false;
    }
    if (!options_ok) {
        say("usage: hydra_stcheck --scratch <empty folder> [--fresh-store] [--decode] [--flams] [" +
            std::string(hydra::app::kSongFlag) + " <id>]...");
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

    // The charts are read under the fill rule Stage Tour's own settings file
    // gives, as the app reads them in Stage Tour mode
    // (app::read_stage_tour_song).
    hydra::app::set_game_mode(hydra::app::GameMode::StageTour);
    hydra::app::Settings settings;
    if (const int code = hydra::app::load_tool_settings(settings, std::nullopt)) return code;
    const hydra::FillDeadlineRule fills = settings.fill_rule;

    const st::InstallSearch install = st::find_user_install();
    if (!install.found()) {
        say(install.reason);
        return 2;
    }
    const st::InstallFiles files = st::install_files(install.folder);
    say("install: " + install.folder);
    if (fresh_store) {
        hydra::app::PathOverrides over = hydra::app::path_overrides();
        over.stagetour_db_path = hydra::join_folder(
            scratch, std::string(hydra::app::database_file_name(hydra::app::GameMode::StageTour)));
        hydra::app::set_path_overrides(std::move(over));
    }
    const std::string store_folder = hydra::app::stage_tour_chart_folder();
    say("chart store: " + store_folder);

    // Anything the DLL writes to the current folder or the temp folder lands
    // in the scratch folder. The install's open below loads the DLL, so this
    // comes first.
    const std::wstring scratch_w = hydra::win32_path(scratch);
    if (!SetCurrentDirectoryW(scratch_w.c_str()) || !SetEnvironmentVariableW(L"TEMP", scratch_w.c_str()) ||
        !SetEnvironmentVariableW(L"TMP", scratch_w.c_str())) {
        say("Could not point the current and temp folders at the scratch folder (Windows error " +
            std::to_string(GetLastError()) + ").");
        return 2;
    }

    // The songs this run checks: every song, or the ones --song names.
    std::vector<size_t> checked;
    size_t charts_ok = 0, charts_parsed = 0, audio_ok = 0;
    size_t songs_decoded = 0, streams_total = 0, streams_match = 0;
    size_t songs_rebuilt = 0, tracks_total = 0, tracks_rebuilt = 0;
    double chart_seconds = 0, audio_seconds = 0, decode_seconds = 0, rebuild_seconds = 0;
    uint64_t charts_decrypted_again = 0;  // chart reads after the scans that the store did not serve
    {
        // The install as the app opens it (app::open_stage_tour_songs): its
        // package index, its key assets and the game's decryptor.
        const std::shared_ptr<hydra::app::StageTourSongs> songs =
            hydra::app::open_stage_tour_songs(install.folder, st::Decrypt::Dll, install.build_id);
        const st::PackageIndex& index = songs->index();
        const st::KeyAssets& assets = songs->keys();
        for (const std::string& problem : assets.problems) say("key asset not read: " + problem);
        say("songs: " + std::to_string(index.songs.size()) +
            "; key assets read: " + std::to_string(assets.assets.size()));
        // A name the package index lacks stops the run before anything is
        // decrypted.
        for (size_t i = 0; i < index.songs.size(); ++i)
            if (wanted.empty() || wanted.count(index.songs[i].id)) checked.push_back(i);
        for (const std::string& id : wanted) {
            const bool known = std::any_of(checked.begin(), checked.end(),
                                           [&](size_t i) { return index.songs[i].id == id; });
            if (!known) {
                say("The package index holds no song with the id " + id + ".");
                return 2;
            }
        }
        if (!wanted.empty()) say("songs checked: " + std::to_string(checked.size()));

        // The library scan, twice: the first fills the store with every chart
        // it lacks, the second finds each one there.
        const hydra::app::StageTourScan first_scan = scan_and_say(*songs, store_folder, 1);
        scan_and_say(*songs, store_folder, 2);

        std::unique_ptr<st::FmodDecoder> fmod;
        if (decode) fmod = std::make_unique<st::FmodDecoder>(files.fmod_dll);
        // The ids of the songs the game lists: the first scan's entries, each
        // named by its song's package id (ChartLibraryEntry::md5).
        std::unordered_set<hydra::store::ChartHash> listed_ids;
        for (const hydra::store::ChartLibraryEntry& e : first_scan.entries) listed_ids.insert(e.md5);
        for (const size_t i : checked) {
            const st::PackageSong& song = index.songs[i];
            FlamTally& tally = listed_ids.count(hydra::store::ChartHash::from_stage_tour_id(song.id))
                                   ? flams_listed
                                   : flams_unlisted;
            ++tally.songs;
            std::string line = song.id;
            try {
                const uint64_t decrypted_before = songs->charts_decrypted();
                const auto t0 = std::chrono::steady_clock::now();
                const std::vector<uint8_t> chart = songs->song_file(song.id);
                chart_seconds += seconds_since(t0);
                charts_decrypted_again += songs->charts_decrypted() - decrypted_before;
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
                                                                                     fills);
                            // Pro Drums on keeps each cymbal apart from its pad.
                            // A chart's flam flags reach only its stored Expert
                            // notes, which Expert and Expert+ both read
                            // (read_drums in parse/stagetour_chart.cpp), so one
                            // reading counts each flam once. Expert+ is the one
                            // that counts a flam chord's kick: Expert drops a
                            // kick the chart flags Expert+ only, and Expert+
                            // drops one flagged not-on-Expert+, a flag no
                            // shipped chart uses (docs/stage-tour/README.md,
                            // section 2). Which chords are flams does not
                            // depend on the kick (has_one_lane in the reader).
                            if (flams && pro && d == hydra::Difficulty::ExpertPlus) {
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
                const std::vector<uint8_t> audio = songs->song_audio(song.id);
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
                        bool all_rebuilt = all_match;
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
                            // The rebuilt track is compared with FMOD's decode of
                            // the same track, so only a track both name alike.
                            if (!same_name) {
                                all_rebuilt = false;
                                continue;
                            }
                            const auto r0 = std::chrono::steady_clock::now();
                            const RebuiltTrack rebuilt = check_rebuilt(audio, header[k], pcm[k]);
                            rebuild_seconds += seconds_since(r0);
                            line += "; " + rebuilt.text;
                            if (rebuilt.pass) ++tracks_rebuilt;
                            all_rebuilt = all_rebuilt && rebuilt.pass;
                        }
                        // A header track FMOD gave nothing for is a track not checked.
                        for (size_t k = pcm.size(); k < header.size(); ++k)
                            line += "\t" + header[k].name + ": FMOD decoded no stream for it, so it was not rebuilt";
                        tracks_total += header.size();
                        if (all_match) ++songs_decoded;
                        if (all_rebuilt) ++songs_rebuilt;
                    } catch (const std::exception& e) {
                        line += std::string("\tdecode failed: ") + e.what();
                    }
                }
            } catch (const std::exception& e) {
                line += std::string("\taudio failed: ") + e.what();
            }
            say(line);
        }
    }
    // Each read that opened the decryptor loaded and freed its DLL itself, and the FMOD DLL
    // went with the block; the process also lets go of the install's cached
    // index and keys before the scratch folder is checked.
    hydra::app::release_stage_tour_songs();

    // What is left in the scratch folder, the store folder --fresh-store put
    // there aside: that folder is the tool's own, not the DLL's.
    std::vector<hydra::DirEntry> left;
    for (const hydra::DirEntry& e : hydra::list_dir(scratch))
        if (!(fresh_store && e.is_dir && e.name == hydra::app::kStageTourChartFolderName)) left.push_back(e);
    for (const hydra::DirEntry& e : left) say("left in the scratch folder: " + e.name);
    const size_t n = checked.size();
    say("charts read: " + std::to_string(charts_ok) + " of " + std::to_string(n) + ", in " +
        std::to_string(chart_seconds) + " s; " + std::to_string(charts_decrypted_again) +
        " of them decrypted, the rest read from the store");
    say("charts parsed with no bytes left over: " + std::to_string(charts_parsed) + " of " + std::to_string(n));
    say("audio streams read whole with the FSB5 header: " + std::to_string(audio_ok) + " of " + std::to_string(n) +
        ", in " + std::to_string(audio_seconds) + " s");
    if (decode) {
        say("streams whose decoded frames match the header: " + std::to_string(streams_match) + " of " +
            std::to_string(streams_total) + ", in " + std::to_string(decode_seconds) + " s");
        say("songs with every stream decoded and matching: " + std::to_string(songs_decoded) + " of " +
            std::to_string(n));
        say("tracks rebuilt, read and seeked with FMOD's channels, rate and frames: " +
            std::to_string(tracks_rebuilt) + " of " + std::to_string(tracks_total) + ", in " +
            std::to_string(rebuild_seconds) + " s");
        say("songs with every track rebuilt and matching: " + std::to_string(songs_rebuilt) + " of " +
            std::to_string(n));
    }
    if (flams) {
        say_flam_tally(flams_listed, "songs the game lists");
        say_flam_tally(flams_unlisted, "songs the game does not list");
    }
    say("files left in the scratch folder: " + std::to_string(left.size()));
    const bool decoded_ok = !decode || (songs_decoded == n && songs_rebuilt == n);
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
