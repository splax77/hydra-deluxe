// The launch agent's decision, with no Frida in it, so plain Node can run it
// (tests/test_launch_core.py (removed; git show b205e16ed:tools/ch_mcp/tests/test_launch_core.py)). launch.ts is the glue: it hands this file the
// game's memory as an Io and answers the messages. The plan is
// docs/superpowers/plans/2026-10-31-ch-mcp-direct-start.md (removed; git show 6804353f:docs/superpowers/plans/2026-10-31-ch-mcp-direct-start.md), "The launch".
//
// It holds no address and no byte of its own. Every RVA and every byte string
// comes in the arm message, from tools/ch_mcp/launch_patch.json, which owns
// them.
//
// Only type annotations and interfaces here: Node runs a .ts file by erasing
// its types, and refuses syntax that needs compiling (enums, namespaces).

// The fields of launch_patch.json this file reads; the rest ride along unread.
export interface Patch {
    module: string;
    loader_rva: string;
    entry_expect: string;
    patch_rva: string;
    expect: string;
    write: string;
    defer: boolean;
}

// One game function the agent may call, as launch_patch.json's `calls` lists
// it. launch.ts calls it only when its name is on launch.ts's own list.
export interface GameCall {
    name: string;
    rva: string;
    returns: string;
    args: string[];
}

// The song speed to set at the loader's first run, and where the setting is:
// launch_patch.json's `song_speed` block, with the armed value and the call.
export interface SpeedPlan {
    value: number;
    typeinfo_rva: string;
    statics_offset: string;
    object_offset: string;
    value_offset: string;
    min_offset: string;
    max_offset: string;
    min: number;
    max: number;
    setter: GameCall;
}

// The game's memory as applyPatch sees it. Each RVA is the text from the
// patch, relative to the module's base; launch.ts adds the base. A pointer
// is its hex text (zero for null), so this file needs no Frida type.
export interface Io {
    readBytes(rva: string, n: number): number[];
    writeBytes(rva: string, bytes: number[]): void;
    hookEntry(rva: string, onEnter: () => void): void;
    // The pointer stored at an RVA of the module.
    readSlot(rva: string): string;
    // The pointer, or the 32-bit integer, stored at `offset` from `at`.
    readPointer(at: string, offset: string): string;
    readInt(at: string, offset: string): number;
    // The byte, or the double, stored at `offset` from `at`.
    readByte(at: string, offset: string): number;
    readDouble(at: string, offset: string): number;
    // A hook on a function's entry that hands over its first argument (an
    // instance method's object) as its hex text.
    hookSelfEntry(rva: string, onEnter: (self: string) => void): void;
    // Calls one game function with arguments in its `args` order: a pointer
    // as its hex text, an int as a number.
    call(fn: GameCall, args: (string | number)[]): void;
}

// The hold at the song's first frame: launch_patch.json's `hold` block with
// the toggle and the pause menu's Resume from `calls`. Only when ch_start
// armed a hold.
export interface HoldPlan {
    update_rva: string;
    ready_offset: string;
    clock_offset: string;
    paused_offset: string;
    song_over_offset: string;
    song_time_offset: string;
    menu_update_rva: string;
    menu_game_manager_offset: string;
    settings_changed_offset: string;
    restart_after_pause_offset: string;
    resume_restarts_offset: string;
    menu_fader_offset: string;
    menu_persistent_fader_offset: string;
    menu_song_details_offset: string;
    toggle: GameCall;
    resume: GameCall;
}

// The hold's part of the status. `state` is "armed" until the toggle call
// that holds, then "held"; a release message makes it "releasing" until the
// pause menu's Resume call that lets go, and "released" once a later Update
// entry reads isPaused clear. "refused" says why in `reason`, and no later
// call is made.
// "cancelled" is an armed hold that a release message ended before the song
// held: no call is made, now or later.
// `update_calls` counts the GameManager.Update entries the hook saw;
// `held_at_update` and `released_at_update` are that count at the two
// moments, and `song_time_s` is GameManager.songTime read at the hold.
export interface HoldStatus {
    state: "armed" | "held" | "releasing" | "released" | "refused" | "cancelled";
    update_calls: number;
    held_at_update: number | null;
    song_time_s: number | null;
    release_asked: boolean;
    released_at_update: number | null;
    reason: string | null;
}

export interface ModuleSeen {
    base: string;
    size: number;
}

// The status reply. `before` and `entry_before` are what the patch site and
// the loader's entry held when the module appeared; `after` is the patch site
// read back after the write. `loader_runs` counts the loader's calls since the
// hook was placed, and `bytes_at_first_run` is the patch site as the first of
// them found it. `patched_at_ms` is the agent's Date.now() when the write was
// read back, so the caller can set it against its own clock.
export interface Status {
    state: "waiting" | "patched" | "refused";
    before: string | null;
    after: string | null;
    entry_before: string | null;
    module: ModuleSeen | null;
    loader_runs: number;
    bytes_at_first_run: string | null;
    patched_at_ms: number | null;
    reason: string | null;
    // Only when a speed was armed, so a launch with none replies as before.
    speed?: SpeedStatus;
    // Only when a hold was armed, the same way.
    hold?: HoldStatus;
}

// The song speed's part of the status. `state` is "armed" until the
// loader's first run, then "set" or "refused". `min` and `max` are the
// object's own limits as read, `before` and `after` its value around the
// one setter call.
export interface SpeedStatus {
    value: number;
    state: "armed" | "set" | "refused";
    object: string | null;
    min: number | null;
    max: number | null;
    before: number | null;
    after: number | null;
}

// The one name of launch_patch.json's `calls` the speed uses.
const SETTER_CALL = "int_setting_set";

const RVA = /^0x[0-9A-Fa-f]+$/;
const BYTE = /^[0-9A-Fa-f]{2}$/;

// "BA 01 00 00 00" to [186, 1, 0, 0, 0]; null when the text is not that form.
function parseBytes(text: string): number[] | null {
    const words = text.trim().split(/\s+/);
    if (!words.every((w) => BYTE.test(w))) {
        return null;
    }
    return words.map((w) => parseInt(w, 16));
}

export function formatBytes(bytes: number[]): string {
    return bytes.map((b) => b.toString(16).toUpperCase().padStart(2, "0")).join(" ");
}

function same(a: number[], b: number[]): boolean {
    return a.length === b.length && a.every((v, i) => v === b[i]);
}

function needText(p: Record<string, unknown>, key: string): string {
    const v = p[key];
    if (typeof v !== "string" || v === "") {
        throw new Error(`the patch needs a text "${key}"`);
    }
    return v;
}

function needRva(p: Record<string, unknown>, key: string): string {
    const v = needText(p, key);
    if (!RVA.test(v)) {
        throw new Error(`the patch's "${key}" is not a hex RVA: ${v}`);
    }
    return v;
}

function needBytes(p: Record<string, unknown>, key: string): string {
    const v = needText(p, key);
    if (parseBytes(v) === null) {
        throw new Error(`the patch's "${key}" is not bytes written as two hex digits each: ${v}`);
    }
    return v;
}

// The arm message's patch, checked field by field. Throws naming the first
// field that is missing or malformed.
export function readPatch(raw: unknown): Patch {
    if (typeof raw !== "object" || raw === null || Array.isArray(raw)) {
        throw new Error(`arm needs a "patch" object, got ${JSON.stringify(raw)}`);
    }
    const p = raw as Record<string, unknown>;
    const patch: Patch = {
        module: needText(p, "module"),
        loader_rva: needRva(p, "loader_rva"),
        entry_expect: needBytes(p, "entry_expect"),
        patch_rva: needRva(p, "patch_rva"),
        expect: needBytes(p, "expect"),
        write: needBytes(p, "write"),
        defer: false,
    };
    if (typeof p.defer !== "boolean") {
        throw new Error(`the patch needs a true or false "defer"`);
    }
    patch.defer = p.defer;
    // A write of another length would overwrite bytes nobody checked.
    if (parseBytes(patch.write)!.length !== parseBytes(patch.expect)!.length) {
        throw new Error(`the patch's "write" (${patch.write}) is not the length of its "expect" (${patch.expect})`);
    }
    return patch;
}

function needInt(p: Record<string, unknown>, key: string): number {
    const v = p[key];
    if (typeof v !== "number" || !Number.isInteger(v)) {
        throw new Error(`the song speed needs a whole number "${key}", got ${JSON.stringify(v)}`);
    }
    return v;
}

// The call named `name` in the patch's `calls`, checked: listed once, with
// an RVA, a return type and "args" of "pointer" and "int" only.
function findCall(p: Record<string, unknown>, name: string): GameCall {
    const calls = Array.isArray(p.calls) ? p.calls as Record<string, unknown>[] : [];
    const found = calls.filter((c) => typeof c === "object" && c !== null && c.name === name);
    if (found.length !== 1) {
        throw new Error(`the patch's "calls" must list "${name}" once, found ${found.length}`);
    }
    const c = found[0];
    const args = c.args;
    if (!Array.isArray(args) || !args.every((a) => a === "pointer" || a === "int")) {
        throw new Error(`the call "${name}" needs "args" of "pointer" and "int" only`);
    }
    return { name, rva: needRva(c, "rva"), returns: needText(c, "returns"), args: args as string[] };
}

// The names of launch_patch.json's `calls` the hold uses: the toggle that
// pauses, and the pause menu's Resume that lets go.
const TOGGLE_CALL = "pause_toggle";
const RESUME_CALL = "pause_menu_resume";

// The call `name` of the patch, refused unless it takes `count` pointers.
function pointerCall(p: Record<string, unknown>, name: string, count: number,
                     words: string): GameCall {
    const call = findCall(p, name);
    if (call.args.length !== count || !call.args.every((a) => a === "pointer")) {
        throw new Error(`the call "${name}" needs ${words} "pointer" args`);
    }
    return call;
}

// The armed hold with launch_patch.json's `hold` block and its two calls
// from `calls`, checked field by field; null when no hold was armed (`armed`
// false or absent). Throws naming the first field that is missing or
// malformed.
export function readHold(raw: unknown, armed: unknown): HoldPlan | null {
    if (armed === false || armed === null || armed === undefined) {
        return null;
    }
    if (armed !== true) {
        throw new Error(`arm's "hold" must be true or false, got ${JSON.stringify(armed)}`);
    }
    const p = raw as Record<string, unknown>;
    const block = p.hold;
    if (typeof block !== "object" || block === null || Array.isArray(block)) {
        throw new Error(`a hold was armed, but the patch has no "hold" object`);
    }
    const b = block as Record<string, unknown>;
    // The toggle takes the GameManager and two nulls, as Update calls it;
    // the Resume takes the PauseMenu and the method info, which is null.
    const toggle = pointerCall(p, TOGGLE_CALL, 3, "three");
    const resume = pointerCall(p, RESUME_CALL, 2, "two");
    return {
        update_rva: needRva(b, "update_rva"),
        ready_offset: needRva(b, "ready_offset"),
        clock_offset: needRva(b, "clock_offset"),
        paused_offset: needRva(b, "paused_offset"),
        song_over_offset: needRva(b, "song_over_offset"),
        song_time_offset: needRva(b, "song_time_offset"),
        menu_update_rva: needRva(b, "menu_update_rva"),
        menu_game_manager_offset: needRva(b, "menu_game_manager_offset"),
        settings_changed_offset: needRva(b, "settings_changed_offset"),
        restart_after_pause_offset: needRva(b, "restart_after_pause_offset"),
        resume_restarts_offset: needRva(b, "resume_restarts_offset"),
        menu_fader_offset: needRva(b, "menu_fader_offset"),
        menu_persistent_fader_offset: needRva(b, "menu_persistent_fader_offset"),
        menu_song_details_offset: needRva(b, "menu_song_details_offset"),
        toggle,
        resume,
    };
}

// The armed song speed with launch_patch.json's `song_speed` block and its
// setter from `calls`, checked field by field; null when no speed was armed
// (`value` null or absent). Throws naming the first field that is missing or
// malformed, or a value outside the block's own limits.
export function readSpeed(raw: unknown, value: unknown): SpeedPlan | null {
    if (value === null || value === undefined) {
        return null;
    }
    const p = raw as Record<string, unknown>;
    const block = p.song_speed;
    if (typeof block !== "object" || block === null || Array.isArray(block)) {
        throw new Error(`a song speed was armed, but the patch has no "song_speed" object`);
    }
    const b = block as Record<string, unknown>;
    const setter = findCall(p, SETTER_CALL);
    const plan: SpeedPlan = {
        value: 0,
        typeinfo_rva: needRva(b, "typeinfo_rva"),
        statics_offset: needRva(b, "statics_offset"),
        object_offset: needRva(b, "object_offset"),
        value_offset: needRva(b, "value_offset"),
        min_offset: needRva(b, "min_offset"),
        max_offset: needRva(b, "max_offset"),
        min: needInt(b, "min"),
        max: needInt(b, "max"),
        setter,
    };
    if (typeof value !== "number" || !Number.isInteger(value) ||
        value < plan.min || value > plan.max) {
        throw new Error(`the song speed ${JSON.stringify(value)} is not a whole number from ` +
                        `${plan.min} to ${plan.max}`);
    }
    plan.value = value;
    return plan;
}

// The status from the arm until the module appears, with the speed part
// when a speed was armed.
export function waitingStatus(speed: SpeedPlan | null = null,
                              hold: HoldPlan | null = null): Status {
    const status: Status = {
        state: "waiting",
        before: null,
        after: null,
        entry_before: null,
        module: null,
        loader_runs: 0,
        bytes_at_first_run: null,
        patched_at_ms: null,
        reason: null,
    };
    if (speed !== null) {
        status.speed = {
            value: speed.value, state: "armed", object: null,
            min: null, max: null, before: null, after: null,
        };
    }
    if (hold !== null) {
        status.hold = {
            state: "armed", update_calls: 0, held_at_update: null, song_time_s: null,
            release_asked: false, released_at_update: null, reason: null,
        };
    }
    return status;
}

// A pointer read as null: its text parses to zero.
function isNull(p: string): boolean {
    return Number.parseInt(p, 16) === 0;
}

// The text a null pointer argument is passed as.
const NULL_POINTER = "0";

// The speed's refusal: the status says why, and the setter is not called
// after it.
function refuseSpeed(status: Status, why: string): void {
    status.speed!.state = "refused";
    status.state = "refused";
    status.reason = `the song speed was not set: ${why}`;
}

// The one setter call, made at the loader's first run: find the object,
// check its limits against the armed ones, call the setter once, read the
// value back. Each failure refuses before anything later runs.
function setSpeed(status: Status, plan: SpeedPlan, io: Io): void {
    const speed = status.speed!;
    try {
        const klass = io.readSlot(plan.typeinfo_rva);
        if (isNull(klass)) {
            return refuseSpeed(status, `the settings class's TypeInfo slot at ${plan.typeinfo_rva} is null`);
        }
        const statics = io.readPointer(klass, plan.statics_offset);
        if (isNull(statics)) {
            return refuseSpeed(status, `the settings class's statics (+${plan.statics_offset}) are null`);
        }
        const object = io.readPointer(statics, plan.object_offset);
        if (isNull(object)) {
            return refuseSpeed(status, `the song_speed object (statics +${plan.object_offset}) is null`);
        }
        speed.object = object;
        speed.min = io.readInt(object, plan.min_offset);
        speed.max = io.readInt(object, plan.max_offset);
        if (speed.min !== plan.min || speed.max !== plan.max) {
            return refuseSpeed(status, `the object at ${object} holds limits ${speed.min} to ` +
                               `${speed.max}, not the ${plan.min} to ${plan.max} launch_patch.json names`);
        }
        speed.before = io.readInt(object, plan.value_offset);
        const args = plan.setter.args.map((kind, i) =>
            i === 0 ? object : kind === "int" ? plan.value : NULL_POINTER);
        io.call(plan.setter, args);
        speed.after = io.readInt(object, plan.value_offset);
        if (speed.after !== plan.value) {
            return refuseSpeed(status, `the setter was called with ${plan.value} and the ` +
                               `object reads ${speed.after} after it`);
        }
        speed.state = "set";
    } catch (e) {
        refuseSpeed(status, `${e}`);
    }
}

// Called by the entry hook each time the loader starts: counts the run and,
// on the first, reads the patch site as the loader is about to find it and
// sets the armed speed, if any.
function loaderRan(status: Status, patch: Patch, io: Io, speed: SpeedPlan | null): void {
    status.loader_runs += 1;
    if (status.loader_runs !== 1) {
        return;
    }
    try {
        status.bytes_at_first_run = formatBytes(
            io.readBytes(patch.patch_rva, parseBytes(patch.expect)!.length));
    } catch (e) {
        status.reason = `reading the patch site at the loader's first run failed: ${e}`;
    }
    if (speed !== null) {
        setSpeed(status, speed, io);
    }
}

// The one place the hold calls the toggle, with the GameManager and two
// nulls, as GameManager.Update calls it.
function toggle(plan: HoldPlan, io: Io, self: string): void {
    io.call(plan.toggle, [self, NULL_POINTER, NULL_POINTER]);
}

function refuseHold(hold: HoldStatus, why: string): void {
    hold.state = "refused";
    hold.reason = why;
}

// What the hold keeps between its two hooks: the GameManager the hold paused,
// and the PauseMenu caught for it. The menu is caught from the menu's own
// per-frame Update, not from inside the hold's toggle call: a hook never sees
// a call made from inside another hook's callback on the same thread, so a
// hook on a method the toggle calls cannot fire (docs/agents/clone-hero-mcp.md,
// "Safety").
interface MenuCatch {
    manager: string | null;
    menu: string | null;
}

function samePointer(a: string, b: string): boolean {
    return Number.parseInt(a, 16) === Number.parseInt(b, 16);
}

// Called by the hook on PauseMenu.Update each time it is entered, with the
// PauseMenu. Only while the hold is held and no menu is caught yet, the
// first PauseMenu whose gameManager is the GameManager the hold paused is
// kept. A read that fails refuses the hold, so the release never acts on a
// menu nobody checked.
function menuUpdated(status: Status, plan: HoldPlan, io: Io, caught: MenuCatch,
                     menu: string): void {
    const hold = status.hold!;
    if (hold.state !== "held" || caught.manager === null || caught.menu !== null) {
        return;
    }
    try {
        const owner = io.readPointer(menu, plan.menu_game_manager_offset);
        if (samePointer(owner, caught.manager)) {
            caught.menu = menu;
        }
    } catch (e) {
        refuseHold(hold, `reading the gameManager (+${plan.menu_game_manager_offset}) of the ` +
                   `PauseMenu at ${menu} failed: ${e}`);
    }
}

// Why the pause menu's Resume must not be called on this release, or null
// when it may. Resume does what the menu's Resume button does only when
// these reads pass; otherwise it opens a confirmation or restarts the song
// (launch_patch.json's `hold` block names where each branch is).
function resumeRefusal(plan: HoldPlan, io: Io, self: string, menu: string | null): string | null {
    if (menu === null) {
        return `no PauseMenu was caught while the hold was held (PauseMenu.Update ` +
               `${plan.menu_update_rva} was not entered with a menu whose gameManager is the ` +
               `GameManager ${self}), so there is no menu to resume`;
    }
    const owner = io.readPointer(menu, plan.menu_game_manager_offset);
    if (!samePointer(owner, self)) {
        return `the PauseMenu at ${menu} holds gameManager ${owner} ` +
               `(+${plan.menu_game_manager_offset}), not the GameManager ${self} Update runs on`;
    }
    if (io.readByte(menu, plan.settings_changed_offset) !== 0) {
        return `the PauseMenu's WasSettingsChanged (+${plan.settings_changed_offset}) is set, ` +
               `so its Resume would open the restart confirmation`;
    }
    if (io.readByte(self, plan.restart_after_pause_offset) !== 0) {
        return `GameManager.RestartAfterPause (+${plan.restart_after_pause_offset}) is set, ` +
               `so the menu's Resume would restart the song`;
    }
    if (io.readByte(menu, plan.resume_restarts_offset) !== 0) {
        return `the PauseMenu's flag at +${plan.resume_restarts_offset} is set, so its Resume ` +
               `would restart the song`;
    }
    // Resume throws when one of these object fields is null.
    const objects: [string, string][] = [
        ["persistantElementsFader", plan.menu_persistent_fader_offset],
        ["songDetails", plan.menu_song_details_offset],
        ["fader", plan.menu_fader_offset],
    ];
    for (const [name, offset] of objects) {
        if (isNull(io.readPointer(menu, offset))) {
            return `the PauseMenu's ${name} (+${offset}) is null, so its Resume would throw`;
        }
    }
    return null;
}

// Called by the Update hook each time GameManager.Update is entered, on the
// game's thread, with the GameManager. Armed: after the loader's first run,
// on the first entry whose GameManager is ready to play the song (the
// checks HoldPlan's block names), call the toggle once, which pauses and
// opens the pause menu; held when isPaused reads set after it. Releasing:
// the first entry after the release message calls the pause menu's Resume,
// which hides the menu and unpauses, unless resumeRefusal names a reason;
// a later entry that reads isPaused clear makes it released. A failure
// refuses the hold and no later call is made.
function updateEntered(status: Status, plan: HoldPlan, io: Io, caught: MenuCatch,
                       self: string): void {
    const hold = status.hold!;
    hold.update_calls += 1;
    if (hold.state === "refused" || hold.state === "released" || hold.state === "cancelled") {
        return;
    }
    try {
        const paused = io.readByte(self, plan.paused_offset) !== 0;
        if (hold.state === "armed") {
            if (status.loader_runs < 1 || io.readByte(self, plan.ready_offset) === 0
                || isNull(io.readPointer(self, plan.clock_offset)) || paused
                || io.readByte(self, plan.song_over_offset) !== 0) {
                return;
            }
            toggle(plan, io, self);
            if (io.readByte(self, plan.paused_offset) === 0) {
                return refuseHold(hold, `the pause toggle was called and isPaused ` +
                                  `(+${plan.paused_offset}) still reads clear`);
            }
            caught.manager = self;
            hold.state = "held";
            hold.held_at_update = hold.update_calls;
            hold.song_time_s = io.readDouble(self, plan.song_time_offset);
            return;
        }
        if (hold.state === "held" && hold.release_asked) {
            if (!paused) {
                return refuseHold(hold, `a release was asked, and isPaused ` +
                                  `(+${plan.paused_offset}) already reads clear, so the menu's ` +
                                  `Resume would pause the song again; nothing was called`);
            }
            const why = resumeRefusal(plan, io, self, caught.menu);
            if (why !== null) {
                return refuseHold(hold, `the release was refused: ${why}; nothing was called`);
            }
            io.call(plan.resume, [caught.menu!, NULL_POINTER]);
            hold.state = "releasing";
            return;
        }
        if (hold.state === "releasing" && !paused) {
            hold.state = "released";
            hold.released_at_update = hold.update_calls;
        }
    } catch (e) {
        refuseHold(hold, `${e}`);
    }
}

// The release message. On a held hold it records the request, which the next
// Update entry acts on. On an armed hold, which the song has not reached yet,
// it cancels the hold at once with no game call, so a song that becomes ready
// later is never held; the reply says `cancelled`. Any other state, or no
// hold, is a refusal.
export function requestRelease(status: Status | null): object {
    const hold = status === null ? undefined : status.hold;
    if (hold === undefined) {
        return { released: false, reason: "no hold was armed" };
    }
    if (hold.state === "armed") {
        hold.state = "cancelled";
        hold.reason = "a release was asked before the song was ready to hold, so the hold " +
                      "was cancelled and the toggle will not be called";
        return { released: true, cancelled: true, hold: { ...hold } };
    }
    if (hold.state !== "held") {
        return { released: false, reason: `the hold is ${hold.state}, not held`, hold: { ...hold } };
    }
    hold.release_asked = true;
    return { released: true, hold: { ...hold } };
}

// The whole decision, made once when the module appears. Both byte checks
// must pass before anything is written; then the write, its read-back, and
// only after those the hook on the loader's entry. Any difference
// or failure ends in `refused` with its `reason`, and the caller
// kills the game on a refusal (bot_run.launch_human). With a `speed`, the
// hook also sets it at the loader's first run (setSpeed).
export function applyPatch(patch: Patch, io: Io, module: ModuleSeen,
                           now: () => number, speed: SpeedPlan | null = null,
                           hold: HoldPlan | null = null): Status {
    const status = waitingStatus(speed, hold);
    status.module = module;
    const entryExpect = parseBytes(patch.entry_expect)!;
    const expect = parseBytes(patch.expect)!;
    const write = parseBytes(patch.write)!;
    try {
        const entry = io.readBytes(patch.loader_rva, entryExpect.length);
        const before = io.readBytes(patch.patch_rva, expect.length);
        status.entry_before = formatBytes(entry);
        status.before = formatBytes(before);
        if (!same(entry, entryExpect) || !same(before, expect)) {
            status.state = "refused";
            status.reason = `the game's bytes are not the ones launch_patch.json expects: ` +
                `the loader's entry at ${patch.loader_rva} reads ${status.entry_before} ` +
                `(expected ${patch.entry_expect}), the patch site at ${patch.patch_rva} ` +
                `reads ${status.before} (expected ${patch.expect}); nothing was written`;
            return status;
        }
        io.writeBytes(patch.patch_rva, write);
        const after = io.readBytes(patch.patch_rva, write.length);
        status.after = formatBytes(after);
        if (!same(after, write)) {
            status.state = "refused";
            status.reason = `the write did not take: the patch site at ${patch.patch_rva} ` +
                `reads ${status.after} after writing ${patch.write}`;
            return status;
        }
        status.patched_at_ms = now();
        io.hookEntry(patch.loader_rva, () => loaderRan(status, patch, io, speed));
        if (hold !== null) {
            const caught: MenuCatch = { manager: null, menu: null };
            io.hookSelfEntry(hold.update_rva,
                             (self) => updateEntered(status, hold, io, caught, self));
            io.hookSelfEntry(hold.menu_update_rva,
                             (menu) => menuUpdated(status, hold, io, caught, menu));
        }
        status.state = "patched";
    } catch (e) {
        status.state = "refused";
        status.reason = `patching ${patch.module} failed: ${e}`;
    }
    return status;
}
