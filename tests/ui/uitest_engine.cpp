#include "uitest_engine.h"

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <limits>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cstddef>
#include <filesystem>
#include <optional>
#include <stdexcept>
#include <thread>
#include <utility>

#include "imgui.h"
#include "imgui_impl_dx11.h"
#include "imgui_internal.h"
#include "imgui_te_context.h"
#include "imgui_te_internal.h"

#include "../temp_util.h"
#include "../wait_util.h"
#include "../warp_util.h"  // tests/ is not on the runner's include path

#include "app/allocator.h"
#include "core/winstr.h"
#include "ui/win32_window.h"  // maximized_client_size

namespace fs = std::filesystem;

namespace uitest {

namespace {

// The texture a capture reads: headless, the offscreen target; attached,
// the swapchain's back buffer. Attached, it also sets width and height to
// the back buffer's size, which follows the real window. Null when the
// back buffer can't be had.
Microsoft::WRL::ComPtr<ID3D11Texture2D> capture_source(Engine& hz) {
    Microsoft::WRL::ComPtr<ID3D11Texture2D> source = hz.rt;
    if (hz.attached) {
        source.Reset();
        if (!hz.swapchain || FAILED(hz.swapchain->GetBuffer(0, IID_PPV_ARGS(&source))))
            return nullptr;
        D3D11_TEXTURE2D_DESC sd;
        source->GetDesc(&sd);
        hz.width = (int)sd.Width;
        hz.height = (int)sd.Height;
    }
    return source;
}

// The engine's screen-capture callback: copy the requested rect of the
// capture source (R8G8B8A8) to CPU memory.
bool capture_pixels(ImGuiID /*viewport_id*/, int x, int y, int w, int h, unsigned int* pixels,
                    void* user) {
    auto& hz = *static_cast<Engine*>(user);
    Microsoft::WRL::ComPtr<ID3D11Texture2D> source = capture_source(hz);
    if (!source) return false;
    D3D11_TEXTURE2D_DESC d;
    source->GetDesc(&d);
    d.Usage = D3D11_USAGE_STAGING;
    d.BindFlags = 0;
    d.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    d.MiscFlags = 0;
    Microsoft::WRL::ComPtr<ID3D11Texture2D> staging;
    if (FAILED(hz.device->CreateTexture2D(&d, nullptr, &staging))) return false;
    hz.context->CopyResource(staging.Get(), source.Get());
    D3D11_MAPPED_SUBRESOURCE m;
    if (FAILED(hz.context->Map(staging.Get(), 0, D3D11_MAP_READ, 0, &m))) return false;
    const auto* src = static_cast<const unsigned char*>(m.pData);
    for (int row = 0; row < h; ++row) {
        int sy = y + row;
        // The bounds are the texture's own size: a test may lay the program
        // out wider than the texture (DisplayWidth), and a row ends there.
        if (sy < 0 || sy >= static_cast<int>(d.Height)) continue;
        for (int col = 0; col < w; ++col) {
            int sx = x + col;
            if (sx < 0 || sx >= static_cast<int>(d.Width)) continue;
            std::memcpy(&pixels[row * w + col], src + sy * m.RowPitch + sx * 4, 4);
        }
    }
    hz.context->Unmap(staging.Get(), 0);
    return true;
}

// The published frame clock (frame_clock). The context hooks below write it on
// the frame loop's thread; any thread reads it. A test process runs one
// engine, so one clock serves it.
std::atomic<double> g_frame_time{0.0};
// steady_clock ticks at the newest frame's start; kNoFrameYet before the first.
constexpr long long kNoFrameYet = (std::numeric_limits<long long>::min)();
std::atomic<long long> g_frame_started{kNoFrameYet};
std::atomic<bool> g_frames_ended{false};

// NewFramePre: a frame starts, which is when the frame before it finished
// drawing.
void note_frame_started(ImGuiContext*, ImGuiContextHook*) {
    g_frame_started = std::chrono::steady_clock::now().time_since_epoch().count();
}

// NewFramePost: ImGui's clock has taken this frame's step. The test engine's
// own NewFramePost hook, installed after this one, resumes the test, so a
// test always reads the clock of the frame it runs in.
void note_frame_time(ImGuiContext*, ImGuiContextHook*) {
    g_frame_time = ImGui::GetTime();
}

// RenderPost: the frame is built and not yet drawn. The test-only stall
// (Engine::frame_stall_ms) sleeps here.
void stall_frame(ImGuiContext*, ImGuiContextHook* hook) {
    const long long ms = static_cast<Engine*>(hook->UserData)->frame_stall_ms.load();
    if (ms > 0) std::this_thread::sleep_for(std::chrono::milliseconds(ms));
}

// Installs the hooks above on the current ImGui context, which both runs
// have set up before the engine.
void install_frame_hooks(Engine& e) {
    ImGuiContext* ui = ImGui::GetCurrentContext();
    const std::pair<ImGuiContextHookType, ImGuiContextHookCallback> hooks[] = {
        {ImGuiContextHookType_NewFramePre, note_frame_started},
        {ImGuiContextHookType_NewFramePost, note_frame_time},
        {ImGuiContextHookType_RenderPost, stall_frame},
    };
    for (const auto& [type, callback] : hooks) {
        ImGuiContextHook hook;
        hook.Type = type;
        hook.Callback = callback;
        hook.UserData = &e;
        e.context_hooks.push_back(ImGui::AddContextHook(ui, &hook));
    }
}

// The scratch folder.
void init_temp(Engine& e) {
    e.temp_dir = testtemp::temp_dir("uitest");
    if (e.shots_dir.empty()) e.shots_dir = e.temp_dir;
}

void init_engine(Engine& e, ImGuiTestRunSpeed speed) {
    e.engine = ImGuiTestEngine_CreateContext();
    ImGuiTestEngineIO& eio = ImGuiTestEngine_GetIO(e.engine);
    eio.ConfigRunSpeed = speed;
    eio.ConfigNoThrottle = speed == ImGuiTestRunSpeed_Fast;
    eio.ConfigFixedDeltaTime = speed == ImGuiTestRunSpeed_Fast ? 1.0f / 60.0f : 0.0f;
    eio.ConfigSavedSettings = false;
    eio.ConfigMouseDrawCursor = speed != ImGuiTestRunSpeed_Fast;
    eio.ConfigVerboseLevel = ImGuiTestVerboseLevel_Info;
    eio.ConfigVerboseLevelOnError = ImGuiTestVerboseLevel_Debug;
    eio.ConfigLogToTTY = false;  // the runner prints each failed test's log itself
    eio.ConfigWatchdogWarning = 120.0f;
    eio.ConfigWatchdogKillTest = 600.0f;  // a real analysis can take a while
    eio.ScreenCaptureFunc = capture_pixels;
    eio.ScreenCaptureUserData = &e;
    e.frame_text.enabled = true;
    install_frame_hooks(e);
}

}  // namespace

bool Engine::init_attached(ID3D11Device* dev, ID3D11DeviceContext* ctx, IDXGISwapChain* sc) {
    attached = true;
    device = dev;
    context = ctx;
    swapchain = sc;
    capture_source(*this);  // the frame's size, from the real window's back buffer
    init_temp(*this);
    init_engine(*this, ImGuiTestRunSpeed_Normal);
    return true;
}

void register_test(Engine& e, const char* name, void (*fn)(ImGuiTestContext*)) {
    ImGuiTest* t = IM_REGISTER_TEST(e.engine, "hydra", name);
    t->UserData = &e;
    t->TestFunc = fn;
}

int Engine::print_results(FILE* out) {
    ImVector<ImGuiTest*> tests;
    ImGuiTestEngine_GetTestList(engine, &tests);
    for (ImGuiTest* t : tests) {
        // Not run, still waiting, or still running: nothing to print yet.
        const ImGuiTestStatus status = t->Output.Status;
        if (status != ImGuiTestStatus_Success && status != ImGuiTestStatus_Error) continue;
        if (std::find(printed.begin(), printed.end(), t) != printed.end()) continue;
        printed.push_back(t);
        const bool ok = status == ImGuiTestStatus_Success;
        std::fprintf(out, "[%s] %s/%s\n", ok ? "PASS" : "FAIL", t->Category, t->Name);
        if (!ok) {
            ++printed_failures;
            std::fprintf(out, "---- log ----\n%s---- end ----\n", t->Output.Log.Buffer.c_str());
        }
    }
    std::fflush(out);
    return printed_failures;
}

const ImGuiTest* Engine::running_test() const {
    if (!engine || !engine->TestContext) return nullptr;
    return engine->TestContext->Test;
}

bool Engine::init(const hydra::ui::ImGuiSetupOptions& options) {
#if defined(NDEBUG) && defined(HYDRA_MIMALLOC)
    // This runner links what the program it tests links, so a link order
    // that leaves malloc on the Windows heap here does the same to the app
    // (D88). The Debug runtime is never redirected, and a build without
    // mimalloc (HYDRA_MIMALLOC in CMakeLists.txt) has no redirect to check.
    if (!hydra::app::malloc_redirected()) {
        std::fprintf(stderr, "hydra_uitest: malloc is not going to mimalloc; mimalloc.dll "
                             "must come first in the exe's imports (CMakeLists.txt)\n");
        return false;
    }
#endif
    if (!warp::make_device(device, context)) {
        std::fprintf(stderr, "hydra_uitest: could not create a WARP D3D11 device\n");
        return false;
    }
    // The frame is the area a maximized main window draws in on this
    // computer's screen, read once, here.
    const std::optional<hydra::ui::PixelSize> frame_size = hydra::ui::maximized_client_size();
    if (!frame_size) {
        std::fprintf(stderr, "hydra_uitest: could not read the size of a maximized window on this screen\n");
        return false;
    }
    width = frame_size->width;
    height = frame_size->height;
    D3D11_TEXTURE2D_DESC td{};
    td.Width = width;
    td.Height = height;
    td.MipLevels = 1;
    td.ArraySize = 1;
    td.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    td.SampleDesc.Count = 1;
    td.Usage = D3D11_USAGE_DEFAULT;
    td.BindFlags = D3D11_BIND_RENDER_TARGET;
    if (FAILED(device->CreateTexture2D(&td, nullptr, &rt)) ||
        FAILED(device->CreateRenderTargetView(rt.Get(), nullptr, &rtv))) {
        std::fprintf(stderr, "hydra_uitest: could not create the render target\n");
        return false;
    }

    init_temp(*this);

    hydra::ui::setup_imgui(options);
    ImGuiIO& io = ImGui::GetIO();
    io.DisplaySize = ImVec2((float)width, (float)height);
    io.BackendFlags |= ImGuiBackendFlags_HasMouseCursors;
    ImGui_ImplDX11_Init(device.Get(), context.Get());

    init_engine(*this, ImGuiTestRunSpeed_Fast);
    return true;
}

void Engine::frame() {
    ImGuiIO& io = ImGui::GetIO();
    io.DisplaySize = ImVec2((float)width, (float)height);
    ImGui_ImplDX11_NewFrame();
    ImGui::NewFrame();
    hydra::ui::begin_frame_text_capture(&frame_text);
    if (hooks.draw_frame) hooks.draw_frame();
    hydra::ui::end_frame_text_capture(&frame_text);
    if (hooks.frame_drawn) hooks.frame_drawn();
    ImGui::Render();
    ID3D11RenderTargetView* views[] = {rtv.Get()};
    context->OMSetRenderTargets(1, views, nullptr);
    context->ClearRenderTargetView(rtv.Get(), hydra::ui::kClearColor);
    ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
    // Nothing presents here, so nothing paces the software GPU: without a
    // flush, a long wait queues frames faster than WARP draws them and their
    // buffers pile up. The user's call is in D98 item 1.
    context->Flush();
    // A removed device makes every later texture and shader fail quietly and
    // ends in a crash several tests on, so stop the run where it happened.
    const HRESULT removed = device->GetDeviceRemovedReason();
    if (removed != S_OK) {
        const ImGuiTest* test = running_test();
        std::fprintf(stderr,
                     "hydra_uitest: the D3D device was removed (0x%08lX) during test %s\n",
                     static_cast<unsigned long>(removed), test ? test->Name : "(none)");
        std::fflush(stderr);
        std::exit(3);
    }
    pacer.frame_drawn();
    // The frames run on ImGui's made-up clock (ConfigFixedDeltaTime), so the
    // decision reads that clock too.
    note_decision(pacer.decide(
        hooks.frame_signals ? hooks.frame_signals() : hydra::ui::FrameSignals{}, ImGui::GetTime()));
    ImGuiTestEngine_PostSwap(engine);
}

void Engine::stop() {
    // No frame comes after this: a wait whose frame half still counts would
    // never end (wait_run_out).
    g_frames_ended = true;
    if (engine && !stopped) ImGuiTestEngine_Stop(engine);
    stopped = true;
}

void Engine::shutdown() {
    stop();
    if (ImGuiContext* ui = ImGui::GetCurrentContext())
        for (const ImGuiID hook : context_hooks) ImGui::RemoveContextHook(ui, hook);
    context_hooks.clear();
    if (!attached) {
        ImGui_ImplDX11_Shutdown();
        hydra::ui::shutdown_imgui();
    }
    if (engine) ImGuiTestEngine_DestroyContext(engine);
    engine = nullptr;
    if (!keep_temp && !temp_dir.empty()) {
        std::error_code ec;
        fs::remove_all(fs::u8path(temp_dir), ec);
    }
}

void idle_frame(ImGuiTestContext* ctx) {
    ctx->Yield();
    // Fast mode spins frames flat out; a short nap keeps the worker
    // threads from being starved while we poll.
    std::this_thread::sleep_for(std::chrono::milliseconds(2));
}

bool engine_stopping(ImGuiTestContext* ctx) {
    // ImGuiTestEngine_Stop raises this before it runs the test to its end,
    // and ctx->IsError() does not see it. The engine's Abort flag is not
    // used: holding Esc in the window for a moment sets it too, and that must
    // not end a live session the user is looking at.
    return ctx->Engine->TestQueueCoroutineShouldExit;
}

void clear_abort(ImGuiTestContext* ctx) {
    if (engine_stopping(ctx)) return;
    ctx->Abort = false;
    ctx->Engine->Abort = false;
}

FrameClock frame_clock() {
    FrameClock c;
    c.frame_time = g_frame_time.load();
    const long long started = g_frame_started.load();
    if (started == kNoFrameYet) {
        c.real_since_frame = std::numeric_limits<double>::infinity();
    } else {
        const auto at = std::chrono::steady_clock::time_point(
            std::chrono::steady_clock::duration(started));
        c.real_since_frame =
            std::chrono::duration<double>(std::chrono::steady_clock::now() - at).count();
    }
    c.frames_ended = g_frames_ended.load();
    return c;
}

bool wait_run_out(WaitKind kind, double limit, double real_waited, double frame_waited,
                  bool frames_ended, double real_since_frame) {
    const bool real_past = real_waited > limit;
    const bool frame_past = frame_waited >= limit;
    switch (kind) {
        case WaitKind::Frame:
            return frame_past;
        case WaitKind::RealWork: {
            const bool frames_stalled = real_since_frame >= limit;
            return real_past && (frame_past || frames_ended || frames_stalled);
        }
        case WaitKind::RealOnly:
            return real_past;
    }
    return true;  // not reached: every kind returns above
}

WaitLimit::WaitLimit(WaitKind kind, double seconds)
    : kind_(kind),
      seconds_(seconds),
      real_start_(std::chrono::steady_clock::now()),
      frame_start_(frame_clock().frame_time) {}

double WaitLimit::real_waited() const {
    return std::chrono::duration<double>(std::chrono::steady_clock::now() - real_start_).count();
}

double WaitLimit::frame_waited() const {
    return frame_clock().frame_time - frame_start_;
}

bool WaitLimit::run_out() const {
    const FrameClock c = frame_clock();
    return wait_run_out(kind_, seconds_, real_waited(), c.frame_time - frame_start_,
                        c.frames_ended, c.real_since_frame);
}

bool wait_within(ImGuiTestContext* ctx, const std::function<bool()>& pred, const WaitLimit& limit) {
    while (!pred()) {
        // The test has already failed (a click found no such item, a check
        // failed), or the engine is stopping: nothing it waits on will
        // happen, so don't sit out the timeout.
        if (ctx->IsError() || engine_stopping(ctx)) return false;
        if (limit.run_out()) return false;
        idle_frame(ctx);
    }
    // One more frame so the screen reflects the state the caller waited for.
    ctx->Yield();
    return true;
}

bool wait_until(ImGuiTestContext* ctx, const std::function<bool()>& pred, double seconds) {
    return wait_within(ctx, pred, WaitLimit(WaitKind::RealWork, seconds));
}

bool wait_frames_until(ImGuiTestContext* ctx, const std::function<bool()>& pred, double seconds) {
    return wait_within(ctx, pred, WaitLimit(WaitKind::Frame, seconds));
}

ImGuiWindow* window_named(const char* part) {
    for (ImGuiWindow* w : ImGui::GetCurrentContext()->Windows)
        if (w->WasActive && std::strstr(w->Name, part)) return w;
    return nullptr;
}

bool fully_shown(const ImGuiWindow* list, const ImRect& row) {
    return row.Min.y >= list->InnerRect.Min.y && row.Max.y <= list->InnerRect.Max.y;
}

std::string visible_text(Engine& e) {
    std::string s = e.frame_text.text;
    if (e.hooks.status_line) {
        if (const std::optional<std::string> status = e.hooks.status_line()) {
            s += "\n";
            s += *status;
        }
    }
    return s;
}

bool on_screen(Engine& e, const std::string& s) {
    return visible_text(e).find(s) != std::string::npos;
}

bool text_drawn(Engine& e, const std::string& s) {
    return e.frame_text.text.find(s) != std::string::npos;
}

namespace {

// The drawn items under `parent` at every depth (-1), because items inside
// tables and pushed IDs sit deeper than one level. The gather also climbs from
// child windows to the parent. The one gather widget_dump and
// drawn_items_labelled share.
void gather_all(ImGuiTestContext* ctx, ImGuiTestRef parent, ImGuiTestItemList& items) {
    ctx->GatherItems(&items, parent, -1);
}

// One window's line and its item lines; with `contains`, only the item lines
// holding it, and nothing at all when none does. True when anything was
// written.
bool dump_window(ImGuiTestContext* ctx, ImGuiWindow* w, const std::string& contains,
                 ImGuiTextBuffer& out) {
    std::string items_text;
    ImGuiTestItemList items;
    // Each child window gets its own dump, so only this window's items stay.
    gather_all(ctx, ImGuiTestRef(w->ID), items);
    for (const ImGuiTestItemInfo& it : items) {
        if (it.Window != w) continue;
        const std::string line = item_line(it, it.Depth + 1);
        if (contains.empty() || line.find(contains) != std::string::npos) items_text += line;
    }
    if (!contains.empty() && items_text.empty()) return false;
    out.appendf("window \"%s\" id=0x%08X pos=(%.0f,%.0f) size=(%.0f,%.0f)%s%s\n", w->Name, w->ID,
                w->Pos.x, w->Pos.y, w->Size.x, w->Size.y,
                (w->Flags & ImGuiWindowFlags_Popup) ? " popup" : "",
                (w->Flags & ImGuiWindowFlags_ChildWindow) ? " child" : "");
    out.append(items_text.c_str());
    return true;
}

}  // namespace

std::vector<ImGuiTestItemInfo> drawn_items_labelled(ImGuiTestContext* ctx,
                                                    const std::string& label) {
    ImGuiTestItemList items;
    gather_all(ctx, ctx->GetRef(), items);
    const ImGuiID wanted = ImHashStr(label.c_str());
    std::vector<ImGuiTestItemInfo> found;
    for (const ImGuiTestItemInfo& it : items)
        if (ImHashStr(it.DebugLabel) == wanted) found.push_back(it);
    return found;
}

std::string open_modal_note(ImGuiTestContext* ctx) {
    ImGuiWindow* modal = ImGui::GetTopMostPopupModal();
    if (modal == nullptr) return "";
    // The name as drawn: what comes before any "##".
    auto shown = [](const char* label) {
        const char* hash = std::strstr(label, "##");
        return hash ? std::string(label, hash) : std::string(label);
    };
    std::string buttons;
    ImGuiTestItemList items;
    // The engine gathers nothing while the test is in error, and a failed
    // command is the main reason to call this, so the status is lifted for
    // the gather and put back after it.
    const ImGuiTestStatus status = ctx->TestOutput->Status;
    if (ctx->IsError()) ctx->TestOutput->Status = ImGuiTestStatus_Running;
    gather_all(ctx, ImGuiTestRef(modal->ID), items);
    ctx->TestOutput->Status = status;
    for (const ImGuiTestItemInfo& it : items) {
        // Fields, checkboxes and tree nodes are not buttons.
        if (it.StatusFlags & (ImGuiItemStatusFlags_Inputable | ImGuiItemStatusFlags_Checkable |
                              ImGuiItemStatusFlags_Openable))
            continue;
        const std::string label = shown(it.DebugLabel);
        if (label.empty()) continue;
        buttons += (buttons.empty() ? "" : ", ") + label;
    }
    std::string note = "A dialog is open: \"" + shown(modal->Name) + "\"";
    if (!buttons.empty()) note += " (buttons: " + buttons + ")";
    return note + ". Close it first.";
}

std::string lines_holding(const std::string& text, const std::string& part) {
    std::string out;
    size_t start = 0;
    while (start < text.size()) {
        size_t nl = text.find('\n', start);
        if (nl == std::string::npos) nl = text.size();
        // ImGui's log, which the screen text comes from, ends lines in "\r\n".
        // Every text reply passes through here, so this is the one place
        // the '\r' goes.
        const size_t end = nl > start && text[nl - 1] == '\r' ? nl - 1 : nl;
        const std::string line = text.substr(start, end - start);
        if (line.find(part) != std::string::npos) out += line + "\n";
        start = nl + 1;
    }
    if (out.empty()) out = "(no line holding \"" + part + "\")\n";
    return out;
}

std::string item_line(const ImGuiTestItemInfo& it, int depth) {
    std::string flags;
    if (it.ItemFlags & ImGuiItemFlags_Disabled) flags += " disabled";
    if (it.StatusFlags & ImGuiItemStatusFlags_Checkable)
        flags += (it.StatusFlags & ImGuiItemStatusFlags_Checked) ? " checked" : " unchecked";
    if (it.StatusFlags & ImGuiItemStatusFlags_Openable)
        flags += (it.StatusFlags & ImGuiItemStatusFlags_Opened) ? " opened" : " closed";
    if (it.StatusFlags & ImGuiItemStatusFlags_Inputable) flags += " inputable";
    ImGuiTextBuffer out;
    out.appendf("%*s\"%s\" id=0x%08X rect=(%.0f,%.0f %.0fx%.0f)%s\n", depth * 2, "",
                it.DebugLabel, it.ID, it.RectFull.Min.x, it.RectFull.Min.y,
                it.RectFull.GetWidth(), it.RectFull.GetHeight(), flags.c_str());
    return out.c_str();
}

std::string widget_dump(ImGuiTestContext* ctx, const std::string& window_name,
                        const std::string& contains) {
    ImGuiContext& g = *ImGui::GetCurrentContext();
    ImGuiTextBuffer out;
    bool any_window = false, any_item = false;
    // The top open modal goes first: it is the window that takes input, and
    // ImGui keeps it last in g.Windows, where a reply cut short from the end
    // (the MCP helper's cap) drops it.
    ImGuiWindow* modal = ImGui::GetTopMostPopupModal();
    std::vector<ImGuiWindow*> order;
    if (modal) order.push_back(modal);
    for (ImGuiWindow* w : g.Windows)
        if (w != modal) order.push_back(w);
    for (ImGuiWindow* w : order) {
        if (!w->WasActive || w->Hidden) continue;
        if (std::strcmp(w->Name, "Debug##Default") == 0) continue;
        if (!window_name.empty() && std::strstr(w->Name, window_name.c_str()) == nullptr) continue;
        any_window = true;
        if (dump_window(ctx, w, contains, out)) any_item = true;
    }
    if (!any_window) out.appendf("(no window matching \"%s\")\n", window_name.c_str());
    else if (!any_item) out.appendf("(no item holding \"%s\")\n", contains.c_str());
    return out.c_str();
}

bool screenshot(ImGuiTestContext* ctx, const std::string& file, std::string* saved_to,
                const ImRect* crop) {
    Engine& e = engine_of(ctx);
    std::string path = file;
    if (fs::u8path(path).is_relative()) path = e.shots_dir + "\\" + path;
    ImGuiCaptureArgs* args = ctx->CaptureArgs;
    ImStrncpy(args->InOutputFile, path.c_str(), IM_ARRAYSIZE(args->InOutputFile));
    args->InCaptureWindows.clear();
    // The frame's size comes from the capture source, read here, before the
    // rect is set: attached, the real window's size may differ from the
    // headless default and change between shots.
    if (!capture_source(e)) return false;
    ImRect rect(0, 0, (float)e.width, (float)e.height);
    if (crop) {
        rect.ClipWithFull(*crop);
        if (rect.GetWidth() < 1.0f || rect.GetHeight() < 1.0f) return false;  // off the frame
    }
    args->InCaptureRect = rect;
    args->InPadding = 0.0f;
    bool ok = ctx->CaptureScreenshot(ImGuiCaptureFlags_IncludeOtherWindows |
                                     ImGuiCaptureFlags_HideMouseCursor);
    if (ok && saved_to) *saved_to = path;
    else if (ok) std::printf("screenshot: %s\n", path.c_str());
    return ok;
}

std::string escape_ref(const std::string& label) {
    std::string out;
    for (char c : label) {
        if (c == '/' || c == '#' || c == '\\') out += '\\';
        out += c;
    }
    return out;
}

ArgReader::ArgReader(std::vector<std::string> args) : args_(std::move(args)) {}

bool ArgReader::next() {
    return ++at_ < args_.size();
}

const std::string& ArgReader::flag() const {
    return args_[at_];
}

bool ArgReader::value(std::string& out) {
    if (at_ + 1 >= args_.size()) return false;
    out = args_[++at_];
    return true;
}

bool selects(const std::string& what, const char* test_name) {
    return what == "all" || what == test_name;
}

namespace {

// Starts `<exe> --test <name>` with its stdout and stderr in p.log.
bool launch_process(TestProcess& p, const std::wstring& exe,
                    const std::vector<std::string>& passthrough) {
    SECURITY_ATTRIBUTES sa{sizeof(sa), nullptr, TRUE};  // the child inherits the file
    HANDLE out = CreateFileW(hydra::utf8_to_wide(p.log).c_str(), GENERIC_WRITE, FILE_SHARE_READ,
                             &sa, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (out == INVALID_HANDLE_VALUE) return false;
    std::wstring cmd = L"\"" + exe + L"\" --test \"" + hydra::utf8_to_wide(p.name) + L"\"";
    for (const std::string& a : passthrough) cmd += L" \"" + hydra::utf8_to_wide(a) + L"\"";
    STARTUPINFOW si{};
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESTDHANDLES;
    si.hStdOutput = out;
    si.hStdError = out;
    PROCESS_INFORMATION pi{};
    const BOOL ok = CreateProcessW(nullptr, cmd.data(), nullptr, nullptr, TRUE, CREATE_NO_WINDOW,
                                   nullptr, nullptr, &si, &pi);
    CloseHandle(out);  // the child holds its own copy
    if (!ok) return false;
    CloseHandle(pi.hThread);
    p.process = pi.hProcess;
    p.started_ms = GetTickCount64();
    return true;
}

}  // namespace

int report_processes(const std::vector<TestProcess>& done, std::string& out) {
    // Each process printed its own [PASS]/[FAIL] line and, on a failure, its log.
    int failed = 0;
    for (const TestProcess& p : done) {
        std::string text;
        try {
            text = hydra::read_file_text(p.log);
        } catch (const std::runtime_error&) {
        }
        out += text;
        if (p.exit_code == 0) continue;
        ++failed;
        if (p.timed_out) {
            out += "[FAIL] hydra/" + p.name + "\n---- log ----\nthe test process ran past " +
                   testwait::cap_text(testwait::kUitestProcessCap) +
                   " and was stopped\n---- end ----\n";
        } else if (text.find("[FAIL]") == std::string::npos) {
            // A crash prints no result line of its own.
            char code[16];
            std::snprintf(code, sizeof(code), "0x%08lX", static_cast<unsigned long>(p.exit_code));
            out += "[FAIL] hydra/" + p.name +
                   "\n---- log ----\nthe test process ended with exit code " + code +
                   " and printed no result\n---- end ----\n";
        }
    }
    out += std::to_string(done.size() - static_cast<size_t>(failed)) + " of " +
           std::to_string(done.size()) + " passed\n";
    return failed;
}

int run_in_processes(Engine& e, const std::vector<std::string>& wanted, int jobs,
                     const std::vector<std::string>& passthrough, const char* program) {
    // The chosen tests in registration order, the order --all runs them in.
    ImVector<ImGuiTest*> tests;
    ImGuiTestEngine_GetTestList(e.engine, &tests);
    std::vector<TestProcess> procs;
    for (ImGuiTest* t : tests) {
        if (std::strcmp(t->Name, "script") == 0) continue;
        for (const std::string& w : wanted) {
            if (selects(w, t->Name)) {
                TestProcess p;
                p.name = t->Name;
                p.log = e.temp_dir + "\\" + p.name + ".log";
                procs.push_back(p);
                break;
            }
        }
    }
    for (const std::string& w : wanted) {
        bool found = false;
        for (const TestProcess& p : procs) found = found || selects(w, p.name.c_str());
        if (!found) {
            std::fprintf(stderr, "%s: no test \"%s\" (a script runs only on its own; try --list)\n",
                         program, w.c_str());
            return 2;
        }
    }

    wchar_t exe[MAX_PATH];
    GetModuleFileNameW(nullptr, exe, MAX_PATH);

    std::vector<size_t> running;
    size_t next = 0, done = 0;
    while (done < procs.size()) {
        while (running.size() < static_cast<size_t>(jobs) && next < procs.size()) {
            TestProcess& p = procs[next];
            if (launch_process(p, exe, passthrough)) {
                running.push_back(next);
            } else {
                std::fprintf(stderr, "%s: could not start the process for %s\n", program,
                             p.name.c_str());
                ++done;
            }
            ++next;
        }
        if (running.empty()) continue;
        // Wait no longer than the oldest running process has left of its cap.
        const ULONGLONG cap_ms = static_cast<ULONGLONG>(testwait::kUitestProcessCap.count());
        const ULONGLONG now = GetTickCount64();
        ULONGLONG wait_ms = cap_ms;
        size_t oldest = 0;
        for (size_t j = 0; j < running.size(); ++j) {
            const ULONGLONG ran = now - procs[running[j]].started_ms;
            const ULONGLONG left = ran >= cap_ms ? 0 : cap_ms - ran;
            if (left < wait_ms) {
                wait_ms = left;
                oldest = j;
            }
        }
        std::vector<HANDLE> handles;
        for (size_t i : running) handles.push_back(procs[i].process);
        const DWORD r = WaitForMultipleObjects(static_cast<DWORD>(handles.size()), handles.data(),
                                               FALSE, static_cast<DWORD>(wait_ms));
        size_t k = 0;
        if (r == WAIT_TIMEOUT) {
            // The oldest process ran past its cap: stop it and count it failed.
            k = oldest;
            TestProcess& late = procs[running[k]];
            TerminateProcess(late.process, 1);
            WaitForSingleObject(late.process, static_cast<DWORD>(testwait::kWaitCap.count()));
            late.timed_out = true;
        } else if (r < WAIT_OBJECT_0 + handles.size()) {
            k = r - WAIT_OBJECT_0;
        } else {
            std::fprintf(stderr, "%s: waiting on the test processes failed\n", program);
            return 1;
        }
        TestProcess& p = procs[running[k]];
        GetExitCodeProcess(p.process, &p.exit_code);
        if (p.timed_out) p.exit_code = 1;
        CloseHandle(p.process);
        p.process = nullptr;
        running.erase(running.begin() + static_cast<std::ptrdiff_t>(k));
        ++done;
        std::fprintf(stderr, "[%zu/%zu] %s %s\n", done, procs.size(),
                     p.exit_code == 0 ? "done" : "FAILED", p.name.c_str());
    }

    std::string report;
    const int failed = report_processes(procs, report);
    std::fputs(report.c_str(), stdout);
    std::fflush(stdout);
    return failed == 0 ? 0 : 1;
}

}  // namespace uitest
