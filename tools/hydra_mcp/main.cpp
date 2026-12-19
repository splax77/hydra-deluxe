// hydra_mcp: the MCP server that lets Claude drive Hydra's GUI one command at
// a time. Claude Code starts it and calls its tools. It launches a dev build
// of hydra_uitest.exe (headless) or Hydra.exe (the real window), connects to
// its live channel, sends each tool call as one command line and returns the
// reply's text as Hydra wrote it.
//
// docs/adr/0030-hydra-owns-every-live-command-rule.md says who owns what. This
// program is "the helper" in its owner table: transport only. Every command
// rule (what a line means, which numbers it takes, the wording of a reply,
// the filters, the timeout in force and where Hydra logs) is Hydra's C++ live
// channel's; tests/ui/live_protocol.h holds the line shapes.
//
// A session runs the exes in this program's own folder and records the
// checkout two folders up. --checkout <folder> names that checkout instead,
// and its build-cpp/Release is then the exe folder: tools/hydra_mcp.cmd runs a
// copy of this exe from the temp folder, so a build can replace the built one
// while a session runs. hydra_start can also name a worktree of the same
// repo; then it runs that worktree's build-cpp/Release and records that
// worktree's commit and cleanliness.
//
// --realapp-record <repo> <commands> <shots> writes one real-app record, the
// one a window session that ran that many commands and took that many
// screenshots writes when it stops (write_realapp_record), prints the commit
// it names and exits. It starts no server.
//
// --snapshot <library folder> <dest folder> takes the snapshot a window
// session takes (snapshot_library), prints the arguments that session would
// give Hydra.exe for it and exits. It starts no server and no Hydra.
//
// hydra_build_pass has nothing to do with the GUI. It lives here because a
// hook refuses that one tool to agents by its name. tools/build_slot.ps1 owns
// every pass rule; the tool only asks that script, and adds this session's id.
//
// hydra_audio_level sends Hydra no command. It asks Windows for the sound the
// process this helper started sends to the speakers, so it can say whether
// that sound reached Windows; "The audio level" below says how.

#include <atomic>
#include <charconv>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <functional>
#include <memory>
#include <mutex>
#include <tuple>
#include <optional>
#include <sstream>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

#include "core/winstr.h"
#include "json.hpp"
#include "mcp_server.h"
#include "sqlite3.h"
#include "store/side_files.h"
#include "win_process.h"

// The Windows audio calls of "The audio level". win_process.h has already
// brought in windows.h.
#include <mmdeviceapi.h>
#include <audioclient.h>
#include <audioclientactivationparams.h>
#include <wrl/client.h>

namespace fs = std::filesystem;
using nlohmann::json;
using hydra_mcp::narrow;
using hydra_mcp::path_utf8;
using hydra_mcp::utf8_path;
using hydra_mcp::widen;

namespace {

// The helper's own transport numbers (ADR 0030 gives it the caps).
constexpr double kReplyMarginS = 15.0;    // how much longer than the timeout in force to wait for a reply
constexpr double kHelloTimeoutS = 60.0;   // how long hydra_start waits for the hello line
constexpr std::size_t kReplyCapChars = 12'000;  // the longest reply Claude is handed
// How many log lines a crash report quotes, and how often the helper retries
// opening the pipe while the launched exe is still making it (bounded by
// kHelloTimeoutS).
constexpr std::size_t kLogTailLines = 20;
constexpr DWORD kConnectRetryMs = 50;
// The longest one git call for the record may take. A record that cannot be
// written in time is reported as not written; the stop still finishes.
constexpr DWORD kGitTimeoutMs = 60'000;
// The build-slot script answers at once on an idle machine. This cap only
// keeps a stuck one from holding the tool call on a machine busy with builds.
constexpr DWORD kBuildPassTimeoutMs = 30'000;

constexpr const wchar_t* kDefaultLibraryDir = L"C:\\Program Files\\Hydra";
constexpr const char* kLibraryDirEnv = "HYDRA_LIBRARY_DIR";
constexpr const char* kSessionEnv = "CLAUDE_CODE_SESSION_ID";

const fs::path kExeSubdir = fs::path("build-cpp") / "Release";
constexpr const wchar_t* kHeadlessExe = L"hydra_uitest.exe";
constexpr const wchar_t* kWindowExe = L"Hydra.exe";
// The file the helper asks Hydra.exe to log to (--uitest-log), in its own
// scratch folder. hydra_uitest logs to stdout, which the helper captures.
constexpr const wchar_t* kWindowLog = L"window.log";
// The folder in the Windows temp folder that holds the helper's scratch
// folders. The cleanup sweep walks it ($ScratchRoot in cleanup_sweep.ps1), and
// it stays inside the temp folder because Hydra refuses a seed outside it
// (is_under_temp in tests/temp_util.h).
constexpr const wchar_t* kScratchSubfolder = L"claude";

// What a snapshot copies, in order, and the Hydra.exe flag that names each
// copy (window_seed_args). Only the first, hydra.db, must exist; a machine
// with no Stage Tour library still starts. The names are the files Hydra
// keeps beside its exe (app::database_file_name and app::settings_file_name
// for the libraries, the ImGui layout file for hydra_ui.ini), and the flags
// are Hydra's seed flags (uitest::kSeedFlags in tests/ui/uitest_harness.h)
// and --ui-ini (src/ui/main.cpp); this helper links neither, so it names them
// here. A database is copied by copy_database; its -wal and -shm files are not
// on the list, because that copy already holds what they hold.
struct SnapshotFile {
    const char* name;
    const wchar_t* flag;
    bool database;
};
const SnapshotFile kSnapshotFiles[] = {
    {"hydra.db", L"--db", true},
    {"hydra_settings.ini", L"--ini", false},
    {"hydra_ui.ini", L"--ui-ini", false},
    {"hydra_stagetour.db", L"--stagetour-db", true},
    {"hydra_stagetour_settings.ini", L"--stagetour-ini", false},
};
constexpr const char* kNoSession = "no session; call hydra_start";

// The file in the repo's git common dir that a window session's record goes
// to, one JSON line per session. The hooks' review_rules.py reads it
// (realapp_checked), so its name and field names are a contract.
constexpr const char* kRealappFile = "realapp.jsonl";
// How a successful screenshot reply starts. Its owner is the screenshot verb
// in tests/ui/uitest_commands.cpp; the record only counts such replies.
constexpr std::string_view kShotReply = "screenshot: ";

constexpr const char* kCapHint = "contains= narrows hydra_text and hydra_dump";

// ---------------------------------------------------------------------------
// Small text helpers.

std::string fmt_g(double v) {
    char buf[64];
    std::snprintf(buf, sizeof(buf), "%g", v);
    return buf;
}

// The shortest text that reads back as the same number.
std::string shortest(double v) {
    char buf[64];
    const auto r = std::to_chars(buf, buf + sizeof(buf), v);
    return std::string(buf, r.ptr);
}

std::string with_commas(unsigned long long v) {
    std::string digits = std::to_string(v);
    std::string out;
    for (std::size_t i = 0; i < digits.size(); ++i) {
        if (i > 0 && (digits.size() - i) % 3 == 0) out += ',';
        out += digits[i];
    }
    return out;
}

std::string describe_exit(DWORD code) {
    if (code > 0x7FFFFFFFu) {
        char buf[32];
        std::snprintf(buf, sizeof(buf), " (0x%08lX)", static_cast<unsigned long>(code));
        return std::to_string(code) + buf;
    }
    return std::to_string(code);
}

// `text` cut into lines at its line breaks and nothing else, a last empty
// piece dropped. The pipe frames commands and replies by line break.
std::vector<std::string> split_lines(std::string_view text) {
    std::vector<std::string> lines;
    std::string cur;
    for (std::size_t i = 0; i < text.size(); ++i) {
        const char c = text[i];
        if (c == '\r' || c == '\n') {
            lines.push_back(cur);
            cur.clear();
            if (c == '\r' && i + 1 < text.size() && text[i + 1] == '\n') ++i;
        } else {
            cur += c;
        }
    }
    lines.push_back(cur);
    if (lines.back().empty()) lines.pop_back();
    return lines;
}

std::string join(const std::vector<std::string>& lines) {
    std::string out;
    for (std::size_t i = 0; i < lines.size(); ++i) {
        if (i) out += '\n';
        out += lines[i];
    }
    return out;
}

std::string rstrip_newlines(std::string s) {
    while (!s.empty() && s.back() == '\n') s.pop_back();
    return s;
}

// `text` cut to at most kReplyCapChars characters at a line boundary, with a
// last line saying how many lines were dropped and how to ask for the rest.
std::string cap_reply(const std::string& text) {
    const std::size_t cap = kReplyCapChars;
    if (hydra_mcp::code_points(text) <= cap) return text;
    const std::vector<std::string> lines = split_lines(text);
    const std::size_t total = lines.size();
    const auto note = [&](std::size_t dropped) {
        return "[cut at " + with_commas(cap) + " characters: " + std::to_string(dropped) + " of " +
               std::to_string(total) + " lines dropped; " + kCapHint + "]";
    };
    const std::size_t note_len = hydra_mcp::code_points(note(total));
    const std::size_t room = cap > note_len + 1 ? cap - note_len - 1 : 0;
    std::vector<std::string> kept;
    std::size_t size = 0;
    for (const std::string& line : lines) {
        const std::size_t len = hydra_mcp::code_points(line);
        if (size + len + 1 > room) break;
        kept.push_back(line);
        size += len + 1;
    }
    if (kept.empty())
        // One line longer than the cap: keep its start and count it dropped.
        return hydra_mcp::first_code_points(lines[0], room) + "\n" + note(total);
    return join(kept) + "\n" + note(total - kept.size());
}

std::string json_text(const json& v) { return v.is_string() ? v.get<std::string>() : v.dump(); }

// The local time with its UTC offset, to the second.
std::string now_stamp() {
    const std::time_t t = std::time(nullptr);
    std::tm tm{};
    localtime_s(&tm, &t);
    char buf[64];
    std::strftime(buf, sizeof(buf), "%Y-%m-%dT%H:%M:%S%z", &tm);
    std::string s = buf;
    if (s.size() >= 5) s.insert(s.size() - 2, ":");
    return s;
}

std::string local_time(const FILETIME* ft) {
    SYSTEMTIME st{};
    if (ft) {
        SYSTEMTIME utc{};
        FileTimeToSystemTime(ft, &utc);
        SystemTimeToTzSpecificLocalTime(nullptr, &utc, &st);
    } else {
        GetLocalTime(&st);
    }
    char buf[64];
    std::snprintf(buf, sizeof(buf), "%04u-%02u-%02u %02u:%02u:%02u", unsigned{st.wYear},
                  unsigned{st.wMonth}, unsigned{st.wDay}, unsigned{st.wHour}, unsigned{st.wMinute},
                  unsigned{st.wSecond});
    return buf;
}

std::optional<std::string> env(const char* name) {
    const std::wstring wname = widen(name);
    const DWORD n = GetEnvironmentVariableW(wname.c_str(), nullptr, 0);
    if (n == 0) return std::nullopt;
    std::wstring v(n, L'\0');
    const DWORD got = GetEnvironmentVariableW(wname.c_str(), v.data(), n);
    v.resize(got);
    return narrow(v);
}

std::string trim(std::string s) {
    const auto ws = [](char c) { return c == ' ' || c == '\t' || c == '\r' || c == '\n'; };
    while (!s.empty() && ws(s.back())) s.pop_back();
    std::size_t i = 0;
    while (i < s.size() && ws(s[i])) ++i;
    return s.substr(i);
}

fs::path own_folder() {
    std::wstring buf(MAX_PATH, L'\0');
    while (true) {
        const DWORD n = GetModuleFileNameW(nullptr, buf.data(), static_cast<DWORD>(buf.size()));
        if (n < buf.size()) {
            buf.resize(n);
            break;
        }
        buf.resize(buf.size() * 2);
    }
    return fs::path(buf).parent_path();
}

fs::path temp_root() {
    wchar_t buf[MAX_PATH + 2];
    const DWORD n = GetTempPathW(MAX_PATH + 2, buf);
    return fs::path(std::wstring(buf, n)) / kScratchSubfolder;
}

// ---------------------------------------------------------------------------
// git, for the real-app record and the worktree check.

struct GitError {
    std::string message;
};

std::string git(const fs::path& repo, const std::vector<std::wstring>& args) {
    std::vector<std::wstring> argv{L"git", L"-C", repo.native()};
    argv.insert(argv.end(), args.begin(), args.end());
    // CreateProcessW is given argv[0] as the program, so name git by its path.
    wchar_t found[MAX_PATH];
    if (SearchPathW(nullptr, L"git", L".exe", MAX_PATH, found, nullptr) == 0)
        throw GitError{"git is not on this server's PATH"};
    argv[0] = found;
    std::string shown;
    for (const auto& a : args) shown += (shown.empty() ? "" : " ") + narrow(a);
    const hydra_mcp::Captured r = hydra_mcp::run_capture(argv, kGitTimeoutMs);
    if (!r.started) throw GitError{"git " + shown + " could not start: " + r.start_error};
    if (r.timed_out)
        throw GitError{"git " + shown + " did not finish within " +
                       std::to_string(kGitTimeoutMs / 1000) + " s"};
    if (r.exit_code != 0)
        throw GitError{"git " + shown + " failed: " + trim(r.err.empty() ? r.out : r.err)};
    return r.out;
}

// The git common dir as git spells it, the text a message shows.
std::string git_common_dir(const fs::path& repo) {
    return trim(git(repo, {L"rev-parse", L"--path-format=absolute", L"--git-common-dir"}));
}

// What writing one real-app record came to: the commit it names when it was
// written, and the line a reply shows either way.
struct RecordResult {
    std::optional<std::string> commit;
    std::string message;
};

// Append one real-app record for the tree `repo` to kRealappFile in its git
// common dir, so every worktree of the repo shares one file and git never
// tracks it. The record names the tree's HEAD, not the build: Hydra.exe
// carries no commit. tree is the id of HEAD's tree, so a reader can compare
// files without needing this commit. Which files count is the reader's rule,
// never this helper's. dirty is true when git status lists anything,
// untracked files included. started is when the session started; stopped is
// now. A window session's stop and --realapp-record both write through here.
RecordResult write_realapp_record(const fs::path& repo, long long commands, long long shots,
                                  const std::string& started) {
    try {
        const std::string common = git_common_dir(repo);
        const std::string commit = trim(git(repo, {L"rev-parse", L"HEAD"}));
        const std::string tree = trim(git(repo, {L"rev-parse", L"HEAD^{tree}"}));
        const bool dirty = !git(repo, {L"status", L"--porcelain"}).empty();
        nlohmann::ordered_json rec;
        rec["kind"] = "realapp";
        rec["commit"] = commit;
        rec["tree"] = tree;
        rec["dirty"] = dirty;
        rec["commands"] = commands;
        rec["shots"] = shots;
        rec["started"] = started;
        rec["stopped"] = now_stamp();
        const std::string path = hydra::join_folder(common, kRealappFile);
        std::ofstream f(hydra::os_path(path), std::ios::app | std::ios::binary);
        f << rec.dump() << "\n";
        f.close();
        if (!f) return {std::nullopt, "no real-app record written: could not write " + path};
        return {commit, "real-app record for commit " + commit + " added to " + path};
    } catch (const GitError& e) {
        return {std::nullopt, "no real-app record written: " + e.message};
    }
}

// ---------------------------------------------------------------------------
// The snapshot.

struct SnapshotRefused {
    std::string message;
};

// Copy the SQLite database src to the new file dest as one consistent
// moment, even while another process writes to it. Returns how it was
// copied, for the report. With a -wal file beside it, SQLite's online backup
// reads the database through a read-only connection and writes every
// committed row into dest, those still in the -wal too.
// src_shown is src as the messages show it.
std::string copy_database(const fs::path& src, const std::string& src_shown, const fs::path& dest) {
    // with_side_files lists the file first, then its log.
    const fs::path wal = utf8_path(hydra::store::with_side_files(src_shown)[1]);
    if (!fs::is_regular_file(hydra::os_path(wal))) {
        // No -wal: nothing has the database open, so a plain copy is whole.
        // The backup would be wrong here: a read-only open of a WAL database
        // with no -wal and -shm beside it creates them, which writes to the
        // library folder, and fails where that folder is not writable (the
        // "Read-Only Databases" section of https://www.sqlite.org/wal.html).
        if (!CopyFileW(hydra::win32_path(src.native()).c_str(), hydra::win32_path(dest.native()).c_str(),
                       FALSE))
            throw SnapshotRefused{"could not copy " + src_shown};
        return "copied as a plain file (no " + path_utf8(wal.filename()) + ", so nothing has it open)";
    }
    sqlite3* source = nullptr;
    sqlite3* target = nullptr;
    const auto fail = [&](sqlite3* db, const std::string& what) {
        std::string msg = what + ": " + (db ? sqlite3_errmsg(db) : "out of memory");
        if (target) sqlite3_close(target);
        if (source) sqlite3_close(source);
        throw SnapshotRefused{msg};
    };
    // SQLite takes a UTF-8 path and hands it to the wide Windows calls, so a
    // long one goes in win32_path's form.
    if (sqlite3_open_v2(narrow(hydra::win32_path(src.native())).c_str(), &source, SQLITE_OPEN_READONLY,
                        nullptr) != SQLITE_OK)
        fail(source, "SQLite could not open " + src_shown);
    if (sqlite3_open_v2(narrow(hydra::win32_path(dest.native())).c_str(), &target,
                        SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE, nullptr) != SQLITE_OK)
        fail(target, "SQLite could not create " + path_utf8(dest));
    sqlite3_backup* b = sqlite3_backup_init(target, "main", source, "main");
    if (!b) fail(target, "SQLite could not back up " + src_shown);
    sqlite3_backup_step(b, -1);
    if (sqlite3_backup_finish(b) != SQLITE_OK) fail(target, "SQLite could not back up " + src_shown);
    sqlite3_close(target);
    sqlite3_close(source);
    return "copied with SQLite's backup";
}

struct Snapshot {
    // Each file copied, with its kSnapshotFiles entry, in kSnapshotFiles' order.
    std::vector<std::pair<const SnapshotFile*, fs::path>> copied;
    std::string report;
};

// The arguments that point Hydra.exe at a snapshot's copies: each copied
// file's flag, then its path. Hydra copies each again into its own scratch
// folder (reset_app) and never opens these.
std::vector<std::wstring> window_seed_args(const Snapshot& snap) {
    std::vector<std::wstring> args;
    for (const auto& [file, path] : snap.copied) args.insert(args.end(), {file->flag, path.native()});
    return args;
}

// Copy the user's library files into dest. This is the only place that knows
// the library folder's path: library_dir if given, else HYDRA_LIBRARY_DIR,
// else the installed folder. It only reads that folder, and Hydra may have it
// open.
Snapshot snapshot_library(const std::optional<std::string>& library_dir, const fs::path& dest) {
    std::string shown;  // the folder as it was given, for the messages
    if (library_dir && !library_dir->empty()) shown = *library_dir;
    else if (auto e = env(kLibraryDirEnv); e && !e->empty()) shown = *e;
    else shown = narrow(kDefaultLibraryDir);
    const fs::path lib = utf8_path(shown);
    const std::string db = kSnapshotFiles[0].name;
    if (!fs::is_regular_file(hydra::os_path(lib / db)))
        throw SnapshotRefused{"no " + db + " in " + shown};
    std::error_code ec;
    fs::create_directories(hydra::os_path(dest), ec);
    Snapshot snap;
    std::vector<std::string> lines{"snapshot of " + shown + ", taken " + local_time(nullptr) + ":"};
    for (const SnapshotFile& file : kSnapshotFiles) {
        const char* name = file.name;
        const std::string src_shown = hydra::join_folder(shown, name);
        const fs::path src = lib / name;
        if (!fs::is_regular_file(hydra::os_path(src))) {
            lines.push_back(std::string("  ") + name + ": not present");
            continue;
        }
        std::string how;
        if (file.database) {
            how = copy_database(src, src_shown, dest / name);
        } else if (!CopyFileW(hydra::win32_path(src.native()).c_str(),
                              hydra::win32_path((dest / name).native()).c_str(), FALSE)) {
            throw SnapshotRefused{"could not copy " + src_shown};
        }
        WIN32_FILE_ATTRIBUTE_DATA a{};
        GetFileAttributesExW(hydra::win32_path(src.native()).c_str(), GetFileExInfoStandard, &a);
        // The size from the owner; the attribute read above is for the time only.
        unsigned long long bytes = 0;
        try {
            bytes = hydra::file_size_bytes(src_shown);
        } catch (const std::runtime_error&) {
            throw SnapshotRefused{"could not read the size of " + src_shown};
        }
        std::string line = std::string("  ") + name + ": " + with_commas(bytes) + " bytes, modified " +
                           local_time(&a.ftLastWriteTime);
        if (!how.empty()) line += ", " + how;
        lines.push_back(line);
        snap.copied.emplace_back(&file, dest / name);
    }
    snap.report = join(lines);
    return snap;
}

// ---------------------------------------------------------------------------
// The audio level: the loudest sample Windows receives from one process and
// its child processes over a given time, from 0 (silence) to 1 (full scale).
// It is a per-process loopback capture, so no other program's sound is in it,
// and when Windows will not give one the caller is told so: nothing here ever
// captures the whole speaker instead.
//
// Each call follows Microsoft's page for it, read as the MicrosoftDocs sdk-api
// source (github.com/MicrosoftDocs/sdk-api, sdk-api-src/content/<page>.md) on
// 2026-12-12:
//   ActivateAudioInterfaceAsync (mmdeviceapi/nf-mmdeviceapi-activateaudiointerfaceasync):
//     VIRTUAL_AUDIO_DEVICE_PROCESS_LOOPBACK is the device path "to activate the
//     audio interface for process loopback capture", with
//     AUDIOCLIENT_ACTIVATION_PARAMS as the activation parameters. Windows calls
//     the completion handler "from a worker thread in the COM Multi-threaded
//     Apartment (MTA)"; the page asks the handler to implement IAgileObject,
//     and says it must not be freed before that call, which ActivationDone's
//     reference count ensures.
//   AUDIOCLIENT_ACTIVATION_PARAMS, AUDIOCLIENT_ACTIVATION_TYPE,
//   AUDIOCLIENT_PROCESS_LOOPBACK_PARAMS and PROCESS_LOOPBACK_MODE
//   (audioclientactivationparams/ns-audioclientactivationparams-audioclient_activation_params,
//   ne-audioclientactivationparams-audioclient_activation_type,
//   ns-audioclientactivationparams-audioclient_process_loopback_params,
//   ne-audioclientactivationparams-process_loopback_mode):
//     PROCESS_LOOPBACK_MODE_INCLUDE_TARGET_PROCESS_TREE means "Render streams
//     from the specified process and its child processes are included". The
//     pages name Windows 10 Build 20348 as the earliest that has them; an older
//     Windows refuses, and the refusal is the reply.
//   IActivateAudioInterfaceAsyncOperation::GetActivateResult
//   (mmdeviceapi/nf-mmdeviceapi-iactivateaudiointerfaceasyncoperation-getactivateresult):
//     called after ActivateCompleted; the interface "may be NULL if
//     activateResult is not a success code".
//   IAudioClient::Initialize, SetEventHandle, GetService, Start and Stop, and
//   IAudioCaptureClient::GetNextPacketSize, GetBuffer and ReleaseBuffer
//   (audioclient/nf-audioclient-iaudioclient-initialize and the pages beside it).
// The capture format, the stream flags and the PROPVARIANT blob are those of
// Microsoft's Application Loopback sample, which the pages above link
// (github.com/microsoft/Windows-classic-samples,
// Samples/ApplicationLoopback/cpp/LoopbackCapture.cpp, ActivateAudioInterface
// and ActivateCompleted): 16-bit PCM, 2 channels, 44,100 frames a second,
// shared mode, LOOPBACK | EVENTCALLBACK | AUTOCONVERTPCM. Windows converts the
// process's sound to that format.
//
// What reads as silence: GetBuffer's flag AUDCLNT_BUFFERFLAGS_SILENT says
// "Treat all of the data in the packet as silence and ignore the actual data
// values" (audioclient/ne-audioclient-_audclnt_bufferflags), so such a packet
// adds nothing and its bytes are never read. A capture with no packet at all
// (GetNextPacketSize gives 0 until the time is up) adds nothing either. Both
// read as peak 0.

constexpr WORD kCaptureChannels = 2;
constexpr DWORD kCaptureRate = 44'100;
constexpr WORD kCaptureBits = 16;
// The largest magnitude a signed sample of kCaptureBits holds, so the loudest
// sample reads 1.
constexpr double kCaptureFullScale = static_cast<double>(1u << (kCaptureBits - 1));

// The completion handler ActivateAudioInterfaceAsync calls. It only signals
// its event; the waiting thread reads the result itself. Its reference count
// keeps it alive for as long as Windows holds it.
class ActivationDone final : public IActivateAudioInterfaceCompletionHandler, public IAgileObject {
public:
    ActivationDone() : event_(CreateEventW(nullptr, TRUE, FALSE, nullptr)) {}
    ActivationDone(const ActivationDone&) = delete;
    ActivationDone& operator=(const ActivationDone&) = delete;

    HANDLE event() const { return event_; }

    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void** out) override {
        if (!out) return E_POINTER;
        if (riid == __uuidof(IUnknown) || riid == __uuidof(IActivateAudioInterfaceCompletionHandler)) {
            *out = static_cast<IActivateAudioInterfaceCompletionHandler*>(this);
        } else if (riid == __uuidof(IAgileObject)) {
            *out = static_cast<IAgileObject*>(this);
        } else {
            *out = nullptr;
            return E_NOINTERFACE;
        }
        AddRef();
        return S_OK;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return refs_.fetch_add(1) + 1; }
    ULONG STDMETHODCALLTYPE Release() override {
        const ULONG left = refs_.fetch_sub(1) - 1;
        if (left == 0) delete this;
        return left;
    }
    HRESULT STDMETHODCALLTYPE ActivateCompleted(IActivateAudioInterfaceAsyncOperation*) override {
        SetEvent(event_);
        return S_OK;
    }

private:
    ~ActivationDone() {
        if (event_) CloseHandle(event_);
    }
    std::atomic<ULONG> refs_{1};
    HANDLE event_;
};

// What one capture came to: the peak, or the HRESULT Windows refused with.
struct LevelCapture {
    std::optional<double> peak;
    HRESULT refused = S_OK;
};

// The capture itself, on a thread already in the multithreaded apartment. It
// captures for `ms` once the capture has started. The wait for the
// activation is capped at `ms` too, the one time the caller gave, so the call
// never waits without end; an activation that has not finished by then is
// reported as Windows' timeout error, since no capture came of it.
LevelCapture capture_process_tree_peak(DWORD pid, DWORD ms) {
    using Microsoft::WRL::ComPtr;
    const auto refused = [](HRESULT hr) { return LevelCapture{std::nullopt, hr}; };

    // The event Windows signals when a packet is ready (SetEventHandle). It
    // is made first so it is closed last, after the audio client that holds
    // it is released. Auto-reset: one signal wakes one wait.
    const HANDLE ready = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    if (!ready) return refused(HRESULT_FROM_WIN32(GetLastError()));
    struct CloseOnExit {
        HANDLE h;
        ~CloseOnExit() { CloseHandle(h); }
    } close_ready{ready};

    AUDIOCLIENT_ACTIVATION_PARAMS params{};
    params.ActivationType = AUDIOCLIENT_ACTIVATION_TYPE_PROCESS_LOOPBACK;
    params.ProcessLoopbackParams.TargetProcessId = pid;
    params.ProcessLoopbackParams.ProcessLoopbackMode = PROCESS_LOOPBACK_MODE_INCLUDE_TARGET_PROCESS_TREE;
    PROPVARIANT blob{};
    blob.vt = VT_BLOB;
    blob.blob.cbSize = sizeof(params);
    blob.blob.pBlobData = reinterpret_cast<BYTE*>(&params);

    ComPtr<ActivationDone> done;
    done.Attach(new ActivationDone());
    if (!done->event()) return refused(HRESULT_FROM_WIN32(GetLastError()));
    ComPtr<IActivateAudioInterfaceAsyncOperation> op;
    HRESULT hr = ActivateAudioInterfaceAsync(VIRTUAL_AUDIO_DEVICE_PROCESS_LOOPBACK, __uuidof(IAudioClient),
                                             &blob, done.Get(), &op);
    if (FAILED(hr)) return refused(hr);
    if (WaitForSingleObject(done->event(), ms) != WAIT_OBJECT_0)
        return refused(HRESULT_FROM_WIN32(ERROR_TIMEOUT));
    HRESULT activated = E_UNEXPECTED;
    ComPtr<IUnknown> unknown;
    hr = op->GetActivateResult(&activated, &unknown);
    if (FAILED(hr)) return refused(hr);
    if (FAILED(activated)) return refused(activated);
    ComPtr<IAudioClient> client;
    hr = unknown.As(&client);
    if (FAILED(hr)) return refused(hr);

    WAVEFORMATEX format{};
    format.wFormatTag = WAVE_FORMAT_PCM;
    format.nChannels = kCaptureChannels;
    format.nSamplesPerSec = kCaptureRate;
    format.wBitsPerSample = kCaptureBits;
    format.nBlockAlign = static_cast<WORD>(kCaptureChannels * kCaptureBits / 8);
    format.nAvgBytesPerSec = kCaptureRate * format.nBlockAlign;
    hr = client->Initialize(AUDCLNT_SHAREMODE_SHARED,
                            AUDCLNT_STREAMFLAGS_LOOPBACK | AUDCLNT_STREAMFLAGS_EVENTCALLBACK |
                                AUDCLNT_STREAMFLAGS_AUTOCONVERTPCM,
                            0, 0, &format, nullptr);
    if (FAILED(hr)) return refused(hr);
    hr = client->SetEventHandle(ready);
    if (FAILED(hr)) return refused(hr);
    ComPtr<IAudioCaptureClient> capture;
    hr = client->GetService(__uuidof(IAudioCaptureClient), reinterpret_cast<void**>(capture.GetAddressOf()));
    if (FAILED(hr)) return refused(hr);
    hr = client->Start();
    if (FAILED(hr)) return refused(hr);
    const ULONGLONG deadline = GetTickCount64() + ms;
    const auto left_ms = [&] {
        const ULONGLONG now = GetTickCount64();
        return now >= deadline ? DWORD{0} : static_cast<DWORD>(deadline - now);
    };

    // Read every packet Windows has, then wait for the next one or the end
    // of the time; a packet that comes in between is read on the next pass.
    double peak = 0;
    while (true) {
        while (true) {
            UINT32 frames = 0;
            hr = capture->GetNextPacketSize(&frames);
            if (FAILED(hr) || frames == 0) break;
            BYTE* data = nullptr;
            DWORD flags = 0;
            hr = capture->GetBuffer(&data, &frames, &flags, nullptr, nullptr);
            if (FAILED(hr)) break;
            if (!(flags & AUDCLNT_BUFFERFLAGS_SILENT)) {
                const auto* samples = reinterpret_cast<const std::int16_t*>(data);
                const std::size_t count = std::size_t{frames} * kCaptureChannels;
                for (std::size_t i = 0; i < count; ++i) {
                    const double magnitude = std::fabs(static_cast<double>(samples[i]));
                    if (magnitude > peak) peak = magnitude;
                }
            }
            hr = capture->ReleaseBuffer(frames);
            if (FAILED(hr)) break;
        }
        if (FAILED(hr)) {
            client->Stop();
            return refused(hr);
        }
        const DWORD wait = left_ms();
        if (wait == 0) break;
        WaitForSingleObject(ready, wait);
    }
    client->Stop();
    return {peak / kCaptureFullScale, S_OK};
}

// capture_process_tree_peak on a thread of its own in the multithreaded
// apartment, which the completion handler's calls come from (see above), so
// the caller's own COM state is never touched.
LevelCapture process_tree_peak(DWORD pid, DWORD ms) {
    LevelCapture out;
    std::thread worker([&] {
        const HRESULT init = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
        if (FAILED(init)) {
            out = {std::nullopt, init};
            return;
        }
        out = capture_process_tree_peak(pid, ms);
        CoUninitialize();
    });
    worker.join();
    return out;
}

std::string hresult_text(HRESULT hr) {
    char buf[16];
    std::snprintf(buf, sizeof(buf), "0x%08lX", static_cast<unsigned long>(hr));
    return buf;
}

// A number of seconds as the level reply shows it: as given, with ".0" on a
// whole number.
std::string seconds_text(double seconds) {
    std::string s = shortest(seconds);
    if (s.find_first_of(".e") == std::string::npos) s += ".0";
    return s;
}

// ---------------------------------------------------------------------------
// One live session.

struct Session {
    std::string mode;
    fs::path repo;  // the tree whose exes run and whose record a window session writes
    std::unique_ptr<hydra_mcp::Child> proc;
    fs::path scratch;  // the helper's own folder: snapshot, shots, output
    std::wstring pipe_name;
    fs::path stdout_path;  // the child's stdout and stderr
    // Where the process's output goes. Until the hello line names it, the
    // file the helper itself pointed the output at. Both are UTF-8 text, as
    // the messages show them; a file call takes hydra::os_path of them.
    std::string log_path;
    std::optional<std::string> crash_dump;  // the hello line's; none when it names none
    bool keep = false;
    hydra_mcp::PipeClient pipe;
    json hello;           // null until the hello line came
    double timeout = 0;   // seconds; the last value Hydra reported
    // For the real-app record: when the session started, how many lines
    // Hydra answered and how many of the answers were a saved screenshot.
    std::string started = now_stamp();
    long long commands = 0;
    long long shots = 0;
};

// The session ended under the helper; the message is the report for Claude.
struct HydraGone {
    std::string message;
};

struct TreeRefused {
    std::string message;
};

// A tool body's answer: its text, and whether the step the call asked for
// happened. add() turns a step that did not into an MCP error with the same
// text, so a caller that reads isError stops there.
struct Reply {
    std::string text;
    bool ok = true;
};

Reply done(std::string text) { return {std::move(text), true}; }
Reply failed(std::string text) { return {std::move(text), false}; }

std::optional<double> seconds_field(const json& msg, const char* key) {
    if (!msg.is_object()) return std::nullopt;
    const auto it = msg.find(key);
    if (it == msg.end() || it->is_boolean() || !it->is_number()) return std::nullopt;
    return it->get<double>();
}

DWORD to_ms(double seconds) { return seconds <= 0 ? 0 : static_cast<DWORD>(seconds * 1000.0 + 0.5); }

class Helper {
public:
    Helper(fs::path exe_dir, fs::path repo, mcp::Server* server)
        : exe_dir_(std::move(exe_dir)), repo_(std::move(repo)), server_(server) {}

    // Fails when it started no session; the text says why.
    Reply start(const std::string& mode, const std::optional<std::string>& library_dir,
                bool keep, const std::optional<std::string>& worktree) {
        std::lock_guard lock(mu_);
        if (mode != "headless" && mode != "window")
            return failed("unknown mode \"" + mode + "\"; use \"headless\" or \"window\"");
        std::vector<std::string> notes;
        if (session_) notes.push_back("stopped the running session first: " + stop_session(false));
        ever_started_ = true;
        fs::path exe_dir, repo;
        std::optional<std::string> tree_line;
        try {
            std::tie(exe_dir, repo, tree_line) = session_tree(worktree);
        } catch (const TreeRefused& e) {
            notes.push_back("refused: " + e.message);
            return failed(join(notes));
        }
        const fs::path exe = exe_dir / (mode == "headless" ? kHeadlessExe : kWindowExe);
        if (!fs::is_regular_file(hydra::os_path(exe))) {
            notes.push_back(path_utf8(exe.filename()) + " is not built (looked in " + path_utf8(exe_dir) +
                            "). Ask the main session to build the " +
                            (mode == "headless" ? "hydra_uitest" : "Hydra") + " target.");
            return failed(join(notes));
        }
        ++count_;
        const std::wstring tag = std::to_wstring(GetCurrentProcessId()) + L"_" + std::to_wstring(count_);
        const fs::path scratch = temp_root() / (L"hydra_live_" + tag);
        std::error_code ec;
        if (fs::exists(hydra::os_path(scratch), ec)) fs::remove_all(hydra::os_path(scratch), ec);
        // The pipe's full name: Hydra opens exactly this and never builds one.
        const std::wstring pipe_name = L"\\\\.\\pipe\\hydra-live-" + tag;
        std::vector<std::wstring> args{exe.native(), L"--live", L"--pipe", pipe_name};
        if (mode == "window") {
            Snapshot snap;
            try {
                snap = snapshot_library(library_dir, scratch);
            } catch (const SnapshotRefused& e) {
                // A failed copy refuses too: no snapshot is better than a half one.
                fs::remove_all(hydra::os_path(scratch), ec);
                notes.push_back("refused: " + e.message);
                return failed(join(notes));
            }
            notes.push_back(snap.report);
            const std::vector<std::wstring> seeds = window_seed_args(snap);
            args.insert(args.end(), seeds.begin(), seeds.end());
        }
        fs::create_directories(hydra::os_path(scratch), ec);
        args.insert(args.end(), {L"--shots", scratch.native()});
        // Hydra.exe has no console, so it is pointed at a log in the same
        // fresh folder: a log there can only be this run's, even if the
        // process dies before its hello line names it.
        const fs::path stdout_path = scratch / "stdout.log";
        fs::path log_path = stdout_path;
        if (mode == "window") {
            log_path = scratch / kWindowLog;
            args.insert(args.end(), {L"--uitest-log", log_path.native()});
        }
        auto s = std::make_unique<Session>();
        s->mode = mode;
        s->repo = repo;
        s->scratch = scratch;
        s->pipe_name = pipe_name;
        s->stdout_path = stdout_path;
        s->log_path = path_utf8(log_path);
        s->keep = keep;
        s->proc = std::make_unique<hydra_mcp::Child>();
        // The child never inherits this helper's stdin and stdout: they are
        // the MCP channel to Claude Code (Child::start passes down only the
        // handles it names).
        if (auto err = s->proc->start(args, stdout_path)) {
            notes.push_back(*err);
            return failed(join(notes));
        }
        session_ = std::move(s);
        try {
            connect(*session_);
        } catch (const HydraGone& e) {
            session_.reset();
            notes.push_back(e.message);
            return failed(join(notes));
        }
        const Session& ss = *session_;
        const json& h = ss.hello;
        std::vector<std::string> lines{
            "started a " + (h.contains("mode") ? json_text(h["mode"]) : mode) + " session",
            "  pid: " + (h.contains("pid") ? json_text(h["pid"]) : std::to_string(ss.proc->pid())),
            "  engine scratch: " + (h.contains("scratch") ? json_text(h["scratch"]) : std::string("?")),
            "  wait cap: " + fmt_g(ss.timeout) +
                " s, unless a hydra_wait_idle or hydra_wait_text call gives its own",
            "  log: " + ss.log_path,
            "  helper scratch: " + path_utf8(scratch) + (keep ? " (kept after stop)" : "")};
        if (tree_line) lines.push_back(*tree_line);
        lines.insert(lines.end(), notes.begin(), notes.end());
        return done(join(lines));
    }

    std::string stop(bool keep_window) {
        std::lock_guard lock(mu_);
        if (!session_) return "no session is running";
        return stop_session(keep_window);
    }

    // Called at exit: never leave a Hydra behind.
    void shutdown() {
        std::lock_guard lock(mu_);
        if (!session_) return;
        std::unique_ptr<Session> s = std::move(session_);
        // A window still open when the helper exits was in use; one that
        // already died with a nonzero code is not a check.
        const auto code = s->proc->poll();
        const bool clean = !code || *code == 0;
        if (!code) {
            s->proc->kill();
            s->proc->wait(INFINITE);
        }
        s->pipe.close();
        cleanup(*s);
        // Nobody reads a reply at exit, so the record's line goes to stderr,
        // which Claude Code keeps in the server's log.
        const std::string note = clean ? record(*s) : no_record(*s);
        if (!note.empty()) server_->log(trim(note));
    }

    // Fails when Hydra refused the line, or the session is gone.
    Reply send(const std::string& line) {
        std::lock_guard lock(mu_);
        try {
            const auto reply = command(line);
            return {cap_reply(std::get<2>(reply) + std::get<1>(reply)), std::get<0>(reply)};
        } catch (const HydraGone& e) {
            return failed(cap_reply(e.message));
        }
    }

    // Run line under a one-off timeout, then put back the one Hydra reported
    // before it. Hydra judges the number. Fails when Hydra refused the
    // timeout line (its reply is the text) or the line itself.
    Reply with_timeout(const std::string& line, std::optional<double> timeout) {
        std::lock_guard lock(mu_);
        if (!timeout) return send(line);
        try {
            const auto [s, prefix] = live_session();
            const double old = s->timeout;
            auto reply = command("timeout " + shortest(*timeout));
            if (std::get<0>(reply)) {
                reply = command(line);
                if (session_.get() == s) command("timeout " + shortest(old));
            }
            return {cap_reply(prefix + std::get<1>(reply)), std::get<0>(reply)};
        } catch (const HydraGone& e) {
            return failed(cap_reply(e.message));
        }
    }

    // Every line goes to Hydra, blank and comment lines too: which lines are
    // no command is the live channel's call (command_line in
    // tests/ui/uitest_script.cpp), and it answers each of them. Hydra's live
    // replies carry no line number, so "stopped at line N" is the only one,
    // counting the script's own lines (ADR 0030 gives that to the helper).
    // Fails when it stopped before its last line ran.
    Reply run(const std::string& script) {
        std::lock_guard lock(mu_);
        const std::vector<std::string> lines = split_lines(script);
        std::vector<std::string> out;
        bool all_ran = true;
        for (std::size_t i = 0; i < lines.size(); ++i) {
            try {
                auto [ok, text, prefix] = command(lines[i]);
                if (!prefix.empty()) out.push_back(rstrip_newlines(prefix));
                out.push_back("> " + lines[i]);
                out.push_back(rstrip_newlines(text));
                if (!ok) {
                    out.push_back("stopped at line " + std::to_string(i + 1) + " of " +
                                  std::to_string(lines.size()));
                    all_ran = false;
                    break;
                }
            } catch (const HydraGone& e) {
                out.push_back("> " + lines[i]);
                out.push_back(e.message);
                all_ran = false;
                break;
            }
        }
        return {cap_reply(out.empty() ? "no lines to run" : join(out)), all_ran};
    }

    // hydra_audio_level: the peak of what the session's Hydra process, and
    // its children, send to Windows over `seconds` ("The audio level" above).
    // Unlike the command tools it never starts a session itself: it measures
    // only a process the caller started. Fails when it measured nothing.
    Reply audio_level(double seconds) {
        std::lock_guard lock(mu_);
        if (!session_) return failed(kNoSession);
        Session& s = *session_;
        // A headless run opens no sound device (audio::set_headless in
        // reset_app, tests/ui/uitest_harness.cpp).
        if (s.mode == "headless") return failed("audio level: headless sessions are muted");
        // A Hydra that has exited sends nothing, so its level would read 0
        // for the wrong reason: say it exited instead.
        if (s.proc->poll()) return failed(kill_report(s, std::nullopt));
        const DWORD pid = s.proc->pid();
        const LevelCapture level = process_tree_peak(pid, to_ms(seconds));
        if (s.proc->poll()) return failed(kill_report(s, std::nullopt));
        if (!level.peak)
            return failed("audio level: Windows refused a per-process capture (" +
                          hresult_text(level.refused) + ")");
        char peak[32];
        std::snprintf(peak, sizeof(peak), "%.2f", *level.peak);
        return done(std::string("audio level: peak ") + peak + " over " + seconds_text(seconds) +
                    " s (Hydra pid " + std::to_string(pid) + ")");
    }

private:
    std::tuple<fs::path, fs::path, std::optional<std::string>> session_tree(
        const std::optional<std::string>& worktree) {
        if (!worktree) return {exe_dir_, repo_, std::nullopt};
        const std::string want = "pass the absolute path of a worktree folder of " + path_utf8(repo_);
        const fs::path tree = utf8_path(*worktree);
        if (worktree->empty() || !tree.is_absolute())
            throw TreeRefused{"worktree '" + *worktree + "' is not an absolute path; " + want};
        if (!fs::is_directory(hydra::os_path(tree))) throw TreeRefused{"worktree " + *worktree + " is not a folder; " + want};
        // git's answers stay as git spells them: hydra::same_folder compares
        // them, and the messages show them.
        std::string top;
        try {
            top = trim(git(tree, {L"rev-parse", L"--show-toplevel"}));
        } catch (const GitError& e) {
            throw TreeRefused{"worktree " + *worktree + " is not a git worktree (" + e.message + "); " + want};
        }
        if (!hydra::same_folder(top, *worktree))
            throw TreeRefused{"worktree " + *worktree + " is inside the worktree " + top +
                              ", not its top folder; pass " + top};
        std::string mine;
        try {
            mine = git_common_dir(repo_);
        } catch (const GitError& e) {
            throw TreeRefused{"this helper's own repo " + path_utf8(repo_) +
                              " has no git common dir to compare with (" + e.message + ")"};
        }
        std::string theirs;
        std::string commit;
        try {
            theirs = git_common_dir(tree);
            commit = trim(git(tree, {L"rev-parse", L"HEAD"}));
        } catch (const GitError& e) {
            throw TreeRefused{"worktree " + *worktree + ": " + e.message + "; " + want};
        }
        if (!hydra::same_folder(theirs, mine))
            throw TreeRefused{"worktree " + *worktree + " belongs to another repo (git common dir " +
                              theirs + "), so its record would miss " +
                              hydra::join_folder(mine, kRealappFile) + ", the file the ref gate reads; " +
                              want};
        return {tree / kExeSubdir, tree,
                "  tree: " + *worktree + ", at commit " + commit +
                    "; a window session's real-app record names this tree's HEAD and cleanliness"
                    " when it stops"};
    }

    void connect(Session& s) {
        const ULONGLONG deadline = GetTickCount64() + to_ms(kHelloTimeoutS);
        while (!s.pipe.open(s.pipe_name)) {
            if (s.proc->poll()) throw HydraGone{kill_report(s, std::nullopt)};
            if (GetTickCount64() >= deadline)
                throw HydraGone{kill_report(s, "Hydra did not open its live channel within " +
                                                   fmt_g(kHelloTimeoutS) + " s")};
            Sleep(kConnectRetryMs);
        }
        const ULONGLONG now = GetTickCount64();
        std::string line;
        const auto got = s.pipe.read_line(line, now >= deadline ? 0 : static_cast<DWORD>(deadline - now));
        if (got == hydra_mcp::PipeClient::Read::closed) throw HydraGone{kill_report(s, std::nullopt)};
        if (got == hydra_mcp::PipeClient::Read::timed_out)
            throw HydraGone{kill_report(s, "Hydra did not send its hello line within " +
                                               fmt_g(kHelloTimeoutS) + " s")};
        json msg = json::parse(line, nullptr, false);
        const json* hello = nullptr;
        std::optional<double> timeout;
        if (msg.is_object() && msg.contains("ok") && msg["ok"].is_boolean() && msg["ok"].get<bool>() &&
            msg.contains("hello") && msg["hello"].is_object()) {
            hello = &msg["hello"];
            timeout = seconds_field(*hello, "timeout");
        }
        if (!hello || !timeout || !hello->contains("log") || !(*hello)["log"].is_string() ||
            !hello->contains("crash_dump") || !(*hello)["crash_dump"].is_string()) {
            const std::string start = hydra_mcp::valid_utf8(hydra_mcp::first_code_points(line, 200));
            throw HydraGone{kill_report(s, "Hydra's first line was not a hello line with a timeout, a log"
                                           " and a crash_dump: " + json(start).dump())};
        }
        s.hello = *hello;
        s.timeout = *timeout;
        // An empty log means stdout, which the helper captures itself; an
        // empty crash_dump means nothing writes one.
        const std::string log = s.hello["log"].get<std::string>();
        const std::string dump = s.hello["crash_dump"].get<std::string>();
        s.log_path = log.empty() ? path_utf8(s.stdout_path) : log;
        if (!dump.empty()) s.crash_dump = dump;
    }

    std::string stop_session(bool keep_window) {
        std::unique_ptr<Session> s = std::move(session_);
        if (keep_window && s->mode == "window") {
            // The pipe stays open: the live test ends on disconnect, so the
            // window lives until the user closes it or this helper exits.
            const std::string out = "left the window open (pid " + std::to_string(s->proc->pid()) +
                                    "); its files stay in " + path_utf8(s->scratch) + record(*s);
            detached_.push_back(std::move(s));
            return out;
        }
        s->pipe.write("quit\n", to_ms(kReplyMarginS));
        bool clean = false;
        std::string msg;
        if (auto code = s->proc->wait(to_ms(kReplyMarginS))) {
            msg = "Hydra exited with code " + describe_exit(*code);
            clean = *code == 0;
        } else {
            s->proc->kill();
            s->proc->wait(INFINITE);
            msg = "Hydra did not exit within " + fmt_g(kReplyMarginS) + " s of quit, so the helper killed it";
        }
        s->pipe.close();
        // A window that crashed on quit, or had to be killed, is not a check.
        return msg + cleanup(*s) + (clean ? record(*s) : no_record(*s));
    }

    // Write the record of a window session that ended in a plain stop
    // (write_realapp_record). Returns the line the reply adds; "" for a
    // headless session, or one that never sent its hello line (it ran
    // nothing).
    std::string record(const Session& s) {
        if (s.mode != "window" || s.hello.is_null()) return "";
        return "\n" + write_realapp_record(s.repo, s.commands, s.shots, s.started).message;
    }

    std::string no_record(const Session& s) const {
        if (s.mode != "window" || s.hello.is_null()) return "";
        return "\nno real-app record written: the window did not end in a clean exit";
    }

    std::string cleanup(const Session& s) const {
        if (s.keep) return "; kept " + path_utf8(s.scratch);
        std::error_code ec;
        fs::remove_all(hydra::os_path(s.scratch), ec);
        if (ec) return "; could not delete " + path_utf8(s.scratch) + ": " + ec.message();
        return "";
    }

    // End the session and say why: an exit code and log tail, or a silence
    // (when `silent` is given) that the helper ended by killing the process.
    std::string kill_report(Session& s, const std::optional<std::string>& silent) {
        std::unique_ptr<Session> owned;
        if (session_.get() == &s) owned = std::move(session_);
        if (silent && !s.proc->poll()) s.proc->kill();
        bool lingered = false;
        auto code = s.proc->wait(to_ms(kReplyMarginS));
        if (!code) {
            s.proc->kill();
            code = s.proc->wait(INFINITE);
            lingered = true;
        }
        s.pipe.close();
        const std::string stopped = " The session is stopped; call hydra_start.";
        std::vector<std::string> lines;
        if (silent) {
            lines.push_back(*silent + ", so the helper killed it." + stopped + no_record(s));
        } else if (lingered) {
            lines.push_back("Hydra closed its live channel but kept running for " + fmt_g(kReplyMarginS) +
                            " s, so the helper killed it (exit code " + describe_exit(code.value_or(0)) +
                            ")." + stopped + no_record(s));
        } else if (code && *code == 0 && s.mode == "window") {
            // The helper did not send quit, so a clean exit of the window is
            // the user closing it, or a quit line a tool call passed on: a
            // plain stop, not a crash. The helper does not read the lines it
            // passes on, so the message does not say which.
            lines.push_back("Hydra's window closed and Hydra exited with code 0: the user closed it,"
                            " or a quit command was sent." + stopped + record(s));
        } else {
            lines.push_back("Hydra exited with code " + describe_exit(code.value_or(0)) + "." + stopped +
                            no_record(s));
        }
        std::ifstream f(hydra::os_path(s.log_path), std::ios::binary);
        if (!f) {
            lines.push_back("no log written: " + s.log_path + " does not exist");
        } else {
            std::stringstream ss;
            ss << f.rdbuf();
            std::vector<std::string> all = split_lines(hydra_mcp::valid_utf8(ss.str()));
            if (!all.empty()) {
                lines.push_back("last lines of " + s.log_path + ":");
                const std::size_t from = all.size() > kLogTailLines ? all.size() - kLogTailLines : 0;
                for (std::size_t i = from; i < all.size(); ++i) lines.push_back("  " + all[i]);
            }
        }
        if (s.crash_dump && fs::is_regular_file(hydra::os_path(*s.crash_dump)))
            lines.push_back("crash dump: " + *s.crash_dump);
        // The helper's scratch folder stays after a crash or a kill, so the
        // log can be read. The SessionStart cleanup sweep removes it later;
        // $ScratchAgeDays in cleanup_sweep.ps1 owns that age.
        lines.push_back("files kept in " + path_utf8(s.scratch));
        // A session that died is not kept around: owned (if it was the live
        // one) goes when this returns.
        return join(lines);
    }

    // The live session, starting a headless one if none was ever started.
    std::pair<Session*, std::string> live_session() {
        if (session_) return {session_.get(), ""};
        if (ever_started_) throw HydraGone{kNoSession};
        const std::string started = start("headless", std::nullopt, false, std::nullopt).text;
        if (!session_) throw HydraGone{started};
        return {session_.get(), "(" + started + ")\n"};
    }

    // Send one line exactly as given; return (ok, text, prefix). text is the
    // reply's, untouched.
    std::tuple<bool, std::string, std::string> command(const std::string& line) {
        if (line.find_first_of("\r\n") != std::string::npos)
            // Transport: the pipe frames commands by line break, so a line
            // holding one would arrive as two commands with two replies.
            return {false, "refused: one command is one line; this one holds a line break", ""};
        auto [s, prefix] = live_session();
        // No command outlasts the timeout in force (CommandSession), so that
        // plus the margin is the longest any reply can take.
        const double wait_s = s->timeout + kReplyMarginS;
        if (!s->pipe.write(line + "\n", to_ms(wait_s))) throw HydraGone{kill_report(*s, std::nullopt)};
        std::string reply;
        const auto got = s->pipe.read_line(reply, to_ms(wait_s));
        if (got == hydra_mcp::PipeClient::Read::closed) throw HydraGone{kill_report(*s, std::nullopt)};
        if (got == hydra_mcp::PipeClient::Read::timed_out)
            throw HydraGone{kill_report(*s, "Hydra did not answer within " + fmt_g(wait_s) +
                                                " s, the timeout in force (" + fmt_g(s->timeout) +
                                                " s) plus the helper's " + fmt_g(kReplyMarginS) + " s")};
        ++s->commands;
        const json msg = json::parse(reply, nullptr, false);
        const auto timeout = seconds_field(msg, "timeout");
        if (!msg.is_object() || !msg.contains("text") || !msg["text"].is_string() || !timeout) {
            const std::string start = hydra_mcp::valid_utf8(hydra_mcp::first_code_points(reply, 200));
            return {false, "Hydra sent a line that is not a JSON reply: " + json(start).dump(), prefix};
        }
        s->timeout = *timeout;
        const bool ok = msg.contains("ok") && msg["ok"].is_boolean() && msg["ok"].get<bool>();
        std::string text = msg["text"].get<std::string>();
        if (ok && text.rfind(kShotReply, 0) == 0) ++s->shots;
        return {ok, std::move(text), prefix};
    }

    fs::path exe_dir_;
    fs::path repo_;
    mcp::Server* server_;
    std::recursive_mutex mu_;  // every tool call holds it, so one command runs at a time
    std::unique_ptr<Session> session_;
    bool ever_started_ = false;
    std::vector<std::unique_ptr<Session>> detached_;  // left open by hydra_stop(keep_window=true)
    unsigned count_ = 0;
};

// Ask tools/build_slot.ps1 for a build pass and return what it says. None of
// the three arguments has a default. The script owns what a usable preset,
// folder and target list are. It still hands a pass to a caller that names
// neither folder nor targets, for old callers, so this refuses a blank
// folder or target before asking it. A refusal is a reply like any other, so
// this never waits for a slot.
std::string build_pass(const fs::path& repo_root, const std::string& preset, const std::string& repo,
                       const std::string& target) {
    if (trim(repo).empty())
        return "no pass: name the folder this pass builds, the worktree's top folder."
               " There is no default. Nothing was handed out.";
    if (trim(target).empty())
        return "no pass: name the targets this pass builds, one or more, split on commas."
               " There is no default. Nothing was handed out.";
    const std::string session = trim(env(kSessionEnv).value_or(""));
    if (session.empty())
        return std::string("no pass: ") + kSessionEnv +
               " is not set in this server, so this session cannot be told from another."
               " Nothing was handed out.";
    wchar_t pwsh[MAX_PATH];
    if (SearchPathW(nullptr, L"pwsh", L".exe", MAX_PATH, pwsh, nullptr) == 0)
        return "no pass: pwsh is not on this server's PATH, so tools/build_slot.ps1 cannot run.";
    const fs::path script = repo_root / "tools" / "build_slot.ps1";
    const std::vector<std::wstring> argv{
        pwsh,        L"-NoProfile", L"-File",   script.native(), L"-NewPass", L"-Session",
        widen(session), L"-Preset", widen(preset), L"-Repo",     widen(repo),  L"-Target",
        widen(target),  L"-Holder", std::to_wstring(GetCurrentProcessId())};
    const hydra_mcp::Captured done = hydra_mcp::run_capture(argv, kBuildPassTimeoutMs);
    if (!done.started) return "no pass: tools/build_slot.ps1 could not start: " + done.start_error;
    if (done.timed_out)
        return "no pass: tools/build_slot.ps1 gave no answer in " +
               std::to_string(kBuildPassTimeoutMs / 1000) + " s.";
    const std::string text = trim(done.out + done.err);
    if (text.empty())
        return "no pass: tools/build_slot.ps1 said nothing and exited " + std::to_string(done.exit_code) + ".";
    return text;
}

// ---------------------------------------------------------------------------
// Argument reading. Each tool reads and checks its own arguments; the
// schemas below say the same thing to Claude Code.

struct BadArgument {
    std::string message;
};

std::string req_string(const json& args, const char* name) {
    if (!args.contains(name)) throw BadArgument{std::string("missing argument: ") + name};
    if (!args[name].is_string()) throw BadArgument{std::string("argument ") + name + " must be a string"};
    return args[name].get<std::string>();
}

std::optional<std::string> opt_string(const json& args, const char* name) {
    if (!args.contains(name) || args[name].is_null()) return std::nullopt;
    if (!args[name].is_string())
        throw BadArgument{std::string("argument ") + name + " must be a string or null"};
    return args[name].get<std::string>();
}

bool req_bool(const json& args, const char* name) {
    if (!args.contains(name)) throw BadArgument{std::string("missing argument: ") + name};
    if (!args[name].is_boolean()) throw BadArgument{std::string("argument ") + name + " must be true or false"};
    return args[name].get<bool>();
}

bool opt_bool(const json& args, const char* name) {
    if (!args.contains(name)) return false;
    if (!args[name].is_boolean()) throw BadArgument{std::string("argument ") + name + " must be true or false"};
    return args[name].get<bool>();
}

double req_number(const json& args, const char* name) {
    if (!args.contains(name)) throw BadArgument{std::string("missing argument: ") + name};
    if (!args[name].is_number() || args[name].is_boolean())
        throw BadArgument{std::string("argument ") + name + " must be a number"};
    return args[name].get<double>();
}

std::optional<double> opt_number(const json& args, const char* name) {
    if (!args.contains(name) || args[name].is_null()) return std::nullopt;
    if (!args[name].is_number() || args[name].is_boolean())
        throw BadArgument{std::string("argument ") + name + " must be a number or null"};
    return args[name].get<double>();
}

// The schema of one parameter, in the shape the Python mcp package derived
// from the old server's signatures, so Claude Code sees the same list.
struct Param {
    const char* name;
    const char* title;
    const char* type;  // "string", "boolean" or "number"
    bool required;
    bool nullable;     // an optional parameter whose default is null
};

json input_schema(const std::string& tool, const std::vector<Param>& params) {
    json props = json::object();
    json required = json::array();
    for (const Param& p : params) {
        json s;
        if (p.nullable) {
            s["anyOf"] = json::array({json{{"type", p.type}}, json{{"type", "null"}}});
            s["default"] = nullptr;
        } else {
            s["type"] = p.type;
            if (!p.required) s["default"] = false;
        }
        s["title"] = p.title;
        props[p.name] = s;
        if (p.required) required.push_back(p.name);
    }
    json schema{{"type", "object"}, {"properties", props}, {"title", tool + "Arguments"}};
    if (!required.empty()) schema["required"] = required;
    return schema;
}

json output_schema(const std::string& tool) {
    return json{{"type", "object"},
                {"properties", {{"result", {{"title", "Result"}, {"type", "string"}}}}},
                {"required", json::array({"result"})},
                {"title", tool + "Output"}};
}

void add(mcp::Server& server, const std::string& name, const std::string& description,
         const std::vector<Param>& params, std::function<Reply(const json&)> body) {
    mcp::Tool tool;
    tool.name = name;
    tool.description = description;
    tool.input_schema = input_schema(name, params);
    tool.output_schema = output_schema(name);
    tool.handler = [fn = std::move(body)](const json& args) {
        try {
            Reply reply = fn(args);
            // A step that did not happen is an error with the same text and,
            // like a bad argument, no structured result.
            if (!reply.ok) return mcp::ToolResult::error(std::move(reply.text));
            mcp::ToolResult r = mcp::ToolResult::ok(reply.text);
            r.structured = json{{"result", std::move(reply.text)}};
            return r;
        } catch (const BadArgument& e) {
            return mcp::ToolResult::error(e.message);
        }
    };
    server.add_tool(std::move(tool));
}

// `line`, plus the bar and contains when one is given. What the bar means is
// Hydra's (split_bar in tests/ui/uitest_commands.cpp).
std::string filtered(const std::string& line, const std::optional<std::string>& contains) {
    return contains ? line + " | " + *contains : line;
}

// A count given on the command line: a whole number, 0 or more.
std::optional<long long> count_arg(const std::string& text) {
    long long v = 0;
    const auto r = std::from_chars(text.data(), text.data() + text.size(), v);
    if (r.ec != std::errc() || r.ptr != text.data() + text.size() || v < 0) return std::nullopt;
    return v;
}

int refuse_args(const std::string& message) {
    std::fprintf(stderr, "hydra_mcp: %s\n", message.c_str());
    std::fprintf(stderr,
                 "usage: hydra_mcp [--checkout <folder>]\n"
                 "       hydra_mcp --realapp-record <repo> <commands> <shots>\n"
                 "       hydra_mcp --snapshot <library folder> <dest folder>\n");
    return 2;
}

// --snapshot: the snapshot a window session takes of `library` (an empty one
// means the default, as library_dir's does), copied into `dest`, and the
// arguments that session would give Hydra.exe for it (window_seed_args),
// one per line on stdout. The snapshot's report goes to stderr. It starts no
// Hydra.
int snapshot_main(const std::string& library, const std::string& dest) {
    hydra::binary_stdio();  // each line ends in a bare "\n" (core/winstr.h)
    if (dest.empty()) return refuse_args("<dest folder> must be named");
    Snapshot snap;
    try {
        snap = snapshot_library(library, utf8_path(dest));
    } catch (const SnapshotRefused& e) {
        std::fprintf(stderr, "hydra_mcp: refused: %s\n", e.message.c_str());
        return 1;
    }
    std::fprintf(stderr, "%s\n", snap.report.c_str());
    for (const std::wstring& arg : window_seed_args(snap)) std::fprintf(stdout, "%s\n", narrow(arg).c_str());
    return std::fflush(stdout) == 0 ? 0 : 1;
}

// --realapp-record: the record a window session that ran `commands` commands
// and took `shots` screenshots writes when it stops, started now.
int realapp_record_main(const std::string& repo, const std::string& commands, const std::string& shots) {
    hydra::binary_stdio();  // the commit line ends in a bare "\n" (core/winstr.h)
    const auto c = count_arg(commands);
    const auto s = count_arg(shots);
    if (!c) return refuse_args("<commands> must be a whole number, 0 or more; got '" + commands + "'");
    if (!s) return refuse_args("<shots> must be a whole number, 0 or more; got '" + shots + "'");
    const fs::path tree = utf8_path(repo);
    if (repo.empty() || !fs::is_directory(hydra::os_path(tree)))
        return refuse_args("<repo> '" + repo + "' is not a folder");
    const RecordResult r = write_realapp_record(tree, *c, *s, now_stamp());
    if (!r.commit) {
        std::fprintf(stderr, "hydra_mcp: %s\n", r.message.c_str());
        return 1;
    }
    std::fprintf(stdout, "%s\n", r.commit->c_str());
    return std::fflush(stdout) == 0 ? 0 : 1;
}

}  // namespace

int main() {
    // argv[0] is this exe; the arguments are read as UTF-8 (core/winstr.h).
    const std::vector<std::string> argv = hydra::utf8_argv();
    std::optional<std::string> checkout;
    if (argv.size() >= 2 && argv[1] == "--realapp-record") {
        if (argv.size() != 5) return refuse_args("--realapp-record takes <repo> <commands> <shots>");
        return realapp_record_main(argv[2], argv[3], argv[4]);
    }
    if (argv.size() >= 2 && argv[1] == "--snapshot") {
        if (argv.size() != 4) return refuse_args("--snapshot takes <library folder> <dest folder>");
        return snapshot_main(argv[2], argv[3]);
    }
    if (argv.size() >= 2 && argv[1] == "--checkout") {
        if (argv.size() != 3) return refuse_args("--checkout takes one folder");
        checkout = argv[2];
    } else if (argv.size() >= 2) {
        return refuse_args("unknown argument '" + argv[1] + "'");
    }

    fs::path exe_dir, repo;
    if (checkout) {
        const fs::path folder = utf8_path(*checkout);
        if (checkout->empty() || !fs::is_directory(hydra::os_path(folder)))
            return refuse_args("--checkout '" + *checkout + "' is not a folder");
        repo = folder;
        exe_dir = folder / kExeSubdir;
    } else {
        exe_dir = own_folder();
        // The checkout this exe was built in: build-cpp/Release sits two
        // folders below its top folder.
        repo = exe_dir.parent_path().parent_path();
    }

    mcp::Server server({"hydra", "1.0",
                        "Drive Hydra's GUI by widget label. Start with hydra_start('headless') for the"
                        " test corpus, or hydra_start('window') for the real window on a snapshot copy"
                        " of the user's library. Read the screen with hydra_text, hydra_dump and"
                        " hydra_state. To open a song, use hydra_open_song with its exact title,"
                        " not a click on its row. Refs below the toolbar need **/ (the search box"
                        " is **/##search). See docs/agents/ui-testing.md."});
    Helper helper(exe_dir, repo, &server);

    add(server, "hydra_start",
        "Start a session; stops any session already running. mode is \"headless\" (hydra_uitest on"
        " the test corpus, no window) or \"window\" (the real Hydra window on a fresh snapshot copy"
        " of the library folder: library_dir, else HYDRA_LIBRARY_DIR, else kDefaultLibraryDir in"
        " tools/hydra_mcp/main.cpp). keep=True keeps the helper's scratch folder, screenshots"
        " included, after hydra_stop, until the cleanup sweep removes it after a week with no"
        " writes. worktree, the absolute path of a worktree folder of this repo, runs that folder's"
        " build-cpp/Release exes, and a window session's real-app record then names that"
        " worktree's commit and cleanliness: use it for a branch's real-app check from the main"
        " checkout. Without it, the session uses this checkout's.",
        {{"mode", "Mode", "string", true, false},
         {"library_dir", "Library Dir", "string", false, true},
         {"keep", "Keep", "boolean", false, false},
         {"worktree", "Worktree", "string", false, true}},
        [&](const json& a) {
            return helper.start(req_string(a, "mode"), opt_string(a, "library_dir"), opt_bool(a, "keep"),
                                opt_string(a, "worktree"));
        });
    add(server, "hydra_stop",
        "End the session: send quit, wait for exit, kill if needed. In window mode,"
        " keep_window=True leaves the window open for the user to look at, and the reply names the"
        " real-app record written for the session.",
        {{"keep_window", "Keep Window", "boolean", false, false}},
        // A stop always ends the session, so it has no failed step.
        [&](const json& a) { return done(helper.stop(opt_bool(a, "keep_window"))); });
    add(server, "hydra_reset", "A fresh library in the same session (window mode: back to the snapshot).", {},
        [&](const json&) { return helper.send("reset"); });
    add(server, "hydra_open_song",
        "Open the song with exactly this title: the way to open a song. Hydra types the title into"
        " the library search, waits until the search has applied, then opens the first row on"
        " screen whose title equals it. When several rows share the title, the reply's first line"
        " names the one it opened: its row number, how many matched, its artist, charter and chart"
        " folder. When none does, the reply says what the search shows, as an error.",
        {{"title", "Title", "string", true, false}},
        [&](const json& a) { return helper.send("open " + req_string(a, "title")); });
    add(server, "hydra_click",
        "Click the widget with this label (relative to the current window). Widgets below the"
        " toolbar, such as the library and the song panel, need **/ in front (**/Preview). A bare"
        " label that finds nothing is tried once as **/<label>, and the reply names the ref used;"
        " it is refused when several widgets carry the label. To open a song, use hydra_open_song.",
        {{"ref", "Ref", "string", true, false}},
        [&](const json& a) { return helper.send("click " + req_string(a, "ref")); });
    add(server, "hydra_type",
        "Type text into the input with this label, kept exactly. An empty text clears the field."
        " Inputs below the toolbar need **/ in front: the library search is **/##search. A bare"
        " label that finds nothing is tried once as **/<label>, and the reply names the ref used;"
        " it is refused when several widgets carry the label.",
        {{"ref", "Ref", "string", true, false}, {"text", "Text", "string", true, false}},
        [&](const json& a) {
            return helper.send("type " + req_string(a, "ref") + " | " + req_string(a, "text"));
        });
    add(server, "hydra_check", "Tick (on=True) or untick (on=False) the checkbox with this label.",
        {{"ref", "Ref", "string", true, false}, {"on", "On", "boolean", true, false}},
        [&](const json& a) {
            const std::string ref = req_string(a, "ref");
            return helper.send((req_bool(a, "on") ? "check " : "uncheck ") + ref);
        });
    add(server, "hydra_key", "Press a key or chord, such as Escape, Enter, Ctrl+W or Down.",
        {{"keys", "Keys", "string", true, false}},
        [&](const json& a) { return helper.send("key " + req_string(a, "keys")); });
    add(server, "hydra_window", "Set the window that later labels are relative to, such as //Hydra.",
        {{"ref", "Ref", "string", true, false}},
        [&](const json& a) { return helper.send("window " + req_string(a, "ref")); });
    add(server, "hydra_wait_idle",
        "Wait until no background job runs. timeout (seconds) applies to this call only.",
        {{"timeout", "Timeout", "number", false, true}},
        [&](const json& a) { return helper.with_timeout("wait-idle", opt_number(a, "timeout")); });
    add(server, "hydra_wait_text",
        "Wait until this text is on screen. timeout (seconds) applies to this call only.",
        {{"text", "Text", "string", true, false}, {"timeout", "Timeout", "number", false, true}},
        [&](const json& a) {
            const std::string text = req_string(a, "text");
            return helper.with_timeout("wait-text " + text, opt_number(a, "timeout"));
        });
    add(server, "hydra_text", "The screen as text; with contains, only the lines holding that substring.",
        {{"contains", "Contains", "string", false, true}},
        [&](const json& a) { return helper.send(filtered("text", opt_string(a, "contains"))); });
    add(server, "hydra_state", "The app's state block: store, chart counts, search, shown rows.", {},
        [&](const json&) { return helper.send("state"); });
    add(server, "hydra_dump",
        "The widget tree with rects, of the windows whose name holds window (every window when it is"
        " not given); with contains, only matching item lines plus their window line.",
        {{"window", "Window", "string", false, true}, {"contains", "Contains", "string", false, true}},
        [&](const json& a) {
            const auto window = opt_string(a, "window");
            return helper.send(filtered(window ? "dump " + *window : "dump", opt_string(a, "contains")));
        });
    add(server, "hydra_rect", "One widget's line in the dump's shape.", {{"ref", "Ref", "string", true, false}},
        [&](const json& a) { return helper.send("rect " + req_string(a, "ref")); });
    add(server, "hydra_screenshot",
        "Save a PNG of the screen under exactly this file name, so give it the .png yourself. The"
        " reply is \"screenshot: <path>\". A file in the helper's scratch folder goes when hydra_stop"
        " deletes that folder (see keep on hydra_start).",
        {{"name", "Name", "string", true, false}},
        [&](const json& a) { return helper.send("screenshot " + req_string(a, "name")); });
    add(server, "hydra_run",
        "Several command lines at once, one per line, stopping at the first failure, which names its"
        " line in the script.",
        {{"script", "Script", "string", true, false}},
        [&](const json& a) { return helper.run(req_string(a, "script")); });
    add(server, "hydra_audio_level",
        "How loud Hydra's own sound is: the largest sample Windows receives from the Hydra process"
        " this session started, and its child processes, over `seconds` seconds, from 0 (silence)"
        " to 1 (full scale). Other programs' sound is not in it. `seconds` is required and has no"
        " default. Window sessions only: a headless session opens no sound device. If Windows"
        " refuses a per-process capture, the reply says so with Windows' error code; the tool"
        " never measures the whole speaker instead. It does not start a session.",
        {{"seconds", "Seconds", "number", true, false}},
        [&](const json& a) {
            const double seconds = req_number(a, "seconds");
            // The capture waits on one Windows wait, whose time is a DWORD of
            // milliseconds below INFINITE.
            if (!(seconds > 0) || seconds * 1000.0 >= static_cast<double>(INFINITE))
                throw BadArgument{"argument seconds must be above 0 and below " +
                                  shortest(static_cast<double>(INFINITE) / 1000.0)};
            return helper.audio_level(seconds);
        });
    add(server, "hydra_build_pass",
        "Get the build pass a build under Claude Code needs. Main sessions only. `preset` is the"
        " build preset to build, such as default or mutation (CMakePresets.json names them). `repo`"
        " is the absolute path of the worktree folder to build. `target` is the targets to build,"
        " one or more, split on commas, such as hydra_tests or hydra_tests,Hydra. None has a"
        " default, and the pass builds those only. It never waits: the reply is the pass and the"
        " command to build with, or a refusal saying why. tools/build_slot.ps1 owns the slot and"
        " pass rules, and the hooks' C:/Users/Patrick/.claude/gates/build_rules.py owns when a build"
        " is not needed.",
        {{"preset", "Preset", "string", true, false},
         {"repo", "Repo", "string", true, false},
         {"target", "Target", "string", true, false}},
        [&](const json& a) {
            // A refusal stays a plain reply: the build hooks read this one.
            return done(
                build_pass(repo, req_string(a, "preset"), req_string(a, "repo"), req_string(a, "target")));
        });

    const int code = server.run_stdio();
    helper.shutdown();
    return code;
}
