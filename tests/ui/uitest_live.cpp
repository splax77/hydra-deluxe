// The live channel: `hydra_uitest --live` runs one "live" test that takes
// command lines from a named pipe while the app keeps drawing, and answers
// each with one JSON line (live_protocol.h). What a line does is
// run_command's (uitest_commands.cpp). Design: ADR 0030.

// The harness first: its Windows headers define a Yield() macro that the
// test engine's header, included after them, undefines.
#include "uitest_harness.h"
#include "uitest_commands.h"

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <algorithm>
#include <atomic>
#include <cctype>
#include <cfloat>
#include <chrono>
#include <deque>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <vector>

#include "../doors/background_jobs_door.h"
#include "../env_util.h"
#include "../temp_util.h"
#include "../testdata_dirs.h"  // root
#include "../wait_util.h"
#include "app/config.h"  // db_path, ini_path, exe_dir, Settings
#include "core/winstr.h"
#include "live_protocol.h"
#include "store/record_store.h"  // list_chart_library_copies
#include "ui/library_jobs.h"   // set_scan_hold_for_test
#include "ui/library_model.h"
#include "ui/library_parts.h"  // kFoldersModalId

namespace uitest {

namespace {

// The server end of the pipe --pipe names. The handle is overlapped:
// Windows serialises synchronous reads and writes on one pipe handle, so a
// reader parked in a plain ReadFile would hold up every reply's WriteFile.
// With an overlapped handle the read and the write are separate requests.
class LivePipe {
public:
    ~LivePipe() {
        // The stop event, not the cancel, is what ends the reader: a cancel
        // that lands between two reads finds nothing to cancel, but the
        // event stays set and the reader's next wait sees it.
        if (stop_event_) SetEvent(stop_event_);
        if (pipe_ != INVALID_HANDLE_VALUE) {
            CancelIoEx(pipe_, nullptr);
            // A connect still pending must finish cancelling before its
            // OVERLAPPED goes away.
            DWORD ignored = 0;
            if (connect_ov_.hEvent && !connected())
                GetOverlappedResult(pipe_, &connect_ov_, &ignored, TRUE);
        }
        if (reader_.joinable()) reader_.join();
        for (HANDLE e : {connect_event_, read_event_, write_event_, stop_event_})
            if (e) CloseHandle(e);
        if (pipe_ != INVALID_HANDLE_VALUE) CloseHandle(pipe_);
    }

    const std::string& name() const { return name_; }

    // Make the pipe called `name`, exactly as given, and start waiting for the
    // one client. False when either failed; error() says why.
    bool create(const std::string& name) {
        name_ = name;
        connect_event_ = CreateEventW(nullptr, TRUE, FALSE, nullptr);
        read_event_ = CreateEventW(nullptr, TRUE, FALSE, nullptr);
        write_event_ = CreateEventW(nullptr, TRUE, FALSE, nullptr);
        stop_event_ = CreateEventW(nullptr, TRUE, FALSE, nullptr);
        if (!connect_event_ || !read_event_ || !write_event_ || !stop_event_)
            return fail("CreateEventW");
        const std::wstring wname = hydra::utf8_to_wide(name_);
        pipe_ = CreateNamedPipeW(wname.c_str(), PIPE_ACCESS_DUPLEX | FILE_FLAG_OVERLAPPED,
                                 PIPE_TYPE_BYTE | PIPE_READMODE_BYTE | PIPE_WAIT, 1, kBufferBytes,
                                 kBufferBytes, 0, nullptr);
        if (pipe_ == INVALID_HANDLE_VALUE) return fail("CreateNamedPipeW");
        connect_ov_.hEvent = connect_event_;
        if (ConnectNamedPipe(pipe_, &connect_ov_)) return true;
        const DWORD err = GetLastError();
        if (err == ERROR_PIPE_CONNECTED) {
            SetEvent(connect_event_);
            return true;
        }
        if (err != ERROR_IO_PENDING) return fail("ConnectNamedPipe");
        return true;
    }

    // True once the client has connected. Never blocks.
    bool connected() const { return WaitForSingleObject(connect_event_, 0) == WAIT_OBJECT_0; }

    // Start the reader thread. Call once, after connected().
    void start_reader() { reader_ = std::thread([this] { read_loop(); }); }

    // The next whole line the client sent, without its '\n'. False when none
    // is waiting.
    bool pop_line(std::string& line) {
        std::lock_guard<std::mutex> lock(mutex_);
        if (lines_.empty()) return false;
        line = std::move(lines_.front());
        lines_.pop_front();
        return true;
    }

    // True once the client has gone (the read failed) and every line it
    // sent has been taken.
    bool finished() {
        std::lock_guard<std::mutex> lock(mutex_);
        return closed_ && lines_.empty();
    }

    // Write all of `data`. False when the client has gone or did not take
    // the bytes within testwait::kWaitCap.
    bool write(const std::string& data) {
        size_t done = 0;
        while (done < data.size()) {
            OVERLAPPED ov{};
            ov.hEvent = write_event_;
            ResetEvent(write_event_);
            const DWORD chunk = static_cast<DWORD>(std::min<size_t>(data.size() - done, kBufferBytes));
            if (!WriteFile(pipe_, data.data() + done, chunk, nullptr, &ov) &&
                GetLastError() != ERROR_IO_PENDING)
                return false;
            if (WaitForSingleObject(write_event_, static_cast<DWORD>(testwait::kWaitCap.count())) !=
                WAIT_OBJECT_0) {
                CancelIoEx(pipe_, &ov);
                DWORD ignored = 0;
                GetOverlappedResult(pipe_, &ov, &ignored, TRUE);
                return false;
            }
            DWORD wrote = 0;
            if (!GetOverlappedResult(pipe_, &ov, &wrote, FALSE)) return false;
            done += wrote;
        }
        return true;
    }

    const std::string& error() const { return error_; }

private:
    static constexpr DWORD kBufferBytes = 65536;

    bool fail(const char* what) {
        error_ = std::string(what) + " failed with error " + std::to_string(GetLastError()) +
                 " for " + name_;
        return false;
    }

    void read_loop() {
        std::string pending;
        char buf[4096];
        // A client that keeps sending would keep the read below finishing
        // first, so the stop is checked before each read too.
        while (WaitForSingleObject(stop_event_, 0) != WAIT_OBJECT_0) {
            OVERLAPPED ov{};
            ov.hEvent = read_event_;
            ResetEvent(read_event_);
            if (!ReadFile(pipe_, buf, sizeof(buf), nullptr, &ov) &&
                GetLastError() != ERROR_IO_PENDING)
                break;
            DWORD got = 0;
            // Waits for the client's next bytes or the destructor's stop.
            const HANDLE wake[] = {read_event_, stop_event_};
            if (WaitForMultipleObjects(2, wake, FALSE, INFINITE) != WAIT_OBJECT_0) {
                // The read must finish cancelling before its OVERLAPPED goes.
                CancelIoEx(pipe_, &ov);
                GetOverlappedResult(pipe_, &ov, &got, TRUE);
                break;
            }
            if (!GetOverlappedResult(pipe_, &ov, &got, FALSE)) break;
            pending.append(buf, got);
            size_t nl;
            while ((nl = pending.find('\n')) != std::string::npos) {
                std::string line = pending.substr(0, nl);
                pending.erase(0, nl + 1);
                std::lock_guard<std::mutex> lock(mutex_);
                lines_.push_back(std::move(line));
            }
        }
        std::lock_guard<std::mutex> lock(mutex_);
        closed_ = true;
    }

    std::string name_;
    std::string error_;
    HANDLE pipe_ = INVALID_HANDLE_VALUE;
    HANDLE connect_event_ = nullptr;
    HANDLE read_event_ = nullptr;
    HANDLE write_event_ = nullptr;
    HANDLE stop_event_ = nullptr;  // set by the destructor; ends read_loop
    OVERLAPPED connect_ov_{};
    std::thread reader_;
    std::mutex mutex_;
    std::deque<std::string> lines_;
    bool closed_ = false;
};

// The text the engine logged since `from` bytes into the test's log.
std::string log_since(ImGuiTestContext* ctx, size_t from) {
    const ImGuiTextBuffer& buf = ctx->TestOutput->Log.Buffer;
    const size_t size = static_cast<size_t>(buf.size());
    return from < size ? std::string(buf.c_str() + from, size - from) : std::string();
}

// Put the live test back in the state a command starts from. A failure is
// reported, not fatal: the test's status goes back to Running, as the engine
// does around teardown. An Esc held by the person at the window is not fatal
// either. The engine reads it as "abort the test", sets Abort on itself and on
// the context, and clears neither until its whole test queue is done, which
// for the live test is the end of the session. Both are cleared here, except
// when the engine is stopping (clear_abort says so).
void recover_for_next_command(ImGuiTestContext* ctx) {
    clear_abort(ctx);
    if (ctx->IsError()) ctx->TestOutput->Status = ImGuiTestStatus_Running;
}

// Run one line and build its reply; the line after it runs normally
// (recover_for_next_command).
std::string answer(ImGuiTestContext* ctx, CommandSession& session, const std::string& line) {
    // An Esc held while the app sat idle is still set from then.
    recover_for_next_command(ctx);
    const size_t log_start = static_cast<size_t>(ctx->TestOutput->Log.Buffer.size());
    CommandResult r;
    try {
        r = run_command(ctx, session, line);
    } catch (const std::exception& e) {
        r = {false, std::string("C++ exception: ") + e.what()};
    }
    recover_for_next_command(ctx);
    if (r.ok) return live::ok_line(r.text, session.timeout);
    // On a failure, run_command's text is the one-line reason (CommandResult).
    return live::fail_line(r.text, log_since(ctx, log_start), session.timeout);
}

// A seed (each of kSeedFlags) that is not a copy under the temp folder. Live
// mode is how the user's real library reaches the app, so the guard sits
// here, where hydra_uitest --live and Hydra.exe --live both pass.
bool seed_refused(const Harness& h) {
    for (const SeedFlag& s : kSeedFlags) {
        const std::string& seed = h.*s.field;
        if (!seed.empty() && !testtemp::is_under_temp(seed)) return true;
    }
    return false;
}

// The environment variable that holds a live session's first open
// (run_live). Dev only; docs/agents/ui-testing.md documents it.
constexpr const char* kHoldOpenVar = "HYDRA_UITEST_HOLD_OPEN_S";

// Start the live session's app, drawing while its library opens, for at most
// `cap`. Returns why it did not start, or "" when the library is open or the
// engine is stopping. The hello line goes out only after this, so every
// command finds the library open.
std::string start_live_session(ImGuiTestContext* ctx, std::chrono::milliseconds cap) {
    const DrawnStart started =
        start_session(ctx, /*drawing=*/true, std::chrono::duration<double>(cap).count());
    if (!started.failure.empty()) return started.failure;
    if (started.still_starting && !engine_stopping(ctx))
        return "the library did not open within " + testwait::cap_text(cap);
    return "";
}

void run_live(ImGuiTestContext* ctx) {
    Harness& h = harness(ctx);
    if (seed_refused(h)) {
        IM_ERRORF("%s", "refused: a live seed must be a copy under the temp folder");
        return;
    }

    // The session is meant to last: each command's own timeout caps it
    // instead of the engine's watchdog. Put back when the test returns.
    ImGuiTestEngineIO& eio = ImGuiTestEngine_GetIO(h.engine);
    struct Watchdog {
        ImGuiTestEngineIO& io;
        float warning = io.ConfigWatchdogWarning;
        float kill = io.ConfigWatchdogKillTest;
        ~Watchdog() {
            io.ConfigWatchdogWarning = warning;
            io.ConfigWatchdogKillTest = kill;
        }
    } restore{eio};
    eio.ConfigWatchdogWarning = FLT_MAX;
    eio.ConfigWatchdogKillTest = FLT_MAX;

    // Dev only: HYDRA_UITEST_HOLD_OPEN_S holds the session's first open at
    // the library read, after a startup frame is drawn, for at least that many
    // seconds, so a slow open can be watched and photographed. Its number is
    // read the way the timeout verb reads one.
    std::optional<OpenGate> hold;
    if (const std::optional<std::string> value = read_env(kHoldOpenVar)) {
        double seconds = 0;
        if (!parse_seconds(*value, seconds)) {
            IM_ERRORF("%s needs a number of seconds, 0 or more, and nothing else; got \"%s\"",
                      kHoldOpenVar, value->c_str());
            return;
        }
        hold.emplace(OpenHold::StartupDrawn, seconds);
    }
    // The session's start is capped like the wait for a client below.
    const std::string why = start_live_session(ctx, testwait::kUitestProcessCap);
    hold.reset();
    if (!why.empty()) {
        IM_ERRORF("%s", why.c_str());
        return;
    }
    if (ctx->IsError() || engine_stopping(ctx)) return;

    LivePipe pipe;
    if (!pipe.create(h.pipe_name)) {
        IM_ERRORF("%s", pipe.error().c_str());
        return;
    }
    // Nobody connecting is a stop like any other wait: one hydra_uitest
    // process has kUitestProcessCap to live.
    if (!wait_until(ctx, [&] { return pipe.connected(); },
                    std::chrono::duration<double>(testwait::kUitestProcessCap).count())) {
        IM_ERRORF("no client connected to %s within %s", pipe.name().c_str(),
                  testwait::cap_text(testwait::kUitestProcessCap).c_str());
        return;
    }
    pipe.start_reader();
    CommandSession session;
    session.live = true;
    if (!pipe.write(live::hello_line(h.attached ? "window" : "headless", h.temp_dir,
                                     GetCurrentProcessId(), session.timeout, h.log_path,
                                     h.crash_dump)))
        return;

    // Run each line as it comes; between lines, keep the app drawing. Ends
    // when the client leaves or sends quit, or when the engine stops (the
    // user closed the window): the engine's stop waits for this test to
    // return, and a client left attached never leaves on its own.
    for (;;) {
        if (engine_stopping(ctx)) return;
        std::string raw;
        if (pipe.pop_line(raw)) {
            // A line that is no command still gets its reply: one per line.
            std::string line;
            const std::string reply = command_line(raw, line) ? answer(ctx, session, line)
                                                              : live::ok_line("", session.timeout);
            // A command the stop cut short gets no reply: what it says would
            // be about the cut, not the app. The client sees the pipe close.
            if (engine_stopping(ctx)) return;
            if (!pipe.write(reply) || session.quit) return;
            continue;
        }
        if (pipe.finished()) return;
        idle_frame(ctx);
    }
}

// ---------------------------------------------------------------------------
// The item verbs' guards (item_ref and the open verb in uitest_commands.cpp),
// driven the way the live channel drives them: through run_command with a
// live session, so a refusal comes back as its reason.

// The corpus song the guard tests open and click.
constexpr const char* kSong = "Burnout";

// What the item verbs say when a ref names kSong's row on the unfiltered
// library (library_scroll_refusal in uitest_commands.cpp).
constexpr const char* kRowRefusal =
    "refused: \"Burnout\" is a library row's title and the search box is empty, so finding "
    "it would scroll the whole library; use \"open Burnout\", or type into **/##search first";

// A live session on the scanned corpus, ref on //Hydra.
CommandSession scanned_session(ImGuiTestContext* ctx) {
    start_session(ctx);
    scan_library(ctx);
    ctx->SetRef("//Hydra");
    CommandSession session;
    session.live = true;
    return session;
}

void test_command_open(ImGuiTestContext* ctx) {
    Harness& h = harness(ctx);
    CommandSession session = scanned_session(ctx);
    if (ctx->IsError()) return;
    const CommandResult r = run_command(ctx, session, std::string("open ") + kSong);
    IM_CHECK_STR_EQ_NO_RET(r.text.c_str(), "");
    IM_CHECK_NO_RET(r.ok);
    IM_CHECK_NO_RET(h.app->details_open());
    IM_CHECK_NO_RET(h.app->open_song_entry() && h.app->open_song_entry()->title == kSong);
    IM_CHECK_STR_EQ_NO_RET(ctx->RefStr, "//Hydra");
}

void test_command_open_unknown(ImGuiTestContext* ctx) {
    Harness& h = harness(ctx);
    CommandSession session = scanned_session(ctx);
    if (ctx->IsError()) return;
    const CommandResult r = run_command(ctx, session, "open Zzq No Such Song");
    IM_CHECK_NO_RET(!r.ok);
    if (ctx->IsError()) return;
    IM_CHECK_STR_EQ_NO_RET(r.text.c_str(),
                    "no row titled \"Zzq No Such Song\" after searching \"Zzq No Such Song\": "
                    "the search shows 0 rows");
    IM_CHECK_NO_RET(!h.app->details_open());
}

// A live session on one corpus chart copied into two folders beside a second
// chart, the library test_library_twin_rows builds, ref on //Hydra. `title`
// is the title the two copies share, `other` the second chart's. The second
// chart's title sorts above the copies', so it is row 0 of the whole list and
// the copies are rows 1 and 2; once a search for the shared title applies it
// drops out and they move up to rows 0 and 1. A row picked by its place in the
// list read before the search applied is therefore the wrong one. With
// `twin_open`, the copy lower in view order is open, so the list holds its
// row in place when the search changes (list_scroll.cpp).
struct TwinSession {
    CommandSession session;
    std::string title;
    std::string other;
};

std::optional<TwinSession> twin_session(ImGuiTestContext* ctx, const char* folder, bool twin_open) {
    namespace fs = std::filesystem;
    Harness& h = harness(ctx);
    start_session(ctx);
    const fs::path tier = fs::u8path(corpus::root()) / "common" / "IB24" / "T1";
    const fs::path songs = fs::u8path(h.temp_dir) / folder;
    fs::remove_all(songs);
    fs::create_directories(songs);
    const fs::path twin = tier / "Allister - Overrated";
    fs::copy(twin, songs / "a", fs::copy_options::recursive);
    fs::copy(twin, songs / "b", fs::copy_options::recursive);
    fs::copy(tier / "Evans Blue - Beg [highfine]", songs / "other", fs::copy_options::recursive);
    h.app->settings.chartfolders = {songs.u8string()};
    scan_library(ctx);
    if (ctx->IsError()) return std::nullopt;
    IM_CHECK_RETV(h.app->library_shown_count() == 3, std::nullopt);
    TwinSession t;
    hydra::store::ChartHash twin_md5;
    for (size_t i = 0; i < 3; ++i)
        for (size_t j = i + 1; j < 3; ++j)
            if (h.app->library_row_at(i).entry.md5 == h.app->library_row_at(j).entry.md5)
                twin_md5 = h.app->library_row_at(i).entry.md5;
    IM_CHECK_RETV(!twin_md5.empty(), std::nullopt);
    for (size_t i = 0; i < 3; ++i) {
        const hydra::ui::LibraryRow& row = h.app->library_row_at(i);
        (row.entry.md5 == twin_md5 ? t.title : t.other) = row.title;
    }
    IM_CHECK_RETV(t.title != t.other, std::nullopt);
    // The stale-list test needs the other chart above the copies.
    IM_CHECK_RETV(h.app->library_row_at(0).title == t.other, std::nullopt);
    if (twin_open) {
        // The copy lower in view order, so the row an open must pick is not
        // the one already open.
        std::optional<size_t> lower;
        for (size_t i = 0; i < 3; ++i)
            if (h.app->library_row_at(i).entry.md5 == twin_md5) lower = i;
        IM_CHECK_RETV(lower.has_value(), std::nullopt);
        const std::string notespath = h.app->library_row_at(*lower).entry.notespath;
        std::optional<hydra::store::ChartLibraryEntry> entry;
        for (const hydra::store::ChartLibraryEntry& copy : h.app->store->list_chart_library_copies(twin_md5))
            if (copy.notespath == notespath) entry = copy;
        IM_CHECK_RETV(entry.has_value(), std::nullopt);
        h.app->select(*entry, hydra::ui::SelectionSource::Click);
        ctx->Yield(3);
        IM_CHECK_RETV(h.app->details_open(), std::nullopt);
        IM_CHECK_RETV(h.app->open_song_entry() && h.app->open_song_entry()->notespath == notespath, std::nullopt);
    }
    ctx->SetRef("//Hydra");
    t.session.live = true;
    return t;
}

// The first shown row titled `title`, in view order.
std::optional<size_t> first_titled(const Harness& h, const std::string& title) {
    for (size_t i = 0; i < h.app->library_shown_count(); ++i)
        if (h.app->library_row_at(i).title == title) return i;
    return std::nullopt;
}

// An open typed while the box still holds back the last edit (its throttle,
// library_table.cpp) picks its row only from the list the typed title
// shows: when it returns, that search is applied and the open song is the
// first row titled so in view order. The search is cleared first, so the
// list it could read too early shows every row, both copies included.
void run_open_stale_list(ImGuiTestContext* ctx, bool twin_open) {
    Harness& h = harness(ctx);
    std::optional<TwinSession> t = twin_session(ctx, "open_stale_list", twin_open);
    if (!t || ctx->IsError()) return;
    CommandResult r = run_command(ctx, t->session, "type **/##search | " + t->other);
    IM_CHECK_NO_RET(r.ok);
    if (ctx->IsError()) return;
    r = run_command(ctx, t->session, "type **/##search |");
    IM_CHECK_NO_RET(r.ok);
    // The reply is not checked here: naming the row is the next test's.
    if (ctx->IsError()) return;
    run_command(ctx, t->session, "open " + t->title);
    IM_CHECK_STR_EQ_NO_RET(h.app->search.c_str(), t->title.c_str());
    const std::optional<size_t> first = first_titled(h, t->title);
    IM_CHECK_RETV(first.has_value(), );
    IM_CHECK_NO_RET(h.app->open_song_entry() &&
             h.app->open_song_entry()->notespath == h.app->library_row_at(*first).entry.notespath);
}

void test_command_open_stale_list(ImGuiTestContext* ctx) { run_open_stale_list(ctx, false); }
void test_command_open_stale_list_song_open(ImGuiTestContext* ctx) { run_open_stale_list(ctx, true); }

// An open of a title two rows share opens the first of them in view order,
// and its reply's first line names that row: its place among the matches,
// its artist and charter as the table shows them, and its chart folder, the
// one thing the two copies differ in.
void run_open_shared_title(ImGuiTestContext* ctx, bool twin_open) {
    Harness& h = harness(ctx);
    std::optional<TwinSession> t = twin_session(ctx, "open_shared_title", twin_open);
    if (!t || ctx->IsError()) return;
    const CommandResult r = run_command(ctx, t->session, "open " + t->title);
    IM_CHECK_NO_RET(r.ok);
    IM_CHECK_STR_EQ_NO_RET(h.app->search.c_str(), t->title.c_str());
    IM_CHECK_EQ_NO_RET(h.app->library_shown_count(), size_t{2});
    if (h.app->library_shown_count() != 2) return;
    const hydra::ui::LibraryRow& opened = h.app->library_row_at(0);
    const hydra::ui::LibraryRow& other_copy = h.app->library_row_at(1);
    IM_CHECK_RETV(opened.title == t->title && other_copy.title == t->title, );
    IM_CHECK_NO_RET(h.app->open_song_entry() && h.app->open_song_entry()->notespath == opened.entry.notespath);
    const std::string head = "opened row 1 of 2 titled \"" + t->title + "\": " +
                             hydra::ui::library_cell_text(opened, hydra::ui::kColumnArtist) +
                             ", charted by " +
                             hydra::ui::library_cell_text(opened, hydra::ui::kColumnCharter) + ", ";
    IM_CHECK_STR_EQ_NO_RET(r.text.substr(0, head.size()).c_str(), head.c_str());
    // One line, ending in the opened copy's folder, not the other copy's.
    const std::string folder = hydra::parent_folder(opened.entry.notespath);
    IM_CHECK_NO_RET(folder != hydra::parent_folder(other_copy.entry.notespath));
    IM_CHECK_STR_EQ_NO_RET(r.text.c_str(), (head + folder + "\n").c_str());
}

void test_command_open_shared_title(ImGuiTestContext* ctx) { run_open_shared_title(ctx, false); }
void test_command_open_shared_title_song_open(ImGuiTestContext* ctx) {
    run_open_shared_title(ctx, true);
}

void test_command_row_click_refused(ImGuiTestContext* ctx) {
    Harness& h = harness(ctx);
    CommandSession session = scanned_session(ctx);
    if (ctx->IsError()) return;
    IM_CHECK_NO_RET(h.app->search.empty());
    // Both the wildcard ref and the bare one, which would be retried as it.
    if (ctx->IsError()) return;
    for (const char* line : {"click **/Burnout", "click Burnout", "check **/Burnout"}) {
        const CommandResult r = run_command(ctx, session, line);
        IM_CHECK_NO_RET(!r.ok);
        IM_CHECK_STR_EQ_NO_RET(r.text.c_str(), kRowRefusal);
        if (ctx->IsError()) return;
    }
    IM_CHECK_NO_RET(!h.app->open_song_entry());
}

void test_command_row_click_after_search(ImGuiTestContext* ctx) {
    Harness& h = harness(ctx);
    CommandSession session = scanned_session(ctx);
    if (ctx->IsError()) return;
    CommandResult r = run_command(ctx, session, "type **/##search | burnout");
    IM_CHECK_NO_RET(r.ok);
    if (ctx->IsError()) return;
    r = run_command(ctx, session, "click **/Burnout");
    IM_CHECK_STR_EQ_NO_RET(r.text.c_str(), "");
    IM_CHECK_NO_RET(r.ok);
    if (ctx->IsError()) return;
    ctx->Yield(3);
    IM_CHECK_NO_RET(h.app->open_song_entry() && h.app->open_song_entry()->title == kSong);
}

// An absolute ref to a row is held to the same guard as a wildcard one. The
// ref is the row's own path (library_row_ref), so after a search it finds the
// row.
void test_library_scroll_guard_absolute_ref(ImGuiTestContext* ctx) {
    Harness& h = harness(ctx);
    CommandSession session = scanned_session(ctx);
    if (ctx->IsError()) return;
    IM_CHECK_NO_RET(h.app->search.empty());
    const std::vector<hydra::ui::LibraryRow>& rows = h.app->library.rows();
    size_t index = 0;
    while (index < rows.size() &&
           hydra::ui::library_cell_text(rows[index], hydra::ui::kColumnTitle) != kSong)
        ++index;
    IM_CHECK_RETV(index < rows.size(), );
    const std::string ref = library_row_ref(*h.app, index);
    IM_CHECK_RETV(!ref.empty(), );
    const std::string click = "click " + ref;

    if (ctx->IsError()) return;
    CommandResult r = run_command(ctx, session, click);
    IM_CHECK_NO_RET(!r.ok);
    IM_CHECK_STR_EQ_NO_RET(r.text.c_str(), kRowRefusal);
    if (ctx->IsError()) return;
    IM_CHECK_NO_RET(!h.app->open_song_entry());

    if (ctx->IsError()) return;
    r = run_command(ctx, session, "type **/##search | burnout");
    IM_CHECK_NO_RET(r.ok);
    if (ctx->IsError()) return;
    r = run_command(ctx, session, click);
    IM_CHECK_STR_EQ_NO_RET(r.text.c_str(), "");
    IM_CHECK_NO_RET(r.ok);
    if (ctx->IsError()) return;
    ctx->Yield(3);
    IM_CHECK_NO_RET(h.app->open_song_entry() && h.app->open_song_entry()->title == kSong);
}

// The key verb refuses the keys that scroll the focused library by a page or
// to an end while the search box is empty. It reads the focused window, so
// the same key goes through on a filtered library or in another window, and
// a key that moves one row goes through too.
void test_library_scroll_guard_keys(ImGuiTestContext* ctx) {
    Harness& h = harness(ctx);
    CommandSession session = scanned_session(ctx);
    if (ctx->IsError()) return;
    IM_CHECK_NO_RET(h.app->search.empty());
    ImGuiWindow* list = window_named("##librarytable");
    IM_CHECK_RETV(list != nullptr, );
    if (ctx->IsError()) return;
    ctx->WindowFocus(list->ID);

    CommandResult r = run_command(ctx, session, "key PageDown");
    IM_CHECK_NO_RET(!r.ok);
    IM_CHECK_STR_EQ_NO_RET(r.text.c_str(),
                    "refused: PageDown would scroll the whole library and the search box is "
                    "empty; type into **/##search first, or ask the user");
    if (ctx->IsError()) return;
    r = run_command(ctx, session, "key Down");
    IM_CHECK_STR_EQ_NO_RET(r.text.c_str(), "");
    IM_CHECK_NO_RET(r.ok);

    if (ctx->IsError()) return;
    r = run_command(ctx, session, "type **/##search | burnout");
    IM_CHECK_NO_RET(r.ok);
    if (ctx->IsError()) return;
    ctx->WindowFocus(list->ID);
    r = run_command(ctx, session, "key PageDown");
    IM_CHECK_STR_EQ_NO_RET(r.text.c_str(), "");
    IM_CHECK_NO_RET(r.ok);

    if (ctx->IsError()) return;
    r = run_command(ctx, session, "type **/##search |");
    IM_CHECK_NO_RET(r.ok);
    IM_CHECK_NO_RET(h.app->search.empty());
    h.app->show_path_report();
    if (ctx->IsError()) return;
    ctx->Yield(3);
    ImGuiWindow* report = window_named("###pathreport");
    IM_CHECK_RETV(report != nullptr, );
    ctx->WindowFocus(report->ID);
    r = run_command(ctx, session, "key PageDown");
    IM_CHECK_STR_EQ_NO_RET(r.text.c_str(), "");
    IM_CHECK_NO_RET(r.ok);
    h.app->close_path_report();
}

void test_command_bare_ref_retried(ImGuiTestContext* ctx) {
    Harness& h = harness(ctx);
    CommandSession session = scanned_session(ctx);
    if (ctx->IsError()) return;
    const CommandResult r = run_command(ctx, session, "type ##search | burnout");
    IM_CHECK_NO_RET(r.ok);
    IM_CHECK_STR_EQ_NO_RET(r.text.c_str(), "used ref **/##search\n");
    IM_CHECK_STR_EQ_NO_RET(h.app->search.c_str(), "burnout");
}

void test_command_bare_ref_missing(ImGuiTestContext* ctx) {
    CommandSession session = scanned_session(ctx);
    if (ctx->IsError()) return;
    const CommandResult r = run_command(ctx, session, "click Zzq No Such Widget");
    const bool failed_by_engine = ctx->IsError();
    // The engine's failure is the expected result here, not the test's.
    recover_for_next_command(ctx);
    IM_CHECK_NO_RET(!r.ok);
    IM_CHECK_NO_RET(failed_by_engine);
    IM_CHECK_STR_EQ_NO_RET(r.text.c_str(), "failed: click Zzq No Such Widget");
}

// The Analysis settings panel draws a "-" button for each of its number
// inputs, so a bare "-" under the panel matches several widgets and the retry
// as "**/-" must be refused, naming them.
void test_command_bare_ref_ambiguous(ImGuiTestContext* ctx) {
    CommandSession session = scanned_session(ctx);
    if (ctx->IsError()) return;
    open_settings_panel(ctx);
    if (ctx->IsError()) return;
    const CommandResult r = run_command(ctx, session, "click -");
    close_settings_panel(ctx);
    IM_CHECK_NO_RET(!r.ok);
    if (ctx->IsError()) return;
    // How many "-" buttons there are follows the panel's number inputs, so the
    // count is not pinned here: the reply's own count must be two or more, and
    // the reply must name that many "-" widgets, each by its id.
    const std::string head = "refused: \"-\" matches ";
    IM_CHECK_STR_EQ_NO_RET(r.text.substr(0, head.size()).c_str(), head.c_str());
    IM_CHECK_RETV(r.text.size() > head.size() && std::isdigit(static_cast<unsigned char>(r.text[head.size()])), );
    const size_t claimed = static_cast<size_t>(std::stoull(r.text.substr(head.size())));
    const std::string one_named = "\"-\" id=0x";
    size_t listed = 0;
    for (size_t at = r.text.find(one_named); at != std::string::npos; at = r.text.find(one_named, at + 1))
        ++listed;
    IM_CHECK_NO_RET(claimed >= 2);
    IM_CHECK_EQ_NO_RET(listed, claimed);
}

// A command sent while a scan runs is answered: no dialog stands in its way.
// The scan is held, so it is still running when each reply comes; wait-idle
// then waits for it to end, with no click. It fails if the scan blocks the
// window again, or if wait-idle returns before the scan is collected.
void test_command_during_scan(ImGuiTestContext* ctx) {
    Harness& h = harness(ctx);
    CommandSession session = scanned_session(ctx);
    if (ctx->IsError()) return;
    const auto let_go = std::make_shared<std::atomic<bool>>(false);
    // Lets the held scan go on every way out of this test.
    const std::shared_ptr<void> at_end(nullptr, [let_go](void*) { *let_go = true; });
    const ScopedHook hold(hydra::ui::set_scan_hold_for_test, [let_go] {
        testwait::wait_until([&] { return let_go->load(); }, "the test to release the held scan");
    });
    CommandResult r = run_command(ctx, session, "click Scan library");
    IM_CHECK_STR_EQ_NO_RET(r.text.c_str(), "");
    IM_CHECK_NO_RET(r.ok);
    IM_CHECK_NO_RET(h.app->scan_running());
    IM_CHECK_STR_EQ_NO_RET(open_modal_note(ctx).c_str(), "");
    if (ctx->IsError()) return;
    r = run_command(ctx, session, "state");
    IM_CHECK_NO_RET(r.ok);
    IM_CHECK_NO_RET(r.text.find("scan=running") != std::string::npos);
    if (ctx->IsError()) return;
    r = run_command(ctx, session, "type **/##search | burnout");
    IM_CHECK_STR_EQ_NO_RET(r.text.c_str(), "");
    IM_CHECK_NO_RET(r.ok);
    IM_CHECK_NO_RET(h.app->scan_running());
    *let_go = true;
    if (ctx->IsError()) return;
    r = run_command(ctx, session, "wait-idle");
    IM_CHECK_STR_EQ_NO_RET(r.text.c_str(), "");
    IM_CHECK_NO_RET(r.ok);
    IM_CHECK_NO_RET(!hydra::ui::BackgroundJobsTestDoor::jobs(*h.app).held(hydra::ui::JobKind::Scan) &&
                    h.app->last_scan.has_value());
}

// The Song folders dialog blocks every click and key outside it until it is
// closed. The replies name it.
void test_command_modal_named(ImGuiTestContext* ctx) {
    CommandSession session = scanned_session(ctx);
    if (ctx->IsError()) return;
    CommandResult r = run_command(ctx, session, "click Manage folders... (1)");
    IM_CHECK_NO_RET(r.ok);
    if (ctx->IsError()) return;
    ctx->Yield(2);
    const std::string title = std::string("\"") + hydra::ui::detail::kFoldersModalId + "\"";
    const std::string note = open_modal_note(ctx);
    IM_CHECK_NO_RET(note.find(title) != std::string::npos);
    IM_CHECK_NO_RET(note.find("Close") != std::string::npos);

    if (ctx->IsError()) return;
    r = run_command(ctx, session, "wait-idle");
    IM_CHECK_NO_RET(r.ok);
    IM_CHECK_STR_EQ_NO_RET(r.text.c_str(), (note + "\n").c_str());

    if (ctx->IsError()) return;
    r = run_command(ctx, session, "dump");
    // First, not just somewhere: a full dump runs to hundreds of lines, and
    // the MCP helper cuts a long reply from the end (cap_reply).
    const std::string first = r.text.substr(0, r.text.find('\n'));
    const std::string head = "window " + title + " ";
    IM_CHECK_STR_EQ_NO_RET(first.substr(0, head.size()).c_str(), head.c_str());
    IM_CHECK_NO_RET(first.find(" popup") != std::string::npos);
    IM_CHECK_NO_RET(r.text.find("\"Close\"") != std::string::npos);

    if (ctx->IsError()) return;
    r = run_command(ctx, session, "type **/##search | x");
    const bool failed_by_engine = ctx->IsError();
    recover_for_next_command(ctx);
    IM_CHECK_NO_RET(!r.ok);
    IM_CHECK_NO_RET(failed_by_engine);
    IM_CHECK_STR_EQ_NO_RET(r.text.c_str(), ("failed: type **/##search | x\n" + note).c_str());

    // The dump again, after the failed command: the failure must not hide it.
    if (ctx->IsError()) return;
    r = run_command(ctx, session, "dump");
    IM_CHECK_NO_RET(r.text.find("window " + title) != std::string::npos);
    IM_CHECK_NO_RET(r.text.find("\"Close\"") != std::string::npos);

    if (ctx->IsError()) return;
    r = run_command(ctx, session, "click //Song folders/Close");
    IM_CHECK_NO_RET(r.ok);
    if (ctx->IsError()) return;
    ctx->Yield(2);
    IM_CHECK_STR_EQ_NO_RET(open_modal_note(ctx).c_str(), "");
    if (ctx->IsError()) return;
    r = run_command(ctx, session, "type **/##search | x");
    IM_CHECK_NO_RET(r.ok);
    IM_CHECK_STR_EQ_NO_RET(r.text.c_str(), "");
}

// A wait-text that times out names the timeout as it was given, and keeps a
// long text whole, ending included.
void test_command_wait_text_reply(ImGuiTestContext* ctx) {
    start_session(ctx);
    CommandSession session;
    session.live = true;
    CommandResult r = run_command(ctx, session, "timeout 0.4");
    IM_CHECK_NO_RET(r.ok);
    if (ctx->IsError()) return;
    r = run_command(ctx, session, "wait-text Zzq never on screen");
    IM_CHECK_NO_RET(!r.ok);
    IM_CHECK_STR_EQ_NO_RET(r.text.c_str(), "\"Zzq never on screen\" did not appear within 0.4 s");
    const std::string long_text(1500, 'x');
    if (ctx->IsError()) return;
    r = run_command(ctx, session, "wait-text " + long_text);
    IM_CHECK_NO_RET(!r.ok);
    IM_CHECK_STR_EQ_NO_RET(r.text.c_str(),
                    ("\"" + long_text + "\" did not appear within 0.4 s").c_str());
}

// ---------------------------------------------------------------------------
// A live reset while the store opens. An OpenGate holds the open on its
// worker thread, so the tests see what a slow library shows.

// Whether the state verb's text says the store is `word` ("ready",
// "opening"), in state_text's own line.
bool store_state_is(ImGuiTestContext* ctx, CommandSession& session, const std::string& word) {
    const CommandResult r = run_command(ctx, session, "state");
    return r.ok && r.text.find("store=" + word + "\n") != std::string::npos;
}

// The frames keep coming while a live reset waits for the store. The gate
// lets the open go only once a frame with the startup screen's words is drawn
// (OpenHold::StartupDrawn), so a reset that blocks never gets past it.
void test_live_reset_draws_while_opening(ImGuiTestContext* ctx) {
    start_session(ctx);
    if (ctx->IsError()) return;
    CommandSession session;
    session.live = true;
    OpenGate gate(OpenHold::StartupDrawn);
    const CommandResult r = run_command(ctx, session, "reset");
    IM_CHECK_STR_EQ_NO_RET(r.text.c_str(), "");
    IM_CHECK_NO_RET(r.ok);
    IM_CHECK_NO_RET(gate.started() > 0);
    if (ctx->IsError()) return;
    IM_CHECK_NO_RET(store_state_is(ctx, session, "ready"));
}

// A live reset never outlasts the timeout in force. Past it, the reply says
// the library is still opening; the open goes on, and wait-idle waits for it.
void test_live_reset_open_outlasts_timeout(ImGuiTestContext* ctx) {
    start_session(ctx);
    if (ctx->IsError()) return;
    CommandSession session;
    session.live = true;
    CommandResult r = run_command(ctx, session, "timeout 0.4");
    IM_CHECK_NO_RET(r.ok);
    OpenGate gate(OpenHold::LibraryRead);
    if (ctx->IsError()) return;
    r = run_command(ctx, session, "reset");
    IM_CHECK_NO_RET(!r.ok);
    IM_CHECK_STR_EQ_NO_RET(r.text.c_str(), "the library was still opening after 0.4 s; use wait-idle");
    if (ctx->IsError()) return;
    IM_CHECK_NO_RET(store_state_is(ctx, session, "opening"));

    gate.open();
    session.timeout = CommandSession{}.timeout;
    if (ctx->IsError()) return;
    r = run_command(ctx, session, "wait-idle");
    IM_CHECK_STR_EQ_NO_RET(r.text.c_str(), "");
    IM_CHECK_NO_RET(r.ok);
    if (ctx->IsError()) return;
    IM_CHECK_NO_RET(store_state_is(ctx, session, "ready"));
}

// A file of junk bytes where the database should be, so the store's open
// fails. The same bytes as write_junk_db (tests/db_file_util.h), which this
// runner cannot include: that header needs doctest.
std::string write_junk_library(const Harness& h) {
    const std::string path = h.temp_dir + "\\junk_library.db";
    std::ofstream f(hydra::os_path(path), std::ios::binary | std::ios::trunc);
    f << std::string(4096, 'x');
    return f ? path : "";
}

// A failed open reads the same from the live reset, which waits by drawing,
// and from the reset a script runs, which blocks: one function words it.
void test_live_reset_open_failed(ImGuiTestContext* ctx) {
    Harness& h = harness(ctx);
    start_session(ctx);
    if (ctx->IsError()) return;
    const std::string junk = write_junk_library(h);
    IM_CHECK_RETV(!junk.empty(), );
    const std::string seed_before = h.seed_db;
    h.seed_db = junk;

    CommandSession live;
    live.live = true;
    const CommandResult live_reply = run_command(ctx, live, "reset");
    // A failure the script's reset records is the expected result here, not
    // the test's.
    recover_for_next_command(ctx);
    const size_t log_start = static_cast<size_t>(ctx->TestOutput->Log.Buffer.size());
    CommandSession script;
    const CommandResult script_reply = run_command(ctx, script, "reset");
    const bool script_failed = ctx->IsError();
    const std::string script_log = log_since(ctx, log_start);
    recover_for_next_command(ctx);
    h.seed_db = seed_before;

    const char* sentence = "The scratch library did not open";
    IM_CHECK_NO_RET(!live_reply.ok);
    IM_CHECK_NO_RET(live_reply.text.find(sentence) != std::string::npos);
    IM_CHECK_NO_RET(!script_reply.ok);
    IM_CHECK_NO_RET(script_failed);
    IM_CHECK_NO_RET(script_log.find(sentence) != std::string::npos);
}

// A file's bytes, or none when it cannot be opened.
std::optional<std::string> bytes_of_file(const std::string& path) {
    std::ifstream f(hydra::os_path(path), std::ios::binary);
    if (!f) return std::nullopt;
    return std::string(std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>());
}

// Stage Tour's seeds reach the app as Clone Hero's do: reset_app copies the
// database (with its -wal) and the settings into the scratch paths the app
// reads, and leaves each seed as it was. A window session hands Hydra.exe its
// snapshot's Stage Tour files this way. It fails if a Stage Tour seed is not
// copied, is copied somewhere the app does not read, or is changed.
void test_stagetour_seeds_copied(ImGuiTestContext* ctx) {
    Harness& h = harness(ctx);
    const std::string db = hydra::join_folder(h.temp_dir, "seed_stagetour.db");
    const std::string ini = hydra::join_folder(h.temp_dir, "seed_stagetour_settings.ini");
    {
        std::ofstream f(hydra::os_path(db), std::ios::binary | std::ios::trunc);
        f << "stage tour library";
        std::ofstream w(hydra::os_path(db + "-wal"), std::ios::binary | std::ios::trunc);
        w << "stage tour log";
    }
    IM_CHECK_RETV(hydra::app::Settings{}.save_file(ini, hydra::app::GameMode::StageTour), );
    const std::optional<std::string> db_bytes = bytes_of_file(db);
    const std::optional<std::string> wal_bytes = bytes_of_file(db + "-wal");
    const std::optional<std::string> ini_bytes = bytes_of_file(ini);
    IM_CHECK_RETV(db_bytes && wal_bytes && ini_bytes && !ini_bytes->empty(), );

    h.seed_stagetour_db = db;
    h.seed_stagetour_ini = ini;
    reset_app(h);
    h.seed_stagetour_db.clear();
    h.seed_stagetour_ini.clear();

    // The app reads Stage Tour's files at the harness's scratch paths.
    IM_CHECK_STR_EQ_NO_RET(hydra::app::db_path(hydra::app::GameMode::StageTour).c_str(),
                           h.stagetour_db_path.c_str());
    IM_CHECK_STR_EQ_NO_RET(hydra::app::ini_path(hydra::app::GameMode::StageTour).c_str(),
                           h.stagetour_ini_path.c_str());
    IM_CHECK_NO_RET(bytes_of_file(h.stagetour_db_path) == db_bytes);
    IM_CHECK_NO_RET(bytes_of_file(h.stagetour_db_path + "-wal") == wal_bytes);
    IM_CHECK_NO_RET(bytes_of_file(h.stagetour_ini_path) == ini_bytes);
    // Each seed is only read.
    IM_CHECK_NO_RET(bytes_of_file(db) == db_bytes);
    IM_CHECK_NO_RET(bytes_of_file(ini) == ini_bytes);

    // With no seed, the next reset starts them absent again.
    reset_app(h);
    IM_CHECK_NO_RET(!bytes_of_file(h.stagetour_db_path).has_value());
    IM_CHECK_NO_RET(!bytes_of_file(h.stagetour_ini_path).has_value());
}

// The live test's guard covers every seed flag: a Stage Tour seed that is not
// a copy under the temp folder is refused like a Clone Hero one, and
// seed_problem names a missing Stage Tour seed by its kind. The path outside
// temp is the exe's own folder, where the user's Hydra keeps its files. It
// fails if a Stage Tour seed outside temp gets through, or one under temp is
// refused.
void test_live_refuses_stagetour_seed_outside_temp(ImGuiTestContext* ctx) {
    Harness& h = harness(ctx);
    const std::string outside_db = hydra::join_folder(hydra::app::exe_dir(), "hydra_stagetour.db");
    const std::string outside_ini =
        hydra::join_folder(hydra::app::exe_dir(), "hydra_stagetour_settings.ini");
    const std::string inside = hydra::join_folder(h.temp_dir, "seed_stagetour.db");
    IM_CHECK_RETV(!testtemp::is_under_temp(outside_db), );
    IM_CHECK_RETV(testtemp::is_under_temp(inside), );

    IM_CHECK_NO_RET(!seed_refused(h));
    h.seed_stagetour_db = outside_db;
    IM_CHECK_NO_RET(seed_refused(h));
    h.seed_stagetour_db = inside;
    IM_CHECK_NO_RET(!seed_refused(h));
    h.seed_stagetour_db.clear();
    h.seed_stagetour_ini = outside_ini;
    IM_CHECK_NO_RET(seed_refused(h));
    h.seed_stagetour_ini.clear();

    const std::string missing = hydra::join_folder(h.temp_dir, "no such seed");
    IM_CHECK_NO_RET(seed_problem("--stagetour-db", missing).find("is not a database file") !=
                    std::string::npos);
    IM_CHECK_NO_RET(seed_problem("--stagetour-ini", missing).find("is not a settings file") !=
                    std::string::npos);
}

// The checked-in tests' reset still blocks: when it returns the store is open
// and no frame of the new app has been drawn, so a test can set a gate before
// the app's first frame. The first reset drops any Preview a test before left
// open, whose close draws a frame of its own.
void test_reset_app_blocks(ImGuiTestContext* ctx) {
    Harness& h = harness(ctx);
    reset_app(h);
    if (ctx->IsError()) return;
    const int frame_before = ImGui::GetFrameCount();
    reset_app(h);
    IM_CHECK_NO_RET(h.app->store_ready());
    IM_CHECK_EQ_NO_RET(ImGui::GetFrameCount(), frame_before);
}

// A live session's start gives up at the cap it is given, with a reason.
// run_live gives it testwait::kUitestProcessCap.
void test_live_start_gives_up_at_cap(ImGuiTestContext* ctx) {
    OpenGate gate(OpenHold::LibraryRead);
    const std::string why = start_live_session(ctx, std::chrono::milliseconds(400));
    IM_CHECK_NO_RET(why.find("the library did not open within") != std::string::npos);
    IM_CHECK_NO_RET(!harness(ctx).app->store_ready());
}

}  // namespace

const std::vector<TestEntry>& command_tests() {
    static const std::vector<TestEntry> entries = {
        {"command-bare-ref-ambiguous", test_command_bare_ref_ambiguous},
        {"command-open", test_command_open},
        {"command-open-unknown", test_command_open_unknown},
        {"command-open-stale-list", test_command_open_stale_list},
        {"command-open-stale-list-song-open", test_command_open_stale_list_song_open},
        {"command-open-shared-title", test_command_open_shared_title},
        {"command-open-shared-title-song-open", test_command_open_shared_title_song_open},
        {"command-row-click-refused", test_command_row_click_refused},
        {"command-row-click-after-search", test_command_row_click_after_search},
        {"library-scroll-guard-absolute-ref", test_library_scroll_guard_absolute_ref},
        {"library-scroll-guard-keys", test_library_scroll_guard_keys},
        {"command-bare-ref-retried", test_command_bare_ref_retried},
        {"command-bare-ref-missing", test_command_bare_ref_missing},
        {"command-during-scan", test_command_during_scan},
        {"command-modal-named", test_command_modal_named},
        {"command-wait-text-reply", test_command_wait_text_reply},
        {"live-reset-draws-while-opening", test_live_reset_draws_while_opening},
        {"live-reset-open-outlasts-timeout", test_live_reset_open_outlasts_timeout},
        {"live-reset-open-failed", test_live_reset_open_failed},
        {"reset-app-blocks", test_reset_app_blocks},
        {"stagetour-seeds-copied", test_stagetour_seeds_copied},
        {"live-refuses-stagetour-seed-outside-temp", test_live_refuses_stagetour_seed_outside_temp},
        {"live-start-gives-up-at-cap", test_live_start_gives_up_at_cap},
    };
    return entries;
}

void register_live_test(Harness& h) {
    h.live = true;
    register_test(h, "live", run_live);
}

}  // namespace uitest
