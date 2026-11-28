// frida_probe: proves that frida-core's C API works from a Hydra-built exe.
//
// It attaches to one process through frida-core, loads a few lines of script
// that report one module's base address, and prints that address beside the
// base Windows itself gives for the same module. The script only reads; it
// writes nothing into the target's memory.
//
//   frida_probe.exe                  start a child copy of this exe and probe
//                                    the child's own exe module
//   frida_probe.exe <pid> <module>   probe <module> (such as GameAssembly.dll)
//                                    in the running process <pid>
//
// It exits 0 only when the script answered from the asked process and the two
// addresses are equal; 1 when they differ; 2 when it could not get both.

// frida-core.h goes first and windows.h is trimmed, so a winsock2.h that
// GLib's headers may bring in never meets the older winsock.h.
#include <frida-core.h>

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <tlhelp32.h>

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cwchar>
#include <string>

#include "json.hpp"

namespace {

constexpr int kExitMatch = 0;
constexpr int kExitMismatch = 1;
constexpr int kExitFailed = 2;

// How long to wait for the script's one message. The script sends during its
// load, so its answer is due at once; the cap only stops a broken run from
// hanging the caller.
constexpr guint kReplyCapSeconds = 10;

// How long the parent waits for its child to exit once told to. The child
// does nothing but wait, so a child still running after this is stuck.
constexpr DWORD kChildExitWaitMs = 5000;

// The argument that makes this exe the child the no-argument mode attaches to.
constexpr const wchar_t* kChildFlag = L"--child";

std::string to_utf8(const std::wstring& wide) {
    if (wide.empty()) return {};
    const int n = WideCharToMultiByte(CP_UTF8, 0, wide.c_str(), static_cast<int>(wide.size()),
                                      nullptr, 0, nullptr, nullptr);
    std::string out(static_cast<std::size_t>(n), '\0');
    WideCharToMultiByte(CP_UTF8, 0, wide.c_str(), static_cast<int>(wide.size()), out.data(), n,
                        nullptr, nullptr);
    return out;
}

// ---- What Windows says -----------------------------------------------------

// The base address of `module` in process `pid`, from a Toolhelp module
// snapshot. Returns false and fills `why` when there is none.
bool windows_module_base(DWORD pid, const std::wstring& module, std::uintptr_t& base,
                         std::string& why) {
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE | TH32CS_SNAPMODULE32, pid);
    if (snap == INVALID_HANDLE_VALUE) {
        why = "CreateToolhelp32Snapshot failed, Windows error " + std::to_string(GetLastError());
        return false;
    }
    MODULEENTRY32W entry{};
    entry.dwSize = sizeof(entry);
    bool found = false;
    for (BOOL more = Module32FirstW(snap, &entry); more; more = Module32NextW(snap, &entry)) {
        if (_wcsicmp(entry.szModule, module.c_str()) == 0) {
            base = reinterpret_cast<std::uintptr_t>(entry.modBaseAddr);
            found = true;
            break;
        }
    }
    CloseHandle(snap);
    if (!found) why = "no module named " + to_utf8(module) + " in the snapshot";
    return found;
}

// ---- What Frida's script says ----------------------------------------------

struct Reply {
    GMainLoop* loop = nullptr;
    bool done = false;
    std::string message;  // the raw JSON text Frida delivered
};

void on_message(FridaScript*, const gchar* message, GBytes*, gpointer user_data) {
    auto* reply = static_cast<Reply*>(user_data);
    if (reply->done) return;
    reply->done = true;
    reply->message = message;
    g_main_loop_quit(reply->loop);
}

gboolean on_reply_cap(gpointer user_data) {
    g_main_loop_quit(static_cast<Reply*>(user_data)->loop);
    return G_SOURCE_REMOVE;
}

// The script's whole source. The module name goes in as a JSON string, which
// is also a valid JavaScript string literal, so no name can break the source.
std::string script_source(const std::string& module_utf8) {
    return "const name = " + nlohmann::json(module_utf8).dump() + ";\n"
           "let reply;\n"
           "try {\n"
           "  const m = Process.getModuleByName(name);\n"
           "  reply = { pid: Process.id, module: m.name, base: m.base.toString() };\n"
           "} catch (e) {\n"
           "  reply = { pid: Process.id, error: String(e) };\n"
           "}\n"
           "send(reply);\n";
}

void take_error(GError*& error, const char* step, std::string& why) {
    why = std::string(step) + " failed: " + (error != nullptr ? error->message : "no error text");
    g_clear_error(&error);
}

// Attaches to `pid`, runs the script and returns its one `send` payload.
// Returns false and fills `why` when any step fails or the cap runs out.
bool frida_module_reply(DWORD pid, const std::string& module_utf8, nlohmann::json& payload,
                        std::string& why) {
    GError* error = nullptr;
    FridaDeviceManager* manager = frida_device_manager_new();
    FridaDeviceList* devices = frida_device_manager_enumerate_devices_sync(manager, nullptr, &error);
    FridaDevice* local = nullptr;
    if (error != nullptr) {
        take_error(error, "enumerating Frida's devices", why);
    } else {
        const gint count = frida_device_list_size(devices);
        for (gint i = 0; i != count; ++i) {
            FridaDevice* device = frida_device_list_get(devices, i);
            if (local == nullptr && frida_device_get_dtype(device) == FRIDA_DEVICE_TYPE_LOCAL) {
                local = device;  // keeps the reference frida_device_list_get gave
            } else {
                g_object_unref(device);
            }
        }
        if (local == nullptr) why = "Frida listed no local device";
    }
    if (devices != nullptr) frida_unref(devices);

    bool ok = false;
    FridaSession* session = nullptr;
    FridaScript* script = nullptr;
    Reply reply;
    reply.loop = g_main_loop_new(nullptr, TRUE);
    if (local != nullptr) {
        session = frida_device_attach_sync(local, pid, nullptr, nullptr, &error);
        if (error != nullptr) take_error(error, "attaching to the process", why);
    }
    if (session != nullptr) {
        FridaScriptOptions* options = frida_script_options_new();
        frida_script_options_set_name(options, "frida_probe");
        script = frida_session_create_script_sync(session, script_source(module_utf8).c_str(),
                                                  options, nullptr, &error);
        g_object_unref(options);
        if (error != nullptr) take_error(error, "creating the script", why);
    }
    if (script != nullptr) {
        g_signal_connect(script, "message", G_CALLBACK(on_message), &reply);
        frida_script_load_sync(script, nullptr, &error);
        if (error != nullptr) {
            take_error(error, "loading the script", why);
        } else {
            // The message may already have been delivered during the load.
            if (!reply.done) {
                const guint cap = g_timeout_add_seconds(kReplyCapSeconds, on_reply_cap, &reply);
                g_main_loop_run(reply.loop);
                if (!reply.done) {
                    why = "the script sent nothing within " + std::to_string(kReplyCapSeconds) +
                          " s";
                } else {
                    g_source_remove(cap);
                }
            }
            if (reply.done) {
                const nlohmann::json message = nlohmann::json::parse(reply.message, nullptr, false);
                if (message.is_discarded() || !message.is_object()) {
                    why = "Frida's message is not JSON: " + reply.message;
                } else if (message.value("type", "") != "send" || !message.contains("payload")) {
                    why = "the script reported: " + reply.message;
                } else {
                    payload = message["payload"];
                    ok = true;
                }
            }
        }
        frida_script_unload_sync(script, nullptr, &error);
        if (error != nullptr) {
            std::printf("unloading the script reported: %s\n", error->message);
            g_clear_error(&error);
        }
        frida_unref(script);
    }
    if (session != nullptr) {
        frida_session_detach_sync(session, nullptr, &error);
        if (error != nullptr) {
            std::printf("detaching reported: %s\n", error->message);
            g_clear_error(&error);
        }
        frida_unref(session);
    }
    if (local != nullptr) frida_unref(local);
    g_main_loop_unref(reply.loop);
    frida_device_manager_close_sync(manager, nullptr, nullptr);
    frida_unref(manager);
    return ok;
}

// ---- The probe -------------------------------------------------------------

int probe(DWORD pid, const std::wstring& module) {
    const std::string module_utf8 = to_utf8(module);
    std::printf("probing %s in process %lu\n", module_utf8.c_str(), static_cast<unsigned long>(pid));

    std::uintptr_t windows_base = 0;
    std::string why;
    if (!windows_module_base(pid, module, windows_base, why)) {
        std::printf("windows: %s\n", why.c_str());
        return kExitFailed;
    }
    std::printf("windows: base 0x%llx\n", static_cast<unsigned long long>(windows_base));

    nlohmann::json payload;
    if (!frida_module_reply(pid, module_utf8, payload, why)) {
        std::printf("frida: %s\n", why.c_str());
        return kExitFailed;
    }
    std::printf("frida: script sent %s\n", payload.dump().c_str());
    if (!payload.is_object() || payload.contains("error") || !payload.contains("base") ||
        !payload["base"].is_string() || !payload.contains("pid") ||
        !payload["pid"].is_number_unsigned()) {
        std::printf("frida: the script gave no base address\n");
        return kExitFailed;
    }
    const unsigned long long script_pid = payload["pid"].get<unsigned long long>();
    if (script_pid != pid) {
        std::printf("frida: the script ran in process %llu, not %lu\n", script_pid,
                    static_cast<unsigned long>(pid));
        return kExitFailed;
    }
    const std::string base_text = payload["base"].get<std::string>();
    char* end = nullptr;
    const unsigned long long frida_base = std::strtoull(base_text.c_str(), &end, 16);
    if (end == base_text.c_str() || *end != '\0') {
        std::printf("frida: base \"%s\" is not a hex address\n", base_text.c_str());
        return kExitFailed;
    }
    std::printf("frida: base 0x%llx\n", frida_base);

    if (frida_base == static_cast<unsigned long long>(windows_base)) {
        std::printf("match: Frida and Windows give the same base\n");
        return kExitMatch;
    }
    std::printf("MISMATCH: Frida and Windows give different bases\n");
    return kExitMismatch;
}

// The child: says it is ready on stdout, then waits until the parent closes
// its stdin (or the parent dies, which closes it too).
int run_child() {
    const HANDLE out = GetStdHandle(STD_OUTPUT_HANDLE);
    DWORD written = 0;
    WriteFile(out, "ready\n", 6, &written, nullptr);
    const HANDLE in = GetStdHandle(STD_INPUT_HANDLE);
    char ch = 0;
    DWORD got = 0;
    while (ReadFile(in, &ch, 1, &got, nullptr) && got != 0) {
    }
    return 0;
}

// Starts a child copy of this exe, probes the child's own exe module, then
// tells the child to exit.
int probe_own_child() {
    std::wstring self(MAX_PATH, L'\0');
    for (;;) {
        const DWORD n = GetModuleFileNameW(nullptr, self.data(), static_cast<DWORD>(self.size()));
        if (n == 0) {
            std::printf("GetModuleFileNameW failed, Windows error %lu\n", GetLastError());
            return kExitFailed;
        }
        if (n < self.size()) {
            self.resize(n);
            break;
        }
        self.resize(self.size() * 2);
    }
    const std::size_t slash = self.find_last_of(L"\\/");
    const std::wstring exe_name = slash == std::wstring::npos ? self : self.substr(slash + 1);

    SECURITY_ATTRIBUTES inherit{};
    inherit.nLength = sizeof(inherit);
    inherit.bInheritHandle = TRUE;
    HANDLE child_in_read = nullptr, child_in_write = nullptr;
    HANDLE child_out_read = nullptr, child_out_write = nullptr;
    if (!CreatePipe(&child_in_read, &child_in_write, &inherit, 0) ||
        !CreatePipe(&child_out_read, &child_out_write, &inherit, 0)) {
        std::printf("CreatePipe failed, Windows error %lu\n", GetLastError());
        return kExitFailed;
    }
    // Only the child's ends are inherited.
    SetHandleInformation(child_in_write, HANDLE_FLAG_INHERIT, 0);
    SetHandleInformation(child_out_read, HANDLE_FLAG_INHERIT, 0);

    STARTUPINFOW startup{};
    startup.cb = sizeof(startup);
    startup.dwFlags = STARTF_USESTDHANDLES;
    startup.hStdInput = child_in_read;
    startup.hStdOutput = child_out_write;
    startup.hStdError = GetStdHandle(STD_ERROR_HANDLE);
    std::wstring command = L"\"" + self + L"\" " + kChildFlag;
    PROCESS_INFORMATION child{};
    const BOOL started = CreateProcessW(self.c_str(), command.data(), nullptr, nullptr, TRUE,
                                        CREATE_NO_WINDOW, nullptr, nullptr, &startup, &child);
    CloseHandle(child_in_read);
    CloseHandle(child_out_write);
    if (!started) {
        std::printf("CreateProcessW failed, Windows error %lu\n", GetLastError());
        CloseHandle(child_in_write);
        CloseHandle(child_out_read);
        return kExitFailed;
    }
    std::printf("started child process %lu\n", child.dwProcessId);

    // Wait for the child's "ready" line, so it has finished starting up
    // before Frida attaches. A child that dies closes the pipe, which ends
    // the read.
    std::string ready;
    char ch = 0;
    DWORD got = 0;
    while (ready.find('\n') == std::string::npos &&
           ReadFile(child_out_read, &ch, 1, &got, nullptr) && got != 0) {
        ready.push_back(ch);
    }
    int result = kExitFailed;
    if (ready != "ready\n") {
        std::printf("the child never said it was ready\n");
    } else {
        result = probe(child.dwProcessId, exe_name);
    }

    CloseHandle(child_in_write);  // the child's cue to exit
    if (WaitForSingleObject(child.hProcess, kChildExitWaitMs) != WAIT_OBJECT_0) {
        std::printf("the child did not exit within %lu ms; ending it\n", kChildExitWaitMs);
        TerminateProcess(child.hProcess, 1);
    }
    CloseHandle(child_out_read);
    CloseHandle(child.hThread);
    CloseHandle(child.hProcess);
    return result;
}

void print_usage() {
    std::printf("usage: frida_probe.exe                  probe a child copy of itself\n"
                "       frida_probe.exe <pid> <module>   probe <module> in process <pid>\n");
}

}  // namespace

int wmain(int argc, wchar_t** argv) {
    if (argc == 2 && std::wcscmp(argv[1], kChildFlag) == 0) return run_child();
    if (argc != 1 && argc != 3) {
        print_usage();
        return kExitFailed;
    }

    frida_init();
    int result = kExitFailed;
    if (argc == 1) {
        result = probe_own_child();
    } else {
        wchar_t* end = nullptr;
        const unsigned long pid = std::wcstoul(argv[1], &end, 10);
        if (end == argv[1] || *end != L'\0' || pid == 0) {
            print_usage();
        } else {
            result = probe(static_cast<DWORD>(pid), argv[2]);
        }
    }
    std::fflush(stdout);
    return result;
}
