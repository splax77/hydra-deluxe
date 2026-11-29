// Tests of game_files.cpp and launch.cpp: the game's files, the Rewired key's
// backup and restore, the refusals and the minimized launch (task NP-CH1-H1).
// Every input is real: a copy of this machine's Clone Hero user folder, a
// scratch registry key under HKCU that the test makes and deletes, a real
// Windows program, and a kept run's stats file.

#include <windows.h>

#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <string>
#include <vector>

#include "app/file_replace.h"  // write_file_replacing, the run marker's writer
#include "core/winstr.h"
#include "doctest.h"
#include "game_files.h"
#include "json.hpp"
#include "launch.h"
#include "quiet.h"
#include "report.h"
#include "run_limits.h"
#include "run_state.h"
#include "waits.h"

namespace fs = std::filesystem;
namespace gf = ch_host::game_files;
namespace rs = ch_host::run_state;

namespace {

// The game's user folder on this machine, from its one owner.
const fs::path kGameUserFolder = fs::u8path(ch_machine::game_documents_dir());
// The stats file a kept run copied (the plan's row R1).
const char* kKeptStats =
    "C:/Users/Patrick/Downloads/Hydra/hydra-data/ch-mcp-runs/2026-11-28/psb2-ls2/"
    "scorestats-Hail_The_Sun_-_Discography_2025-20261128-111502.json";
// A harmless classic Windows program with a top-level window.
const char* kHarmlessProgram = "C:/Windows/System32/charmap.exe";

std::string read_file(const fs::path& p) {
    std::ifstream f(hydra::os_path(p), std::ios::binary);
    return std::string(std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>());
}

void write_file(const fs::path& p, const std::string& bytes) {
    std::ofstream f(hydra::os_path(p), std::ios::binary | std::ios::trunc);
    f.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
}

// A new empty folder of the test's own, deleted when it goes.
struct ScratchFolder {
    fs::path path;
    explicit ScratchFolder(const std::string& name) {
        wchar_t tmp[MAX_PATH];
        GetTempPathW(MAX_PATH, tmp);
        path = fs::path(tmp) / ("ch_host_test_" + name + "_" + std::to_string(GetCurrentProcessId()));
        fs::remove_all(hydra::os_path(path));
        fs::create_directories(hydra::os_path(path));
    }
    ~ScratchFolder() {
        std::error_code ec;
        fs::remove_all(hydra::os_path(path), ec);
    }
};

// Every file under `root`, by its path relative to root, with its bytes.
std::map<std::string, std::string> every_file(const fs::path& root) {
    std::map<std::string, std::string> files;
    for (const auto& entry : fs::recursive_directory_iterator(hydra::os_path(root)))
        if (entry.is_regular_file())
            files[fs::relative(entry.path(), hydra::os_path(root)).u8string()] = read_file(entry.path());
    return files;
}

std::vector<std::string> lines_of(const std::string& bytes) {
    std::vector<std::string> lines;
    std::string line;
    for (char c : bytes) {
        line += c;
        if (c == '\n') {
            lines.push_back(line);
            line.clear();
        }
    }
    if (!line.empty()) lines.push_back(line);
    return lines;
}

// A scratch key under HKCU, deleted when it goes. Its value "binding" stands
// in the place of a Rewired binding.
struct ScratchKey {
    std::wstring subkey;
    std::string reg_name;  // as reg.exe names it
    ScratchKey() {
        subkey = L"Software\\HydraChHostTest-" + std::to_wstring(GetCurrentProcessId());
        reg_name = "HKCU\\Software\\HydraChHostTest-" + std::to_string(GetCurrentProcessId());
        RegDeleteTreeW(HKEY_CURRENT_USER, subkey.c_str());
        set(L"first");
    }
    ~ScratchKey() { RegDeleteTreeW(HKEY_CURRENT_USER, subkey.c_str()); }
    void set(const std::wstring& value) const {
        HKEY key = nullptr;
        REQUIRE(RegCreateKeyExW(HKEY_CURRENT_USER, subkey.c_str(), 0, nullptr, 0, KEY_SET_VALUE, nullptr, &key,
                                nullptr) == ERROR_SUCCESS);
        RegSetValueExW(key, L"binding", 0, REG_SZ, reinterpret_cast<const BYTE*>(value.c_str()),
                       static_cast<DWORD>((value.size() + 1) * sizeof(wchar_t)));
        RegCloseKey(key);
    }
    std::wstring get() const {
        wchar_t buf[256] = {};
        DWORD size = sizeof buf;
        RegGetValueW(HKEY_CURRENT_USER, subkey.c_str(), L"binding", RRF_RT_REG_SZ, nullptr, buf, &size);
        return buf;
    }
};

long long limit_value(const char* name) {
    return ch_machine::RunLimits::load(ch_host::run_limits_path()).whole(name);
}

}  // namespace

TEST_CASE("the write list: a run's start and stop change only settings.ini's two named lines (S1, S4)") {
    REQUIRE(fs::is_regular_file(hydra::os_path(kGameUserFolder / gf::kSettings)));
    ScratchFolder copy("user_folder");
    ScratchFolder backups("backups");
    fs::copy(hydra::os_path(kGameUserFolder), hydra::os_path(copy.path), fs::copy_options::recursive);
    const std::map<std::string, std::string> before = every_file(copy.path);
    const fs::path settings = copy.path / gf::kSettings;

    // A multiplier the copy does not already hold, so the line really moves.
    const std::string held = gf::get_game_setting(settings.u8string(), gf::kFrameMultiplier);
    const long long multiplier = held == "2" ? 3 : 2;

    ScratchKey key;
    SUBCASE("a plain start") {
        const std::string backup = gf::backup(backups.path.u8string(), key.reg_name);
        gf::set_run_settings(copy.path.u8string(), std::nullopt);
        gf::restore_registry(backup);
        CHECK(gf::get_game_setting(settings.u8string(), gf::kPauseOnFocusLost) == gf::kPauseOnFocusLostRunValue);
        CHECK(gf::get_game_setting(settings.u8string(), gf::kFrameMultiplier) == held);
    }
    SUBCASE("a start with frame_multiplier") {
        const std::string backup = gf::backup(backups.path.u8string(), key.reg_name);
        const std::vector<std::string> lines = gf::set_run_settings(copy.path.u8string(), multiplier);
        gf::restore_registry(backup);
        CHECK(gf::get_game_setting(settings.u8string(), gf::kFrameMultiplier) == std::to_string(multiplier));
        CHECK(lines.back().find("set from " + held + " to " + std::to_string(multiplier)) != std::string::npos);
    }
    SUBCASE("a start with song_speed") {
        // The human launch sets the speed in the game's memory, so its file
        // steps are a plain start's plus the frame-settings record, which goes
        // into the session folder, not the user folder.
        const std::string backup = gf::backup(backups.path.u8string(), key.reg_name);
        const gf::FrameSettings frames_before = gf::frame_settings(settings.u8string());
        gf::set_run_settings(copy.path.u8string(), std::nullopt);
        const std::string line = gf::record_frame_settings(backups.path.u8string(), settings.u8string(), frames_before);
        gf::restore_registry(backup);
        CHECK(gf::get_game_setting(settings.u8string(), gf::kFrameMultiplier) == held);
        const fs::path record_path = backups.path / gf::kFrameSettingsFile;
        REQUIRE_MESSAGE(fs::is_regular_file(hydra::os_path(record_path)), line);
        const nlohmann::json record = nlohmann::json::parse(read_file(record_path));
        const std::string multiplier_key = gf::kFrameMultiplier;
        CHECK(record.at(multiplier_key + "_before") == held);
        CHECK(record.at(multiplier_key + "_after") == held);
        const std::optional<std::string> framerate = gf::get_video_setting(settings.u8string(), gf::kFramerate);
        CHECK(record.at(gf::kFramerate) == (framerate ? nlohmann::json(*framerate) : nlohmann::json()));
    }

    const std::map<std::string, std::string> after = every_file(copy.path);
    REQUIRE(after.size() == before.size());
    for (const auto& [name, bytes] : before) {
        REQUIRE(after.count(name) == 1);
        if (name == gf::kSettings) continue;
        CHECK_MESSAGE(after.at(name) == bytes, name);
    }
    const std::vector<std::string> old_lines = lines_of(before.at(gf::kSettings));
    const std::vector<std::string> new_lines = lines_of(after.at(gf::kSettings));
    REQUIRE(old_lines.size() == new_lines.size());
    for (size_t i = 0; i < old_lines.size(); ++i) {
        if (old_lines[i] == new_lines[i]) continue;
        const std::string name = old_lines[i].substr(0, old_lines[i].find('='));
        const bool named = name.rfind(gf::kPauseOnFocusLost, 0) == 0 || name.rfind(gf::kFrameMultiplier, 0) == 0;
        CHECK_MESSAGE(named, "settings.ini line " << i + 1 << " changed: " << old_lines[i]);
    }
}

TEST_CASE("set_song_title: every title line in the song section changes and no other byte does") {
    ScratchFolder song("song_title");
    const fs::path ini = song.path / gf::kSongIni;
    auto mark = [](const std::string& title) { return "Marked - " + title; };
    SUBCASE("two title lines, other sections left alone") {
        const std::string head = "[song]\r\nname = One\r\nartist = A\r\n";
        const std::string tail = "[other]\r\nname = Not this\r\n";
        write_file(ini, head + "name=Two\r\n" + tail);
        gf::set_song_title(song.path.u8string(), mark);
        CHECK(read_file(ini) == "[song]\r\nname = Marked - One\r\nartist = A\r\nname=Marked - Two\r\n" + tail);
    }
    SUBCASE("no title line: one goes under the [song] header, with the file's line ending") {
        write_file(ini, "[song]\nartist = A\n");
        gf::set_song_title(song.path.u8string(), mark);
        CHECK(read_file(ini) == "[song]\nname = Marked - \nartist = A\n");
    }
    SUBCASE("no song section") {
        write_file(ini, "[other]\nname = X\n");
        CHECK_THROWS_AS(gf::set_song_title(song.path.u8string(), mark), gf::SettingNotFound);
        CHECK(read_file(ini) == "[other]\nname = X\n");
    }
}

TEST_CASE("the registry: the restore says unchanged, restored, or names rewired.reg (S3)") {
    ScratchFolder backups("registry");
    ScratchKey key;
    const std::string backup = gf::backup(backups.path.u8string(), key.reg_name);
    REQUIRE(fs::is_regular_file(hydra::os_path(fs::u8path(backup) / gf::kRegistryBackup)));

    SUBCASE("nothing moved") {
        const std::vector<std::string> lines = gf::restore_registry(backup);
        REQUIRE(lines.size() == 1);
        CHECK(lines[0] == std::string(gf::kRegistryLineName) + ": unchanged");
    }
    SUBCASE("a value changed") {
        key.set(L"changed by the run");
        const std::vector<std::string> lines = gf::restore_registry(backup);
        REQUIRE(lines.size() == 1);
        CHECK(lines[0] == std::string(gf::kRegistryLineName) + ": restored");
        CHECK(key.get() == L"first");
    }
    SUBCASE("the key still differs after the import") {
        key.set(L"changed by the run");
        // Every call is real reg.exe; after the import, one more real call
        // changes the key again, as a game still writing it would.
        const gf::RegRunner rewrites_after_import = [&](const std::vector<std::string>& args) {
            gf::run_reg(args);
            if (args.at(0) == "import")
                gf::run_reg({"add", key.reg_name, "/v", "binding", "/d", "written again", "/f"});
        };
        try {
            gf::restore_registry(backup, rewrites_after_import);
            FAIL("the restore did not refuse");
        } catch (const gf::RestoreError& e) {
            CHECK(e.name == gf::kRegistryBackup);
            CHECK(std::string(e.what()).find("still differs") != std::string::npos);
        }
    }
    SUBCASE("a reg.exe call passes its cap") {
        // A real program that runs far longer than the cap it runs under:
        // FOREGROUND_POLL_S (0.1 s) stands in for REG_CAP_S, whose 30 s is too
        // long to wait in a test. run_program ends the program at the cap and
        // says so, and the restore names rewired.reg.
        const gf::RegRunner too_slow = [](const std::vector<std::string>&) {
            gf::run_program("C:/Windows/System32/PING.EXE", {"-n", "30", "127.0.0.1"}, "FOREGROUND_POLL_S");
        };
        try {
            gf::restore_registry(backup, too_slow);
            FAIL("the restore did not refuse");
        } catch (const gf::RestoreError& e) {
            CHECK(e.name == gf::kRegistryBackup);
            CHECK(std::string(e.what()).find("FOREGROUND_POLL_S") != std::string::npos);
        }
    }
    SUBCASE("a reg.exe call fails") {
        key.set(L"changed by the run");
        // A backup export reg.exe cannot import.
        write_file(fs::u8path(backup) / gf::kRegistryBackup, "not a registry file\r\n");
        try {
            gf::restore_registry(backup);
            FAIL("the restore did not refuse");
        } catch (const gf::RestoreError& e) {
            CHECK(e.name == gf::kRegistryBackup);
            CHECK(std::string(e.what()).find("reg.exe") != std::string::npos);
        }
    }
}

TEST_CASE("the refusals: a bad frame_multiplier is refused and the file is only read (S4)") {
    ScratchFolder copy("refusal");
    const fs::path settings = copy.path / gf::kSettings;
    fs::copy_file(hydra::os_path(kGameUserFolder / gf::kSettings), hydra::os_path(settings));
    const std::string bytes = read_file(settings);

    const long long low = limit_value("FRAME_MULTIPLIER_MIN");
    const long long high = limit_value("FRAME_MULTIPLIER_MAX");
    CHECK(gf::frame_multiplier_refusal(settings.u8string(), low - 1).has_value());
    CHECK(gf::frame_multiplier_refusal(settings.u8string(), high + 1).has_value());
    // The copy's own vsync line decides an in-range value.
    const std::optional<std::string> vsync = gf::get_video_setting(settings.u8string(), gf::kVsync);
    const bool vsync_off = vsync.has_value() && *vsync == gf::kVsyncOff;
    CHECK(gf::frame_multiplier_refusal(settings.u8string(), low).has_value() == !vsync_off);
    CHECK(read_file(settings) == bytes);
}

// S6 asks only for the minimized start: whether the window comes to the front
// is not checked, as the user ruled on 2026-11-28 (clone-hero-mcp.md, S6).
TEST_CASE("the launch: a started program's window is minimized (S6)") {
    ch_host::Started started = ch_host::start_minimized({kHarmlessProgram});
    REQUIRE(started.pid != 0);
    HWND window = nullptr;
    const ch_host::Cap poll = ch_host::cap("LAUNCH_POLL_S");
    const ch_host::WaitResult waited = ch_host::wait_capped(
        ch_host::cap("LAUNCH_ATTACH_CAP_S"),
        [&] { return (window = static_cast<HWND>(ch_host::main_window(started.pid))) != nullptr; }, nullptr,
        &poll);
    const bool minimized = window != nullptr && IsIconic(window) != 0;
    TerminateProcess(static_cast<HANDLE>(started.process), 0);
    REQUIRE_MESSAGE(!waited.capped(), waited.cap_line());
    CHECK(minimized);
}

TEST_CASE("ch_stats prints each field of a kept stats file as read") {
    const std::string text = gf::stats_text(kKeptStats);
    std::string bytes = read_file(fs::u8path(kKeptStats));
    if (bytes.rfind("\xef\xbb\xbf", 0) == 0) bytes.erase(0, 3);
    const nlohmann::ordered_json stats = nlohmann::ordered_json::parse(bytes);
    const std::vector<std::string> lines = lines_of(text);
    REQUIRE(!lines.empty());
    auto has_line = [&](const std::string& want) {
        for (const std::string& line : lines) {
            std::string l = line;
            if (!l.empty() && l.back() == '\n') l.pop_back();
            if (l == want) return true;
        }
        return false;
    };
    // A text, whole number, true/false or null is printed exactly as the file
    // holds it. A float, list or object is printed in json.dumps' form, which
    // the case below pins; here its text must read back as the file's value.
    auto prints_field = [&](const std::string& prefix, const nlohmann::ordered_json& value) {
        if (value.is_string()) return has_line(prefix + value.get<std::string>());
        if (!value.is_number_float() && !value.is_array() && !value.is_object())
            return has_line(prefix + value.dump());
        for (const std::string& line : lines) {
            std::string l = line;
            if (!l.empty() && l.back() == '\n') l.pop_back();
            if (l.rfind(prefix, 0) != 0) continue;
            const auto read_back = nlohmann::ordered_json::parse(l.substr(prefix.size()), nullptr, false);
            if (!read_back.is_discarded() && read_back == value) return true;
        }
        return false;
    };
    for (const auto& [key, value] : stats.items()) {
        if (key == "players") continue;
        CHECK_MESSAGE(prints_field(key + ": ", value), key);
    }
    REQUIRE(stats.contains("players"));
    for (size_t i = 0; i < stats["players"].size(); ++i) {
        CHECK(has_line("players[" + std::to_string(i) + "]:"));
        for (const auto& [key, value] : stats["players"][i].items())
            CHECK_MESSAGE(prints_field("  " + key + ": ", value), key);
    }
}

TEST_CASE("ch_stats prints a list or an object as Python's json.dumps did: a space after each comma and colon") {
    // The kept real file with one player's modifiers made two and one nested
    // object added, since the kept files hold no list of two.
    nlohmann::ordered_json stats = nlohmann::ordered_json::parse(read_file(fs::u8path(kKeptStats)));
    stats["players"][0]["modifiers"] = nlohmann::ordered_json::array({"DoubleKick", "NoFail"});
    stats["players"][0]["nested"] = nlohmann::ordered_json::parse(R"({"a": 1, "b": [1, 2]})");
    ScratchFolder copy("stats_text");
    const fs::path path = copy.path / "scorestats.json";
    write_file(path, stats.dump(2));
    const std::vector<std::string> lines = lines_of(gf::stats_text(path.u8string()));
    auto has_line = [&](const std::string& want) {
        for (std::string line : lines) {
            if (!line.empty() && line.back() == '\n') line.pop_back();
            if (line == want) return true;
        }
        return false;
    };
    CHECK(has_line("  modifiers: [\"DoubleKick\", \"NoFail\"]"));
    CHECK(has_line("  nested: {\"a\": 1, \"b\": [1, 2]}"));
}

namespace {

// What a refused start must leave as it was: the temp folder's session
// folders and marker, and the processes named like the game.
struct StartTraces {
    std::vector<std::string> sessions;
    bool marker = false;
    int games = 0;
};

StartTraces start_traces() {
    StartTraces t;
    wchar_t tmp[MAX_PATH];
    GetTempPathW(MAX_PATH, tmp);
    for (const auto& entry : fs::directory_iterator(hydra::os_path(fs::path(tmp)))) {
        const std::string name = entry.path().filename().u8string();
        if (name.rfind(rs::kSessionPrefix, 0) == 0) t.sessions.push_back(name);
        if (name == rs::kOpenRunMarker) t.marker = true;
    }
    for (const ch_machine::Proc& p : ch_machine::list_processes())
        if (p.name == rs::kProcessName) ++t.games;
    return t;
}

void check_untouched(const StartTraces& before) {
    const StartTraces after = start_traces();
    CHECK(after.sessions == before.sessions);
    CHECK(after.marker == before.marker);
    CHECK(after.games == before.games);
}

// A corpus song with a song.ini, under testdata/input.
const fs::path kCorpusSong = fs::u8path(CH_RUNS_DIR) / ".." / "input" / "test_pitch_dark_ratio";

// That song's song.ini says pro_drums = True, so a request on it needs the pro drums player, at the
// default player's difficulty, or start_refusal refuses it for the player instead of for its speed.
std::string pro_drums_player() {
    const std::string default_player = rs::kDefaultPlayer;
    return rs::kProDrumsInstrument + default_player.substr(default_player.find(','));
}

}  // namespace

TEST_CASE("the refusals: a song_speed outside hydra_replay limits' range is refused before anything runs (S5)") {
    const std::string song = fs::absolute(hydra::os_path(kCorpusSong)).u8string();
    const gf::SongLimits limits = gf::song_limits(song);
    const StartTraces before = start_traces();
    for (const long long speed : {limits.min_speed_percent - 1, limits.max_speed_percent + 1}) {
        rs::StartRequest request;
        request.song_folder = song;
        request.human = true;
        request.player = pro_drums_player();
        request.song_speed = speed;
        std::optional<gf::SongLimits> read;
        const std::optional<std::string> refusal = rs::start_refusal(request, kGameUserFolder.u8string(), &read);
        REQUIRE(refusal.has_value());
        CHECK(refusal->find("song_speed " + std::to_string(speed)) != std::string::npos);
    }
    // The game's normal speed on the same song passes this check.
    rs::StartRequest request;
    request.song_folder = song;
    request.human = true;
    request.player = pro_drums_player();
    request.song_speed = limits.normal_speed_percent;
    std::optional<gf::SongLimits> read;
    CHECK_FALSE(rs::start_refusal(request, kGameUserFolder.u8string(), &read).has_value());
    check_untouched(before);
}

TEST_CASE("the refusals: a bad frame_multiplier is refused by ch_start's check before anything runs (S4)") {
    ScratchFolder copy("start_refusal");
    fs::copy_file(hydra::os_path(kGameUserFolder / gf::kSettings), hydra::os_path(copy.path / gf::kSettings));
    const std::string bytes = read_file(copy.path / gf::kSettings);
    const StartTraces before = start_traces();
    rs::StartRequest request;
    request.frame_multiplier = limit_value("FRAME_MULTIPLIER_MAX") + 1;
    std::optional<gf::SongLimits> read;
    const std::optional<std::string> refusal = rs::start_refusal(request, copy.path.u8string(), &read);
    REQUIRE(refusal.has_value());
    CHECK(refusal->find("frame_multiplier") != std::string::npos);
    CHECK(read_file(copy.path / gf::kSettings) == bytes);
    check_untouched(before);
}

TEST_CASE("the refusals: a machine that is not quiet is refused before anything runs (S2)") {
    // A real process with a compiler's name: ping.exe copied as the first of
    // quiet_compiler_names, so the quiet check sees a compiler running.
    const std::vector<std::string> compilers =
        ch_machine::RunLimits::load(ch_host::run_limits_path()).names("quiet_compiler_names");
    REQUIRE(!compilers.empty());
    ScratchFolder folder("not_quiet");
    const fs::path fake = folder.path / (compilers.front() + ".exe");
    fs::copy_file(hydra::os_path(std::string("C:/Windows/System32/PING.EXE")), hydra::os_path(fake));
    ch_host::Started busy = ch_host::start_minimized({fake.u8string(), "-n", "60", "127.0.0.1"});
    REQUIRE(busy.pid != 0);
    const StartTraces before = start_traces();
    const std::optional<std::string> refusal = rs::quiet_refusal(nullptr);
    TerminateProcess(static_cast<HANDLE>(busy.process), 0);
    gf::wait_for_exit(busy.process, ch_host::cap("EXIT_CHECK_S"));
    REQUIRE(refusal.has_value());
    check_untouched(before);
}

TEST_CASE("cap_for_end adds each named margin of the real run_limits.json to the song end, in seconds") {
    const ch_machine::RunLimits limits = ch_machine::RunLimits::load(CH_RUN_LIMITS_JSON);
    // A song end of 200 s and a half, so a cap that drops the fraction or the
    // ms-to-s step differs.
    const double end_ms = 200500.0;
    const double end_s = end_ms / 1000.0;
    // With no margin named, the run's own margin: every existing caller's cap.
    CHECK(rs::cap_for_end(end_ms, CH_RUN_LIMITS_JSON) == end_s + limits.seconds("RUN_CAP_EXTRA_S"));
    CHECK(rs::cap_for_end(end_ms, CH_RUN_LIMITS_JSON, {"RUN_CAP_EXTRA_S"}) ==
          rs::cap_for_end(end_ms, CH_RUN_LIMITS_JSON));
    // One named margin replaces the run's margin; two add in turn.
    CHECK(rs::cap_for_end(end_ms, CH_RUN_LIMITS_JSON, {"TRACE_CAP_MARGIN_S"}) ==
          end_s + limits.seconds("TRACE_CAP_MARGIN_S"));
    const double one = rs::cap_for_end(end_ms, CH_RUN_LIMITS_JSON, {"TRACE_CAP_MARGIN_S"});
    const double two = rs::cap_for_end(end_ms, CH_RUN_LIMITS_JSON, {"TRACE_CAP_MARGIN_S", "WALL_CAP_PAUSE_S"});
    CHECK(two - one == doctest::Approx(limits.seconds("WALL_CAP_PAUSE_S")));
    // With no song end, the margins do not apply: RUN_CAP_S is the cap.
    CHECK(rs::cap_for_end(std::nullopt, CH_RUN_LIMITS_JSON, {"TRACE_CAP_MARGIN_S"}) == limits.seconds("RUN_CAP_S"));
    // A margin the file does not hold is refused, not read as 0.
    CHECK_THROWS_AS(rs::cap_for_end(end_ms, CH_RUN_LIMITS_JSON, {"NO_SUCH_MARGIN_S"}), std::runtime_error);
}

TEST_CASE("the run marker's write: a file already there is kept whole, and a missing one is written whole") {
    // write_marker writes through write_file_replacing with IfPresent::Keep,
    // so a marker another worker left is never replaced. Fails if Keep
    // replaces the old file, leaves its temp behind, or gives no reason.
    using hydra::app::IfPresent;
    using hydra::app::LineEnds;
    const ScratchFolder dir("marker_write");
    const fs::path marker = dir.path / "open_run.json";
    const std::string first = R"({"pid":1,"folder":"first"})";
    const std::string second = R"({"pid":2,"folder":"second"})";

    std::string why;
    REQUIRE(hydra::app::write_file_replacing(marker, first, LineEnds::AsGiven, IfPresent::Keep, &why));
    CHECK(read_file(marker) == first);
    CHECK_FALSE(fs::exists(hydra::os_path(hydra::app::replacing_temp_path(marker))));

    CHECK_FALSE(hydra::app::write_file_replacing(marker, second, LineEnds::AsGiven, IfPresent::Keep, &why));
    CHECK(read_file(marker) == first);
    CHECK_FALSE(fs::exists(hydra::os_path(hydra::app::replacing_temp_path(marker))));
    CHECK(why.find(marker.u8string()) != std::string::npos);

    // Replace, the settings' and report pages' mode, swaps the new bytes in.
    REQUIRE(hydra::app::write_file_replacing(marker, second, LineEnds::AsGiven, IfPresent::Replace));
    CHECK(read_file(marker) == second);
}
