// The miss trace: a hook on the drum engine's miss handler for one
// ch_run_chart play, which kit.ts starts and stops on its miss_trace_start
// and miss_trace_stop messages. Every address, name and offset comes in the
// start message, which carries tools/ch_mcp/miss_trace.json whole;
// docs/clone-hero/07-internals.md, IN-104, says what the handler does.
//
// The hook is on entry only, so no return address is replaced: a call's
// outcome is the note's state word, read when the next call enters, or at
// the stop for the last one, because the handler has returned by then. The
// engine clock is read at the address the message gives, as the kit's play
// reads it (D339 item 4); the note's fields are read at the offsets their
// names resolve to, and the start refuses when a name resolves to another
// offset than the file lists. It lives apart from kit.ts so the kit's one
// GameManager.Update hook stays the only hook kit.ts places itself.

import "frida-il2cpp-bridge";

// One row's values, in this order; kit_tools.py's MISS_ROW_FIELDS must match.
export const MISS_ROW_FIELDS = ["note_time_s", "pad", "state_at_entry", "state_after",
                                "engine_clock_s", "frame"];
// Where state_after sits in a row.
const STATE_AFTER = MISS_ROW_FIELDS.indexOf("state_after");
const HEX_BASE = 16;

export interface MissBlock {
    module: string;
    handler_rva: string;
    entry_expect: string;
    note_image: string;
    note_class: string;
    note_fields: { [key: string]: { name: string; offset: string } };
}

interface MissTrace {
    listener: InvocationListener | null;
    engine: NativePointer;
    clock: NativePointer;
    timeOffset: number;
    padOffset: number;
    stateOffset: number;
    rows: number[][];
    // The note of the newest row, whose state_after is still to read.
    pending: NativePointer | null;
    otherEngine: number;
    errors: number;
    firstError: string | null;
}

let trace: MissTrace | null = null;

function hexOf(text: unknown, what: string): number {
    if (typeof text !== "string" || !/^0x[0-9A-Fa-f]+$/.test(text)) {
        throw new Error(`miss_trace_start: ${what} is not a hex number: ${JSON.stringify(text)}`);
    }
    return parseInt(text, HEX_BASE);
}

// The offset the note field `key` of the block resolves to by name, refused
// unless it is the offset the block lists.
function noteOffset(cls: Il2Cpp.Class, block: MissBlock, key: string): number {
    const spec = block.note_fields[key];
    if (spec === undefined) {
        throw new Error(`miss_trace_start: the block names no note field "${key}"`);
    }
    const listed = hexOf(spec.offset, `note field ${key}'s offset`);
    const found = cls.field(spec.name).offset;
    if (found !== listed) {
        throw new Error(`miss_trace_start: note field ${key} (${spec.name}) is at `
                        + `+0x${found.toString(HEX_BASE)}, not the listed ${spec.offset}`);
    }
    return found;
}

function missError(t: MissTrace, e: unknown): void {
    t.errors++;
    if (t.firstError === null) {
        t.firstError = `${e}`;
    }
}

// Reads the pending note's state word into the newest row. A read that fails
// leaves the row's state_after unread and counts as an error.
function settlePending(t: MissTrace): void {
    const note = t.pending;
    if (note === null) {
        return;
    }
    t.pending = null;
    try {
        t.rows[t.rows.length - 1][STATE_AFTER] = note.add(t.stateOffset).readU16();
    } catch (e) {
        missError(t, e);
    }
}

// Hooks the handler the block names for the run on `engine`, after checking
// its first bytes and the note's field offsets. `frame` gives the game's frame
// number. Returns where it hooked.
export function startMissTrace(block: MissBlock, engine: NativePointer, clock: NativePointer,
                               frame: () => number): string {
    if (trace !== null) {
        throw new Error("a miss trace is already in: send miss_trace_stop first");
    }
    const at = Process.getModuleByName(block.module).base.add(hexOf(block.handler_rva, "handler_rva"));
    const expect = block.entry_expect.split(" ").map((b) => parseInt(b, HEX_BASE));
    const found = Array.from(new Uint8Array(at.readByteArray(expect.length) as ArrayBuffer));
    if (found.some((b, i) => b !== expect[i])) {
        const shown = found.map((b) => b.toString(HEX_BASE).toUpperCase().padStart(2, "0")).join(" ");
        throw new Error(`miss_trace_start: the handler at ${at} starts ${shown}, not `
                        + `${block.entry_expect}; nothing hooked`);
    }
    const cls = Il2Cpp.domain.assembly(block.note_image).image.class(block.note_class);
    const t: MissTrace = {
        listener: null, engine, clock,
        timeOffset: noteOffset(cls, block, "time_s"), padOffset: noteOffset(cls, block, "pad"),
        stateOffset: noteOffset(cls, block, "state"), rows: [], pending: null,
        otherEngine: 0, errors: 0, firstError: null,
    };
    t.listener = Interceptor.attach(at, {
        onEnter(args) {
            try {
                settlePending(t);
                // The engine comes first and the note second (IN-104).
                if (!args[0].equals(t.engine)) {
                    t.otherEngine++;
                    return;
                }
                const note = args[1];
                t.rows.push([note.add(t.timeOffset).readDouble(), note.add(t.padOffset).readU16(),
                             note.add(t.stateOffset).readU16(), NaN, t.clock.readDouble(),
                             frame()]);
                t.pending = note;
            } catch (e) {
                missError(t, e);
            }
        },
    });
    trace = t;
    return `${at}`;
}

// How many calls the trace has seen so far.
export function missTraceCount(): object {
    const t = trace;
    return t === null ? { hooked: false } : { hooked: true, count: t.rows.length,
                                              other_engine: t.otherEngine, errors: t.errors };
}

// Whether a trace is in, so teardown knows to take it out.
export function missTraceIn(): boolean {
    return trace !== null;
}

// The miss_trace_stop reply; kit_tools.py's miss_csv_rows reads it. With no
// trace in, only `stopped` (false) is sent.
export interface MissTraceStop {
    stopped: boolean;
    columns?: string[];
    rows?: (number | null)[][];
    other_engine?: number;
    errors?: number;
    first_error?: string | null;
}

// Takes the hook out, reads the last call's state, and replies with every
// row. A state_after that could not be read goes as null.
export function stopMissTrace(): MissTraceStop {
    const t = trace;
    if (t === null) {
        return { stopped: false };
    }
    trace = null;
    if (t.listener !== null) {
        t.listener.detach();
    }
    settlePending(t);
    return {
        stopped: true, columns: MISS_ROW_FIELDS,
        rows: t.rows.map((r) => r.map((v) => (Number.isNaN(v) ? null : v))),
        other_engine: t.otherEngine, errors: t.errors, first_error: t.firstError,
    };
}
