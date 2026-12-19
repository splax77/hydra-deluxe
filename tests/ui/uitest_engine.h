// The app-free half of the headless GUI runner (docs/agents/ui-testing.md).
//
// Runs a program's real ImGui UI with no window: a WARP (software) D3D11
// device, an offscreen render target, and the Dear ImGui Test Engine
// injecting input. It reads back the text on screen and the widget tree, and
// runs the command verbs (uitest_commands.h). Nothing here knows Hydra's
// window: the program reaches it through the hooks in EngineHooks. Hydra's
// own runner (uitest_harness.h) supplies them from its AppState.

#ifndef HYDRA_TESTS_UI_UITEST_ENGINE_H
#define HYDRA_TESTS_UI_UITEST_ENGINE_H

#include <cstdio>
#include <functional>
#include <optional>
#include <string>
#include <vector>

// The Windows headers first: they define a Yield() macro that the test
// engine's headers, included after them, undefine.
#include <d3d11.h>
#include <dxgi.h>
#include <wrl/client.h>

#include "imgui_te_context.h"
#include "imgui_te_engine.h"
#include "ui/frame_pacing.h"
#include "ui/imgui_setup.h"

namespace uitest {

// How a start that keeps drawing ended (EngineHooks::reset_drawing).
struct DrawnStart {
    // True when the program was still starting when the wait ended: its cap
    // ran out, or the engine is stopping.
    bool still_starting = false;
    // Why the program failed to start, in the program's own words, or ""
    // when it did not fail.
    std::string failure;
};

// What the engine asks the program it drives. Each hook is one place the
// command verbs or frame() reach the program; an empty hook answers as a
// program with nothing of that kind would (see each).
struct EngineHooks {
    // Draw the program's UI for one frame. frame() calls it between
    // ImGui::NewFrame and ImGui::Render, inside the FrameText capture.
    // Empty: nothing is drawn.
    std::function<void()> draw_frame;
    // Called once for each frame frame() draws, after the FrameText capture
    // has ended, so frame_text holds that whole frame. A test that must see
    // every frame, and not one frame per poll, reads it here. Attached mode
    // draws its own frames and never calls it. Empty: nothing is called.
    std::function<void()> frame_drawn;
    // True while any background work the program runs is still going; the
    // wait-idle verb waits for false. Empty: never busy.
    std::function<bool()> jobs_busy;
    // The state verb's text: whole lines, each ending in a newline.
    // Empty: the verb prints nothing.
    std::function<std::string()> state_text;
    // A fresh program, as a session starts and the reset verb asks.
    // Empty: nothing is reset.
    std::function<void()> reset;
    // The same fresh program, for a live session: frames keep coming while
    // it starts, for at most `seconds`, instead of a wait that blocks them.
    // Empty: reset is used, and the start reads as done.
    std::function<DrawnStart(ImGuiTestContext* ctx, double seconds)> reset_drawing;
    // True when finding a widget labelled `label` by a wildcard lookup would
    // scroll a long list to reach it (in Hydra: the search box is empty and
    // the label is a library row's title). The item verbs refuse such a
    // lookup, and an absolute ref to such a label too. Empty: never.
    std::function<bool(const std::string& label)> is_library_row_title;
    // True when the library list shows every row, so a key that pages it or
    // jumps to an end can scroll it whole (in Hydra: the search box is
    // empty). The key verb refuses such a key while that list is focused.
    // Empty: never.
    std::function<bool()> library_unfiltered;
    // The open verb: open the song titled `title`, waiting at most
    // `settle_seconds` for it to settle. Returns the plain reason it could
    // not, or "" when it opened (or an engine action failed instead, its
    // reason in the test's log). When it opened one of several songs that
    // share the title, *note (never null) names the one it opened, and is
    // empty otherwise; the verb replies with it. Empty: the verb refuses,
    // because the program has no songs to open.
    std::function<std::string(ImGuiTestContext* ctx, const std::string& title,
                              double settle_seconds, std::string* note)>
        open_song;
    // A status line visible_text adds after the drawn text, or nullopt for
    // none. Empty: none.
    std::function<std::optional<std::string>()> status_line;
    // What the program tells its frame loop (ui/frame_pacing.h), for the
    // decision frame() works out after each frame. Empty: nothing.
    std::function<hydra::ui::FrameSignals()> frame_signals;
    // Called with each frame's draw-or-wait decision, right after it is made
    // and before anything else runs, so the program still stands as the
    // decision saw it. A test that must see every decision sets it. Empty:
    // nothing is called.
    std::function<void(const hydra::ui::FrameDecision&)> frame_paced;
};

struct Engine {
    Engine() = default;
    Engine(const Engine&) = delete;
    Engine& operator=(const Engine&) = delete;
    virtual ~Engine() = default;

    // Offscreen D3D11 (WARP) + the render target ImGui draws into.
    Microsoft::WRL::ComPtr<ID3D11Device> device;
    Microsoft::WRL::ComPtr<ID3D11DeviceContext> context;
    Microsoft::WRL::ComPtr<ID3D11Texture2D> rt;
    Microsoft::WRL::ComPtr<ID3D11RenderTargetView> rtv;
    // The frame's size. Headless, init sets it to the area a maximized main
    // window draws in on this computer's screen (maximized_client_size in
    // ui/win32_window.h); attached, it follows the real window's back buffer
    // (capture_source in uitest_engine.cpp).
    int width = 0;
    int height = 0;

    // The scratch folder, made by init and deleted by shutdown unless
    // keep_temp is set.
    std::string temp_dir;
    std::string shots_dir;  // where `screenshot` files go (default: temp_dir)
    bool keep_temp = false;

    ImGuiTestEngine* engine = nullptr;
    // Every string ImGui drew last frame (ui/imgui_setup.h).
    hydra::ui::FrameText frame_text;
    EngineHooks hooks;
    // The program's draw-or-wait decision after the last frame. The runner
    // draws whatever it says: headless frames are never held back, and the
    // attached loop waits only once no test runs. Attached, the program's own
    // loop hands each decision to note_decision.
    hydra::ui::FrameDecision decision;
    void note_decision(const hydra::ui::FrameDecision& d) {
        decision = d;
        if (hooks.frame_paced) hooks.frame_paced(d);
    }
    hydra::ui::FramePacer pacer;  // headless only
    // The window a session starts on and the open verb returns to.
    std::string home_ref = "//Hydra";

    // Command file for the "script" test (--script).
    std::string script_path;

    // Headless: WARP device, offscreen render target, scratch folder, ImGui
    // (set up with `options`), the DX11 backend and the engine.
    bool init(const hydra::ui::ImGuiSetupOptions& options);
    void frame();     // one full ImGui frame + engine PostSwap
    void shutdown();  // stop(), then the engine, ImGui, scratch dir

    // Attached: the program already owns the window, device, and ImGui
    // context; the engine adds the scratch folder, the engine itself (at a
    // watchable speed), and captures from the swapchain. The program drives
    // the frames itself and calls ImGuiTestEngine_PostSwap after Present.
    bool init_attached(ID3D11Device* dev, ID3D11DeviceContext* ctx, IDXGISwapChain* swapchain);
    bool attached = false;
    IDXGISwapChain* swapchain = nullptr;  // attached only
    // Print [PASS]/[FAIL] (+ the log of each failure) for every test that has
    // finished since the last call; returns the failure count of all tests
    // printed so far. The runner calls it after every frame, so a crash later
    // in the run still leaves the earlier results on screen.
    int print_results(FILE* out);
    std::vector<const ImGuiTest*> printed;  // tests print_results has shown
    int printed_failures = 0;
    // The test the engine is running now, or nullptr between tests.
    const ImGuiTest* running_test() const;
    // Stop the engine. Must run before ImGui::DestroyContext; shutdown()
    // calls it too (idempotent). A program that owns more than the engine
    // (Hydra's AppState) overrides it to drop that too, after this.
    virtual void stop();
    bool stopped = false;
};

// The engine a test runs under: each test's UserData is its Engine.
inline Engine& engine_of(ImGuiTestContext* ctx) {
    return *static_cast<Engine*>(ctx->Test->UserData);
}

// Register one test under the name --test and --list use, with the engine
// as its UserData. The script test registers through it.
void register_test(Engine& e, const char* name, void (*fn)(ImGuiTestContext*));
// Register the "script" test (uitest_script.cpp), which runs e.script_path.
void register_script_test(Engine& e);
// Whether a line a script file or the live pipe handed over is a command to
// run (defined in uitest_script.cpp, the one place that decides). On true,
// `command` holds the line as run_command takes it.
bool command_line(const std::string& raw, std::string& command);

// True once the test engine is stopping, as when the app's window closed.
// The engine's stop runs the test until it returns, so any loop in a test
// that waits on something outside it must end when this holds.
bool engine_stopping(ImGuiTestContext* ctx);

// Forget an abort the engine raised on its own, such as the person at the
// window holding Esc, so the test goes on. Does nothing while the engine is
// stopping: that abort is meant.
void clear_abort(ImGuiTestContext* ctx);

// Yield frames until pred() holds or `seconds` of wall-clock pass. Jobs run
// on real threads, so the wait is wall-clock, not frame-count. Returns false
// at once when the test has already failed (ctx->IsError()) or the engine is
// stopping (engine_stopping).
bool wait_until(ImGuiTestContext* ctx, const std::function<bool()>& pred, double seconds);

// One step of that wait: a frame, then a short nap. For a loop that polls
// something wait_until's predicate cannot express; such a loop checks
// engine_stopping itself.
void idle_frame(ImGuiTestContext* ctx);

// All text ImGui drew last frame plus the program's status line
// (EngineHooks::status_line), for substring checks.
std::string visible_text(Engine& e);

// True when `s` is somewhere in visible_text.
bool on_screen(Engine& e, const std::string& s);

// True when `s` is in the text ImGui drew last frame. Unlike on_screen it
// leaves the program's status line hook out, so a message the program still
// holds but no longer draws does not count.
bool text_drawn(Engine& e, const std::string& s);

// Lays the program out `width` wide for one scope and puts the old width back
// however the test ends, so a failed check cannot leave later tests on it.
// Headless only: attached, the real window sets the width. The render target
// keeps its size, so a screenshot shows no more than that.
class DisplayWidth {
public:
    DisplayWidth(Engine& e, int width) : e_(e), saved_(e.width) { e_.width = width; }
    ~DisplayWidth() { e_.width = saved_; }
    DisplayWidth(const DisplayWidth&) = delete;
    DisplayWidth& operator=(const DisplayWidth&) = delete;

private:
    Engine& e_;
    int saved_;
};

// A window drawn last frame whose name holds `part`, or nullptr when none
// was. A part finds child windows too, whose names ImGui mangles.
ImGuiWindow* window_named(const char* part);

// Whether `row` sits wholly inside the list's visible area.
bool fully_shown(const ImGuiWindow* list, const ImRect& row);

// The widget tree (label, id, state flags, rect) of every window whose name
// holds `window_name`, or of every window when it is empty. One line per
// window and per item, each ending in a newline. With `contains`, only the
// item lines holding it are kept, each under its window's line; a window
// with no such item is left out.
std::string widget_dump(ImGuiTestContext* ctx, const std::string& window_name,
                        const std::string& contains = "");

// The one line that names the top open modal dialog and its buttons, which
// block every click and key outside it, or "" when no modal is open. No
// newline at the end. Every reply that mentions an open dialog uses it.
std::string open_modal_note(ImGuiTestContext* ctx);

// The lines of `text` that hold `part`, each ending in a newline, or a line
// saying none did. The text verb's filter.
std::string lines_holding(const std::string& text, const std::string& part);

// One item's line in widget_dump's shape, indented two spaces per `depth`.
// The one place an item line is formatted.
std::string item_line(const ImGuiTestItemInfo& it, int depth);

// Save the current frame to `file` (PNG). Returns false if the capture failed.
// The saved file's full path goes to *saved_to when the caller asks for it
// (the screenshot verb puts it in its result); otherwise it is printed.
// With `crop`, only that rectangle is saved, clamped to the frame; without
// it, the whole frame.
bool screenshot(ImGuiTestContext* ctx, const std::string& file, std::string* saved_to = nullptr,
                const ImRect* crop = nullptr);

// ---- a set of tests, each in its own process ------------------------------
// Both GUI runners (hydra_uitest, hydra_pathbuilder_uitest) run a set of
// tests through these, so --all and --jobs mean one thing in each.

// Whether a test name given on the command line picks the test called
// `test_name`: "all" picks every test, any other name only the test with
// exactly that name.
bool selects(const std::string& what, const char* test_name);

// How many test processes run at once when --jobs is not given. It is the CI
// test tooling plan's recommendation (D294, question 3). CMakeLists.txt reads
// this line to book ctest's slots for hydra_uitest, so keep its form.
constexpr int kDefaultJobs = 4;

// One test's process and the file its output goes to.
struct TestProcess {
    std::string name;
    std::string log;
    HANDLE process = nullptr;
    DWORD exit_code = 1;
    ULONGLONG started_ms = 0;  // GetTickCount64 at launch
    bool timed_out = false;    // ran past testwait::kUitestProcessCap and was killed
};

// Runs every registered test that a name in `wanted` picks (selects), each in
// its own run of this program (`--test <name>` plus `passthrough`), at most
// `jobs` at once, then prints report_processes to stdout in registration
// order. `program` names the runner in its messages. Returns what the
// runner's main returns: 0 when every test passed, 1 when any failed, 2 when
// a name picks no test.
int run_in_processes(Engine& e, const std::vector<std::string>& wanted, int jobs,
                     const std::vector<std::string>& passthrough, const char* program);

// The report of finished test processes, in the order given, appended to
// `out`: each process's log, a [FAIL] block for one that was stopped or
// printed no result line, then the "N of M passed" line. Returns how many
// failed, as their exit codes say.
int report_processes(const std::vector<TestProcess>& done, std::string& out);

// A GUI test runner's command line, read one flag at a time. Every runner's
// main reads its flags through it, so a flag's value is found one way.
class ArgReader {
public:
    // `args` as hydra::utf8_argv gives them: the program's path first.
    explicit ArgReader(std::vector<std::string> args);
    // Moves to the next flag. False once none is left.
    bool next();
    // The flag next moved to.
    const std::string& flag() const;
    // Takes the argument after the flag into `out`. False when the flag is
    // the last argument, which the runner reads as a usage error.
    bool value(std::string& out);

private:
    std::vector<std::string> args_;
    size_t at_ = 0;  // the flag's index; 0 before the first next
};

// Escape a label so it can be used as one path segment of an ImGuiTestRef
// ("**/" + escape(title)).
std::string escape_ref(const std::string& label);

// The drawn items under the current ref, child windows included, whose label
// is `label` (compared the way the engine's "**/" lookup compares: by the
// label's hash, so "text###id" matches on what follows "###"). One gather, the
// one widget_dump walks too.
std::vector<ImGuiTestItemInfo> drawn_items_labelled(ImGuiTestContext* ctx,
                                                    const std::string& label);

}  // namespace uitest

#endif  // HYDRA_TESTS_UI_UITEST_ENGINE_H
