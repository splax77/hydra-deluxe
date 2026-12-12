// hydra_stcheck: checks, on a machine with Stage Tour installed, that Hydra
// can read every song of the user's own install through the game's own
// AssetLoading.dll (stagetour/decryptor.h). It finds the install from Steam's
// folder, reads the package index and the key assets, then decrypts every
// chart and every song's whole audio stream in memory, and prints one line per
// song.
//
// usage: hydra_stcheck --scratch <empty folder>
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
#include <vector>

#include "core/rules.h"
#include "core/winstr.h"
#include "parse/chart_reading.h"
#include "parse/song.h"  // kNotesOnlyFills
#include "parse/stagetour_chart.h"
#include "stagetour/decryptor.h"
#include "stagetour/install.h"
#include "stagetour/key_assets.h"
#include "stagetour/package.h"
#include "stagetour/steam_folder.h"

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

// The audio is an FMOD sound bank (FSB5). No other code in Hydra names that
// header yet, so this is its one place; a reader of the audio that comes later
// takes it over.
bool starts_fsb5(const std::vector<uint8_t>& audio) {
    return audio.size() >= 4 && audio[0] == 0x46 && audio[1] == 0x53 && audio[2] == 0x42 && audio[3] == 0x35;
}

double seconds_since(std::chrono::steady_clock::time_point t0) {
    return std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
}

int run(const std::vector<std::string>& args) {
    if (args.size() != 3 || args[1] != "--scratch") {
        say("usage: hydra_stcheck --scratch <empty folder>");
        return 2;
    }
    const std::string scratch = args[2];
    if (!hydra::is_directory_utf8(scratch)) {
        say("The scratch folder " + scratch + " does not exist.");
        return 2;
    }
    if (!hydra::list_dir(scratch).empty()) {
        say("The scratch folder " + scratch + " is not empty; give an empty one.");
        return 2;
    }

    const st::SteamFolderSearch steam = st::steam_folder();
    if (!steam.found()) {
        say(steam.reason);
        return 2;
    }
    const st::InstallSearch install = st::find_install(steam.folder);
    if (!install.found()) {
        say(install.reason);
        return 2;
    }
    // The three files Hydra reads, where docs/stage-tour/README.md, "How
    // Hydra will get the songs", puts them.
    const std::string data = hydra::join_folder(install.folder, "StageTour_Data");
    const std::string package = hydra::join_folder(hydra::join_folder(data, "StreamingAssets"), "songs.pac");
    const std::string dll =
        hydra::join_folder(hydra::join_folder(hydra::join_folder(data, "Plugins"), "x86_64"), "AssetLoading.dll");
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
    double chart_seconds = 0, audio_seconds = 0;
    {
        st::DllDecryptor decryptor(dll, package);
        for (size_t i = 0; i < index.songs.size(); ++i) {
            const st::PackageSong& song = index.songs[i];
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
                for (const hydra::Difficulty d : kStageTourDifficulties)
                    for (const bool pro : {true, false}) {
                        hydra::ChartReading reading;
                        reading.difficulty = d;
                        reading.prodrums = pro;
                        try {
                            (void)st::read_stagetour_chart(chart, reading, hydra::core::default_rules(),
                                                           hydra::kNotesOnlyFills);
                        } catch (const std::exception& e) {
                            if (parsed.rfind("parsed", 0) == 0) parsed = std::string("not parsed: ") + e.what();
                        }
                    }
                line += "; " + parsed;
                if (parsed.rfind("parsed", 0) == 0) ++charts_parsed;
            } catch (const std::exception& e) {
                line += std::string("\tchart failed: ") + e.what();
            }
            try {
                const auto t0 = std::chrono::steady_clock::now();
                const std::vector<uint8_t> audio = decryptor.audio(song, *keys[i]);
                audio_seconds += seconds_since(t0);
                const bool fsb5 = starts_fsb5(audio);
                line += "\taudio " + std::to_string(audio.size()) + " of " +
                        std::to_string(song.audio.cipher_length) + " bytes: " + (fsb5 ? "FSB5" : "no FSB5 header");
                if (fsb5) ++audio_ok;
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
    say("files left in the scratch folder: " + std::to_string(left.size()));
    return (charts_ok == n && charts_parsed == n && audio_ok == n && left.empty()) ? 0 : 1;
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
