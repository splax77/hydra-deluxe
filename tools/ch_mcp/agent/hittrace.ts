// The hit trace: hooks on four drum engine methods for one ch_run_chart play,
// which kit.ts starts and stops on its hit_trace_start and hit_trace_stop
// messages. It records which note each hit took, every overhit, every combo
// break and every activation, each with the engine clock and the frame.
// Every address, name and offset comes in the start message, which carries
// tools/ch_mcp/hit_trace.json whole and the note block of miss_trace.json;
// docs/clone-hero/07-internals.md, IN-122, says what each method takes.
//
// Every hook is on entry only, so no return address is replaced. The start
// checks every method's first bytes and every field's offset before it hooks
// anything, with the same two checks the miss trace makes (misstrace.ts). It
// lives apart from kit.ts so the kit's one GameManager.Update hook stays the
// only hook kit.ts places itself.

import "frida-il2cpp-bridge";
import { checkedEntry, fieldOffset, FieldSpecs, NoteBlock } from "./misstrace.js";

// One row's values for each kind, in this order; kit_tools.py's (removed; git show b205e16ed:tools/ch_mcp/kit_tools.py)
// HIT_TRACE_FIELDS must match.
export const HIT_ROW_FIELDS = ["note_time_s", "pad", "flags", "state_at_entry", "engine_pads",
                               "engine_clock_s", "frame"];
export const OVERHIT_ROW_FIELDS = ["pads", "engine_clock_s", "frame"];
export const BREAK_ROW_FIELDS = ["streak_before", "engine_clock_s", "frame"];
export const ACTIVATION_ROW_FIELDS = ["meter", "engine_clock_s", "frame"];

// The four kinds, by the key hit_trace.json's "methods" gives each.
export const HIT_TRACE_COLUMNS: { [kind: string]: string[] } = {
    hit: HIT_ROW_FIELDS,
    overhit: OVERHIT_ROW_FIELDS,
    combo_break: BREAK_ROW_FIELDS,
    activation: ACTIVATION_ROW_FIELDS,
};

const START = "hit_trace_start";
// The overhit's pads come in the low 16 bits of its second argument (a ushort).
const U16_LIMIT = 2 ** 16;

export interface HitBlock {
    module: string;
    methods: { [kind: string]: { rva: string; entry_expect: string } };
    engine_image: string;
    engine_class: string;
    engine_fields: FieldSpecs;
}

interface Offsets {
    noteTime: number;
    notePad: number;
    noteFlags: number;
    noteState: number;
    enginePads: number;
    streak: number;
    meter: number;
}

interface HitTrace {
    listeners: InvocationListener[];
    rows: { [kind: string]: number[][] };
    otherEngine: number;
    nullNote: number;
    errors: number;
    firstError: string | null;
}

let trace: HitTrace | null = null;

function hitError(t: HitTrace, e: unknown): void {
    t.errors++;
    if (t.firstError === null) {
        t.firstError = `${e}`;
    }
}

// The row each kind's hook writes for one call, from the call's arguments.
// The engine is the first argument of all four (IN-122).
function rowMakers(engine: NativePointer, clock: NativePointer, frame: () => number,
                   o: Offsets, t: HitTrace): { [kind: string]: (args: InvocationArguments) => number[] | null } {
    return {
        hit: (args) => {
            const note = args[1];
            // A null note has nothing to read; the drum hit tests for it
            // first too (IN-122).
            if (note.isNull()) {
                t.nullNote++;
                return null;
            }
            return [note.add(o.noteTime).readDouble(), note.add(o.notePad).readU16(),
                    note.add(o.noteFlags).readU32(), note.add(o.noteState).readU16(),
                    engine.add(o.enginePads).readU16(), clock.readDouble(), frame()];
        },
        overhit: (args) => [args[1].toUInt32() % U16_LIMIT, clock.readDouble(), frame()],
        combo_break: () => [engine.add(o.streak).readS32(), clock.readDouble(), frame()],
        activation: () => [engine.add(o.meter).readS64().toNumber(), clock.readDouble(), frame()],
    };
}

// Hooks the four methods the block names for the run on `engine`, after
// checking every method's first bytes and every field's offset; one refusal
// hooks nothing. `note` is miss_trace.json's note block. `frame` gives the
// game's frame number. Returns where each kind hooked.
export function startHitTrace(block: HitBlock, note: NoteBlock, engine: NativePointer,
                              clock: NativePointer, frame: () => number): { [kind: string]: string } {
    if (trace !== null) {
        throw new Error("a hit trace is already in: send hit_trace_stop first");
    }
    const kinds = Object.keys(HIT_TRACE_COLUMNS);
    const at: { [kind: string]: NativePointer } = {};
    for (const kind of kinds) {
        const spec = block.methods[kind];
        if (spec === undefined) {
            throw new Error(`${START}: the block names no method "${kind}"`);
        }
        at[kind] = checkedEntry(block.module, spec.rva, spec.entry_expect, `${kind} method`, START);
    }
    const noteCls = Il2Cpp.domain.assembly(note.note_image).image.class(note.note_class);
    const engineCls = Il2Cpp.domain.assembly(block.engine_image).image.class(block.engine_class);
    const noteField = (key: string) => fieldOffset(noteCls, note.note_fields, key, "note", START);
    const engineField = (key: string) => fieldOffset(engineCls, block.engine_fields, key, "engine",
                                                     START);
    const o: Offsets = {
        noteTime: noteField("time_s"), notePad: noteField("pad"), noteFlags: noteField("flags"),
        noteState: noteField("state"), enginePads: engineField("engine_pads"),
        streak: engineField("streak"), meter: engineField("meter"),
    };
    const t: HitTrace = { listeners: [], rows: {}, otherEngine: 0, nullNote: 0, errors: 0,
                          firstError: null };
    const makers = rowMakers(engine, clock, frame, o, t);
    try {
        for (const kind of kinds) {
            const rows: number[][] = [];
            t.rows[kind] = rows;
            const make = makers[kind];
            t.listeners.push(Interceptor.attach(at[kind], {
                onEnter(args) {
                    try {
                        if (!args[0].equals(engine)) {
                            t.otherEngine++;
                            return;
                        }
                        const row = make(args);
                        if (row !== null) {
                            rows.push(row);
                        }
                    } catch (e) {
                        hitError(t, e);
                    }
                },
            }));
        }
    } catch (e) {
        // A hook that would not go in takes the ones before it out with it.
        t.listeners.forEach((l) => l.detach());
        throw e;
    }
    trace = t;
    const shown: { [kind: string]: string } = {};
    kinds.forEach((kind) => { shown[kind] = `${at[kind]}`; });
    return shown;
}

// How many calls of each kind the trace has seen so far.
export function hitTraceCount(): object {
    const t = trace;
    if (t === null) {
        return { hooked: false };
    }
    const counts: { [kind: string]: number } = {};
    Object.keys(t.rows).forEach((kind) => { counts[kind] = t.rows[kind].length; });
    return { hooked: true, counts, other_engine: t.otherEngine, null_note: t.nullNote,
             errors: t.errors };
}

// Whether a trace is in, so teardown knows to take it out.
export function hitTraceIn(): boolean {
    return trace !== null;
}

// The hit_trace_stop reply; kit_tools.py's (removed; git show b205e16ed:tools/ch_mcp/kit_tools.py) hit_trace_rows reads it. With no
// trace in, only `stopped` (false) is sent.
export interface HitTraceStop {
    stopped: boolean;
    kinds?: { [kind: string]: { columns: string[]; rows: number[][] } };
    other_engine?: number;
    null_note?: number;
    errors?: number;
    first_error?: string | null;
}

// Takes every hook out and replies with every row of each kind.
export function stopHitTrace(): HitTraceStop {
    const t = trace;
    if (t === null) {
        return { stopped: false };
    }
    trace = null;
    t.listeners.forEach((l) => l.detach());
    const kinds: { [kind: string]: { columns: string[]; rows: number[][] } } = {};
    Object.keys(HIT_TRACE_COLUMNS).forEach((kind) => {
        kinds[kind] = { columns: HIT_TRACE_COLUMNS[kind], rows: t.rows[kind] || [] };
    });
    return { stopped: true, kinds, other_engine: t.otherEngine, null_note: t.nullNote,
             errors: t.errors, first_error: t.firstError };
}
