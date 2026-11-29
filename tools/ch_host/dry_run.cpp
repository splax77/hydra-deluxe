// `ch_host dry-run`: the kit agent's press scheduler (press_schedule.ts) on a
// kept run, with no game. It builds the run's play message (kept_run_message,
// play_message.h), steps PressSchedule once per row of the kept frame clock
// log, at the clock and frame number the run logged, starting at the log's
// first row, and names every press with the read it went down on. It works
// out no window or band: the scheduler picks every read. It replaces
// tools/ch_mcp/agent/frame_dry_run.py's frame clock route.
//
// Plain Node runs press_schedule.ts (Node erases its type annotations); no
// compile step and no package is needed.

#include <windows.h>

#include <cstdio>
#include <fstream>
#include <thread>

#include "app/launch_program.h"
#include "core/winstr.h"
#include "play_message.h"
#include "waits.h"

namespace ch_host {

namespace {

using nlohmann::json;

// The driver. It reads {"play", "frames"} from the input file, steps one
// PressSchedule frame by frame until it stops, and writes the tally, or
// {"error"}, to the output file. %IN%, %OUT% and %URL% are JSON texts.
const char* const kDriver = R"JS(
import { readFileSync, writeFileSync } from "node:fs";
const outPath = %OUT%;
try {
const { PressSchedule } = await import(%URL%);
const c = JSON.parse(readFileSync(%IN%, "utf8"));
const lines = readFileSync(c.frames, "utf8").split(/\r?\n/).filter((l) => l.length !== 0);
const header = lines[0].split(",");
const fi = header.indexOf("frame");
const ci = header.indexOf("clock_ms");
if (fi < 0 || ci < 0) {
    throw new Error(`${c.frames} has no frame or clock_ms column`);
}
const sched = new PressSchedule(c.play, () => 0);
const t = { entries: sched.slots.size, first_clock_ms: null, frames: 0, sent: 0, skipped: 0,
            skipped_seqs: [], past_band_seqs: [], stop: null, presses: [] };
const readClocks = [];
const entryOf = new Map(c.play.entries.map((e) => [e.seq, e]));
let wall0 = null;
for (let k = 1; k < lines.length && sched.stopReason === null; k++) {
    const cells = lines[k].split(",");
    const clock = Number(cells[ci]), frame = Number(cells[fi]);
    if (!Number.isFinite(clock) || !Number.isInteger(frame)) {
        throw new Error(`${c.frames} line ${k + 1} is not a frame and a clock: ${lines[k]}`);
    }
    if (wall0 === null) { wall0 = clock; t.first_clock_ms = clock; }
    readClocks.push(clock);
    const s = sched.step(frame, clock, clock - wall0);
    t.frames += 1;
    for (const e of s.events) {
        if (e.kind === "skipped") {
            t.skipped += e.count;
            t.skipped_seqs.push(...e.seqs);
        } else if (e.kind === "past_band") {
            t.past_band_seqs.push(e.seq);
        } else if (e.kind === "stop") {
            t.stop = e.reason;
        } else if (e.kind === "sent") {
            t.sent += 1;
            const entry = entryOf.get(e.seq);
            t.presses.push({ seq: e.seq, index: e.index, at_ms: entry.at_ms, judged_ms: e.judged_ms,
                             down_frame: e.down_frame, band: entry.band ?? null,
                             elements: entry.elements.map((el) => el.id) });
        } else {
            throw new Error(`the scheduler sent an event of kind ${JSON.stringify(e.kind)}, which its contract does not name`);
        }
    }
}
if (t.stop === null) {
    throw new Error(`${c.frames} ended after ${t.frames} frames with the scheduler still running`);
}
for (const n of t.presses) {
    let lo = 0, hi = readClocks.length - 1;
    while (lo < hi) {
        const mid = Math.ceil((lo + hi) / 2);
        if (readClocks[mid] <= n.judged_ms) { lo = mid; } else { hi = mid - 1; }
    }
    if (readClocks[lo] !== n.judged_ms) {
        throw new Error(`seq ${n.seq}'s clock ${n.judged_ms} is not a read the dry run played`);
    }
    n.read_before_ms = lo > 0 ? readClocks[lo - 1] : null;
    n.read_after_ms = lo + 1 < readClocks.length ? readClocks[lo + 1] : null;
}
writeFileSync(outPath, JSON.stringify(t));
} catch (err) {
    writeFileSync(outPath, JSON.stringify({ error: String(err && err.stack ? err.stack : err) }));
}
)JS";

std::string replaced(std::string text, const std::string& mark, const std::string& with) {
    for (std::size_t at = text.find(mark); at != std::string::npos; at = text.find(mark, at + with.size()))
        text.replace(at, mark.size(), with);
    return text;
}

std::optional<std::string> arg_of(const std::vector<std::string>& args, const char* flag) {
    for (std::size_t k = 0; k + 1 < args.size(); ++k)
        if (args[k] == flag) return args[k + 1];
    return std::nullopt;
}

std::wstring node_exe() {
    wchar_t buf[MAX_PATH];
    const DWORD n = SearchPathW(nullptr, L"node.exe", nullptr, MAX_PATH, buf, nullptr);
    if (n == 0 || n >= MAX_PATH) throw PlayRefused("node is not on PATH, so press_schedule.ts cannot run");
    return buf;
}

// A file URL for `path`, as Node's import takes it.
std::string file_url(std::string path) {
    for (char& c : path)
        if (c == '\\') c = '/';
    return "file:///" + path;
}

std::string ms_text(const json& v) {
    if (v.is_null()) return "none";
    char buf[64];
    std::snprintf(buf, sizeof buf, "%.3f", v.get<double>());
    return buf;
}

}  // namespace

int dry_run_command(const std::vector<std::string>& args) {
    try {
        const auto frames = arg_of(args, "--frames");
        const auto out = arg_of(args, "--out");
        if (!frames || !out) throw PlayRefused("give --frames <frame clock csv> and --out <folder>");
        // The cap is read before anything starts, so a missing one refuses
        // the run instead of letting Node run without one (Safety rule S13).
        Cap node_cap;
        try {
            node_cap = cap("DRY_RUN_NODE_CAP_S");
        } catch (const std::runtime_error& e) {
            throw PlayRefused(std::string(e.what()) + ", so a dry run has no cap; nothing started");
        }
        const json play = kept_run_message(args);
        const std::string in_path = hydra::join_folder(*out, "dry_run_input.json");
        const std::string tally_path = hydra::join_folder(*out, "dry_run.json");
        {
            std::ofstream f(hydra::os_path(in_path), std::ios::binary | std::ios::trunc);
            f << json{{"play", play}, {"frames", *frames}}.dump();
            if (!f) throw PlayRefused("could not write " + in_path);
        }
        std::remove(tally_path.c_str());
        std::string driver = kDriver;
        driver = replaced(driver, "%URL%", json(file_url(CH_PRESS_SCHEDULE_TS)).dump());
        driver = replaced(driver, "%IN%", json(in_path).dump());
        driver = replaced(driver, "%OUT%", json(tally_path).dump());

        void* process = hydra::app::start_child_process(
            node_exe(), {L"--input-type=module", L"-e", hydra::utf8_to_wide(driver)});
        Waker waker;
        std::thread watcher([&] {
            WaitForSingleObject(static_cast<HANDLE>(process), static_cast<DWORD>(node_cap.duration().count()));
            waker.wake();
        });
        const WaitResult waited = wait_capped(
            node_cap, [&] { return WaitForSingleObject(static_cast<HANDLE>(process), 0) == WAIT_OBJECT_0; }, &waker);
        if (waited.capped()) TerminateProcess(static_cast<HANDLE>(process), 1);
        watcher.join();
        CloseHandle(static_cast<HANDLE>(process));
        if (waited.capped()) throw PlayRefused(waited.cap_line() + "; the dry run was stopped");

        const json t = read_json(tally_path);
        if (t.contains("error")) throw PlayRefused("the dry run failed in press_schedule.ts: " + t["error"].get<std::string>());
        for (const json& n : t["presses"]) {
            std::string band = "none";
            if (!n["band"].is_null())
                band = std::string(n["band"]["from_strict"].get<bool>() ? "(" : "[") + ms_text(n["band"]["from_ms"]) +
                       ", " + ms_text(n["band"]["to_ms"]) + "]";
            std::printf("seq %d chord %d: down on the read at %s ms (reads before %s, after %s), aim %s ms, band %s ms\n",
                        n["seq"].get<int>(), n["index"].get<int>(), ms_text(n["judged_ms"]).c_str(),
                        ms_text(n["read_before_ms"]).c_str(), ms_text(n["read_after_ms"]).c_str(),
                        ms_text(n["at_ms"]).c_str(), band.c_str());
        }
        std::printf("dry run: %d entries, %d sent, %d skipped, %zu past their band, stop %s, %d frames; tally in %s\n",
                    t["entries"].get<int>(), t["sent"].get<int>(), t["skipped"].get<int>(), t["past_band_seqs"].size(),
                    t["stop"].dump().c_str(), t["frames"].get<int>(), tally_path.c_str());
        return 0;
    } catch (const std::exception& e) {
        std::printf("%s\n", refusal_line(e.what()).c_str());
        return 2;
    }
}

}  // namespace ch_host
