// The read probe's own state: which of the drums player's pad reads (slot 53,
// docs/clone-hero/07-internals.md, IN-113 and IN-114) it answers, what it
// answers Rewired with while that read runs, and the log of the reads around
// its answers. kit.ts's readProbe places the hooks and takes them out
// through its one unhook; this file looks up no game method, places no hook
// and reads no game memory but slot 53's first bytes. Every number the probe
// runs by comes in the read_probe message, and kit_tools.py's read probe
// block says what each one is.

// The two Rewired reads slot 53 can ask a pad with, as the message names
// them; kit_tools.py's READ_PROBE_ANSWERS holds the same two words, and
// kit_tools.read_probe_answer picks one from the pad read (IN-118).
export const ANSWER_DOWN = "GetButtonDown";
export const ANSWER_HELD = "GetButton";
const HEX_BASE = 16;
const HEX_DIGITS = 2;

// What the read probe message carries for this file.
export interface ReadProbeConfig {
    answerRead: string;
    action: number;
    axis: number;
    atMs: number;
    reads: number;
    contextReads: number;
}

// One slot-53 call as the probe logs it: its running number among every call
// the probe saw, the game frame, how many calls that frame had had with this
// one, the engine clock and the engine's score read as the call began, and,
// for an answered call, how many of Rewired's button and axis reads for the
// action it answered.
export interface ReadRow {
    read: number;
    frame: number;
    read_in_frame: number;
    clock_ms: number;
    score: number;
    answered: boolean;
    button_answers: number;
    axis_answers: number;
    thread: number;
}

function needNumber(m: { [key: string]: unknown }, key: string, whole: boolean,
                    least: number): number {
    const v = m[key];
    if (typeof v !== "number" || !Number.isFinite(v) || (whole && !Number.isInteger(v))
        || v < least) {
        throw new Error(`read_probe needs ${whole ? "a whole number" : "a number"} "${key}" `
                        + `of ${least} or more, not ${JSON.stringify(v)}`);
    }
    return v;
}

// The message's probe fields. Refuses any that is missing or out of range.
export function readProbeConfig(m: { [key: string]: unknown }): ReadProbeConfig {
    const answerRead = m.answer_read;
    if (answerRead !== ANSWER_DOWN && answerRead !== ANSWER_HELD) {
        throw new Error(`read_probe needs an "answer_read" of "${ANSWER_DOWN}" or `
                        + `"${ANSWER_HELD}", not ${JSON.stringify(answerRead)}`);
    }
    return {
        answerRead,
        action: needNumber(m, "action", true, 0),
        axis: needNumber(m, "axis", false, 0),
        atMs: needNumber(m, "at_ms", false, 0),
        reads: needNumber(m, "reads", true, 1),
        contextReads: needNumber(m, "context_reads", true, 0),
    };
}

// pad_read.json's slot 53 fields, as the read_probe message carries the file.
export interface Slot53Block {
    module: string;
    slot53_rva: string;
    slot53_entry_expect: string;
}

// Slot 53's code address: the module's base plus the file's RVA.
export function slot53Address(block: Slot53Block): NativePointer {
    const rva = block.slot53_rva;
    if (typeof rva !== "string" || !/^0x[0-9A-Fa-f]+$/.test(rva)) {
        throw new Error(`read_probe: slot53_rva is not a hex number: ${JSON.stringify(rva)}`);
    }
    return Process.getModuleByName(block.module).base.add(parseInt(rva, HEX_BASE));
}

// The bytes at `at`, as many as `expect` lists, written the way the file
// writes them, and whether they are the file's.
export function entryBytes(at: NativePointer, expect: string): { found: string; same: boolean } {
    if (typeof expect !== "string" || !/^[0-9A-Fa-f]{2}( [0-9A-Fa-f]{2})*$/.test(expect)) {
        throw new Error(`read_probe: slot53_entry_expect is not a list of bytes: `
                        + `${JSON.stringify(expect)}`);
    }
    const want = expect.split(" ").map((b) => parseInt(b, HEX_BASE));
    const got = Array.from(new Uint8Array(at.readByteArray(want.length) as ArrayBuffer));
    const found = got.map((b) => b.toString(HEX_BASE).toUpperCase().padStart(HEX_DIGITS, "0"))
        .join(" ");
    return { found, same: got.length === want.length && got.every((b, i) => b === want[i]) };
}

// The action id a hooked Rewired.Player read of one action is handed: the
// player comes first and the action id second.
export function actionOf(args: InvocationArguments): number {
    return args[1].toInt32();
}

// Sets a hooked bool method's return to true. Rewired's button reads return
// a bool in the low byte of the integer return register.
export function answerTrue(retval: InvocationReturnValue): void {
    retval.replace(ptr(1));
}

// The probe. Each slot-53 call goes through enter and leave on the thread it
// runs on. A call answers when it is one of `reads` calls in a row starting
// at the first whose engine clock is at or past at_ms; the frame the hooks
// went in on is skipped, since the hooks did not see all of it. While an
// answered call runs, Rewired's read for the action on that same thread
// answers true and its axis read answers the message's axis. The log keeps
// the contextReads calls before the first answer, every answered call, and
// the contextReads calls after the last.
export class ReadProbe {
    readonly cfg: ReadProbeConfig;
    readonly rows: ReadRow[] = [];
    seen = 0;
    private before: ReadRow[] = [];
    private answered = 0;
    private after = 0;
    private skipFrame: number | null = null;
    private lastFrame: number | null = null;
    private inFrame = 0;
    private current: ReadRow | null = null;
    private currentThread: number | null = null;

    constructor(cfg: ReadProbeConfig) {
        this.cfg = cfg;
    }

    // The frame the hooks go in on: no call of it is answered or logged.
    start(frame: number): void {
        this.skipFrame = frame;
    }

    // True once the log holds every row it will keep.
    get done(): boolean {
        return this.answered >= this.cfg.reads && this.after >= this.cfg.contextReads;
    }

    enter(thread: number, frame: number, clockMs: number, score: number): void {
        this.current = null;
        this.currentThread = thread;
        if (this.skipFrame === null || frame <= this.skipFrame) {
            return;
        }
        this.seen++;
        this.inFrame = frame === this.lastFrame ? this.inFrame + 1 : 1;
        this.lastFrame = frame;
        const answers = this.answered < this.cfg.reads
            && (this.answered > 0 || clockMs >= this.cfg.atMs);
        const row: ReadRow = {
            read: this.seen, frame, read_in_frame: this.inFrame, clock_ms: clockMs, score,
            answered: answers, button_answers: 0, axis_answers: 0, thread,
        };
        if (answers) {
            if (this.answered === 0) {
                this.rows.push(...this.before);
                this.before = [];
            }
            this.answered++;
            this.rows.push(row);
            this.current = row;
        } else if (this.answered === 0) {
            this.before.push(row);
            if (this.before.length > this.cfg.contextReads) {
                this.before.shift();
            }
        } else if (this.after < this.cfg.contextReads) {
            this.after++;
            this.rows.push(row);
        }
    }

    leave(thread: number): void {
        if (thread === this.currentThread) {
            this.current = null;
            this.currentThread = null;
        }
    }

    // Whether Rewired's button read of `action`, on `thread`, answers true.
    answerButton(thread: number, action: number): boolean {
        const row = this.current;
        if (row === null || thread !== this.currentThread || action !== this.cfg.action) {
            return false;
        }
        row.button_answers++;
        return true;
    }

    // The value Rewired's axis read of `action`, on `thread`, answers, or
    // null when it is left to Rewired.
    answerAxis(thread: number, action: number): number | null {
        const row = this.current;
        if (row === null || thread !== this.currentThread || action !== this.cfg.action) {
            return null;
        }
        row.axis_answers++;
        return this.cfg.axis;
    }
}
