// The press scheduler: given the whole press schedule once, it is called once
// per pad read (the drums player's slot 53, IN-113 and IN-114 on
// docs/clone-hero/07-internals.md) and says which kit elements the game is
// answered "down" for on this read, which go back up, and what to report. It
// holds design points 2 and 5 of
// docs/superpowers/plans/2026-11-12-in-game-press-timing.md (removed; git show b971b235:docs/superpowers/plans/2026-11-12-in-game-press-timing.md); D339
// in docs/audit/2026-10-03-fix-decisions.md holds the user's answers it follows.
//
// It is plain code with no game in it: no Frida, no il2cpp, no reads of its
// own. kit.ts reads the clock and the score at each pad read and answers the
// game's reads; tools/ch_mcp/tests/test_press_schedule.py (removed; git show b205e16ed:tools/ch_mcp/tests/test_press_schedule.py) drives it with plain
// Node. It holds no number of its own: the start lead, the score delay, the
// cap, the stall, the jump-back tolerance, the pad path and the kick's
// elements all come in the play message.
//
// ---- The contract (kit.ts and kit_tools.py (removed; git show b205e16ed:tools/ch_mcp/kit_tools.py) both use these names) ----
//
// The play message's fields (PlayConfig), every time in ms:
//   entries         the schedule, a list of Entry
//   pad_path        which Rewired read slot 53 asks the pads with: the word
//                   "GetButtonDown" or "GetButton" (IN-118), as kit.ts's pad
//                   read found it. Required; there is no default
//   kick_elements   the kit element ids slot 53 reads with GetButtonDown on
//                   either path (the kick, IN-118), a list of whole numbers
//   start_lead_ms   on the first frame, heads whose at_ms is less than this
//                   ahead of the clock are skipped, with their later groups
//   score_delay_ms  how long after a release the score after is read
//   cap_ms          wall time from the first frame after which play stops
//   stall_ms        wall time the clock may hold still before play stops,
//                   counted once the clock has first moved (see stopFor)
//   jump_back_ms    how far the clock may fall back before play stops
// The clock's and the score's addresses are kit.ts's, not this class's.
//
// ---- Which pad read a press goes down on ----
//
// A pad answered inside slot 53 is judged in that same engine update, at the
// engine clock it holds then (IN-114). kit.ts reads that clock as slot 53 is
// entered and hands it to step(), so the clock step() gets is the exact time
// a press answered on this read is judged at. Nothing is predicted, and how
// long a frame takes changes nothing.
//
// An entry goes down on the first pad read that is inside its band, at or
// past its at_ms when it has one, and after its order allows (the rule of
// docs/plans/2026-11-27-press-schedule-bands.md, "The press rule"). The band
// and the aim are the schedule's engine values; the scheduler only tests the
// read it is on against them, and works out no band of its own. An entry
// with no band is tested against its at_ms alone.
//
// A read past the band's back edge still sends the entry: a long frame that
// skipped the whole band presses it late, on the next read its order allows,
// and a "past_band" event names it (the user's answer 2 in that plan).
//
// Its order is three things. A later group of a chord goes down only on a
// read after the group it follows went down, so the activating gem goes first
// (SC-38). On each kit element the entries go down in chart order, by chord
// index: an entry waits while an earlier entry on one of its elements is
// still pending. And an entry goes down only on a read after each entry its
// after_act_seqs names went down, on whatever pads they are, so Star Power is
// on before a chord it pays is judged (SP-17, SP-19). It waits while such an
// entry is pending or went down on this same read. One skipped at load is not
// waited for. Which entries are named is the schedule's answer, carried by
// the play message; the scheduler works out none.
//
// A press is answered "down" on one read and goes back up on the next. When
// a pad may go down again is the game's rule (IN-119): on the GetButtonDown
// path a pad may be answered down on back-to-back reads; on the GetButton
// path a pad that went up on a read is answered not held on that read, so it
// may go down again only on the read after. The kick is read with
// GetButtonDown on both paths (IN-118), so its elements follow the
// GetButtonDown rule whatever the pad path. A press whose pad is still held
// waits for a later read.
//
// One Entry (one Press of tools/ch_probe/experiments/play_chart.py (removed; git show b205e16ed:tools/ch_probe/experiments/play_chart.py)), every
// time in song ms:
//   seq             the entry's sequence number, unique in the schedule
//   index           its chord's index
//   at_ms           its aim: the earliest time it should be judged at, or
//                   null for an entry the schedule gives no aim (it then
//                   goes on the first read inside its band, and needs one)
//   band            {from_ms, to_ms, from_strict}, or absent: the song times
//                   a read may judge it at. to_ms is inside; from_ms is
//                   inside unless from_strict
//   elements        the kit elements it presses, each {id, value}, as the
//                   kit's press message carries them; a number is also the
//                   strength GetAxis is answered with
//   after_seq       for a later order group, the seq of the group it goes
//                   down the read after; null for a head
//   after_act_seqs  the seqs of the activating entries it goes down a read
//                   after (the schedule's after_activations for its press);
//                   required, an empty list when there are none
// The message may also carry an entry's window (kit_tools.play_entry says
// what it sends); the scheduler does not read it.
//
// What step() and stop() return (Step):
//   write           [{seq, elements}] answered down on this read
//   release         [{seq, elements}] up from this read on
//   events          the reports below, in the order they happened
//
// The event kinds, each with `kind` set to its name:
//   "skipped"  once, on the first read: seqs (the skipped entries' seqs,
//              ascending),
//              count (how many), clock_ms (the first read's clock)
//   "past_band" on the read an entry goes down on, when that read's clock
//              is past its band's back edge: seq, index, band (as the
//              entry gave it) and clock_ms (the read's clock)
//   "sent"     one per entry that went down, once its score after is read,
//              or play stopped: seq, index, clock_ms_at_press (the clock of
//              its down read), down_frame and up_frame (the game frame of
//              its down read and of the read it went up on), down_ms, up_ms,
//              score_before (the score at its down read), score_after (the
//              score at the first read at least score_delay_ms after it went
//              up; null when play stopped first), frame_gap_ms (wall time
//              since the read before its down read; null on the first read),
//              and:
//                step_ms             null: no frame step is measured
//                predicted_judge_ms  null: no judge time is predicted
//                judged_ms           the clock of its down read, the song
//                                    time the game judged it at (IN-114)
//   "stop"     once, last: reason, frame (null for stop()), clock_ms (the
//              last clock seen), wall_ms
//
// The stop reasons:
//   "done"         every entry was reported
//   "past_end"     the first frame skipped every entry
//   "stopped"      stop() was called (the stop_play message, or teardown)
//   "cap"          cap_ms of wall time passed since the first frame
//   "frozen"       the clock held still for more than stall_ms of wall time,
//                  after it had first moved
//   "jumped_back"  the clock fell back by more than jump_back_ms; Python
//                  re-syncs by sending a fresh play
// Every stop lifts every element still down, in the same Step.

export interface Element {
    id: number;
    value: number | boolean;
}

export interface Band {
    from_ms: number;
    to_ms: number;
    from_strict: boolean;
}

export interface Entry {
    seq: number;
    index: number;
    at_ms: number | null;
    band: Band | null;
    elements: Element[];
    after_seq: number | null;
    after_act_seqs: number[];
}

// The first song time a read could send `e` at: its aim, or its band's front
// edge when that is later or it has no aim. The queues are ordered by it; a
// read at it may still be outside a strict front, which insideFront tests.
function startMs(e: Entry): number {
    if (e.band === null) {
        return e.at_ms as number;
    }
    return e.at_ms === null ? e.band.from_ms : Math.max(e.at_ms, e.band.from_ms);
}

// Whether a read at `nowMs` is at or past `e`'s aim and not before its band.
function mayGoAt(e: Entry, nowMs: number): boolean {
    if (e.at_ms !== null && nowMs < e.at_ms) {
        return false;
    }
    if (e.band === null) {
        return true;
    }
    return e.band.from_strict ? nowMs > e.band.from_ms : nowMs >= e.band.from_ms;
}

function pastBand(e: Entry, nowMs: number): boolean {
    return e.band !== null && nowMs > e.band.to_ms;
}

// The two Rewired reads slot 53 may ask the pads with (IN-118).
export const PAD_PATH_DOWN = "GetButtonDown";
export const PAD_PATH_HELD = "GetButton";
export type PadPath = typeof PAD_PATH_DOWN | typeof PAD_PATH_HELD;

export interface PlayConfig {
    entries: Entry[];
    pad_path: PadPath;
    kick_elements: number[];
    start_lead_ms: number;
    score_delay_ms: number;
    cap_ms: number;
    stall_ms: number;
    jump_back_ms: number;
}

export interface Write {
    seq: number;
    elements: Element[];
}

export interface Step {
    write: Write[];
    release: Write[];
    events: object[];
}

type State = "pending" | "down" | "up" | "done";
type Outcome = "sent" | "skipped" | null;

interface Slot {
    entry: Entry;
    state: State;
    outcome: Outcome;
    clockMs: number | null;
    downFrame: number | null;
    downMs: number | null;
    upFrame: number | null;
    upMs: number | null;
    scoreBefore: number | null;
    frameGapMs: number | null;
    // The pad read it went down on, counted from the play's first.
    downRead: number | null;
    judgedMs: number | null;
    // Its place in `slots`' order, which the releases and reports of one
    // frame keep.
    order: number;
    // Element id -> the entry before it on that element in chart order.
    padBefore: Map<number, Slot>;
}

// The entry keys of older contracts. A sender that still gives one was built
// for a contract the scheduler no longer follows, and is refused rather than
// half read: last_send_ms and after_ms went with the frame pick, and
// no_frame_aim_ms and end_read_after went with the fallback read and the
// Star Power end retime.
const RETIRED_ENTRY_KEYS = ["last_send_ms", "after_ms", "no_frame_aim_ms", "end_read_after"];

function readPadPath(raw: unknown): PadPath {
    if (raw !== PAD_PATH_DOWN && raw !== PAD_PATH_HELD) {
        fail(`"pad_path" is "${PAD_PATH_DOWN}" or "${PAD_PATH_HELD}", as the pad read found it; `
             + `a play with no pad path is refused: ${JSON.stringify(raw)}`);
    }
    return raw;
}

function readElementIds(raw: unknown, key: string): Set<number> {
    if (!Array.isArray(raw) || raw.some((id) => !Number.isInteger(id))) {
        fail(`"${key}" is a list of whole element ids: ${JSON.stringify(raw)}`);
    }
    return new Set(raw as number[]);
}

function fail(what: string): never {
    throw new Error(`press schedule: ${what}`);
}

function isNumber(v: unknown): v is number {
    return typeof v === "number" && Number.isFinite(v);
}

function needNumber(o: { [key: string]: unknown }, key: string, where: string): number {
    const v = o[key];
    if (!isNumber(v)) {
        fail(`${where} needs a number "${key}": ${JSON.stringify(v)}`);
    }
    return v;
}

function maybeNumber(o: { [key: string]: unknown }, key: string, where: string): number | null {
    const v = o[key];
    if (v === undefined || v === null) {
        return null;
    }
    if (!isNumber(v)) {
        fail(`${where} has a "${key}" that is not a number: ${JSON.stringify(v)}`);
    }
    return v;
}

// One entry as the message gave it, checked and with its optional fields
// filled in as null.
function readEntry(raw: unknown): Entry {
    if (typeof raw !== "object" || raw === null) {
        fail(`an entry is an object: ${JSON.stringify(raw)}`);
    }
    const o = raw as { [key: string]: unknown };
    const where = `entry ${JSON.stringify(o.seq)}`;
    const seq = needNumber(o, "seq", where);
    const index = needNumber(o, "index", where);
    if (!Number.isInteger(seq) || !Number.isInteger(index)) {
        fail(`${where} needs a whole "seq" and "index"`);
    }
    const elements = o.elements;
    if (!Array.isArray(elements) || elements.length === 0) {
        fail(`${where} needs a list of elements`);
    }
    const checked = elements.map((e: unknown): Element => {
        const el = e as { [key: string]: unknown } | null;
        const ok = typeof el === "object" && el !== null && Number.isInteger(el.id)
            && (isNumber(el.value) || el.value === true);
        if (!ok) {
            fail(`${where} has an element that is not {id, value} with a number or true: `
                + JSON.stringify(e));
        }
        const good = e as { [key: string]: unknown };
        return { id: good.id as number, value: good.value as number | boolean };
    });
    for (const gone of RETIRED_ENTRY_KEYS) {
        if (o[gone] !== undefined) {
            fail(`${where} gives "${gone}", which the scheduler no longer reads; see the contract above`);
        }
    }
    const atMs = maybeNumber(o, "at_ms", where);
    const band = readBand(o.band, where);
    if (atMs === null && band === null) {
        fail(`${where} has no "at_ms" and no "band", so no read can be picked for it`);
    }
    return {
        seq, index,
        at_ms: atMs,
        band,
        elements: checked,
        after_seq: maybeNumber(o, "after_seq", where),
        after_act_seqs: readSeqList(o, "after_act_seqs", where),
    };
}

// A required list of whole seqs. A message with no such list was made before
// the field existed, so it is refused rather than read as an empty list.
function readSeqList(o: { [key: string]: unknown }, key: string, where: string): number[] {
    const v = o[key];
    if (!Array.isArray(v) || v.some((s) => !Number.isInteger(s))) {
        fail(`${where} needs a list of whole seqs "${key}"; make the play message again from a schedule `
             + `that holds it: ${JSON.stringify(v)}`);
    }
    return v as number[];
}

// An entry's band as the message gave it, or null when it gives none.
function readBand(raw: unknown, where: string): Band | null {
    if (raw === undefined || raw === null) {
        return null;
    }
    if (typeof raw !== "object") {
        fail(`${where} has a "band" that is not an object: ${JSON.stringify(raw)}`);
    }
    const b = raw as { [key: string]: unknown };
    const fromMs = needNumber(b, "from_ms", `the band of ${where}`);
    const toMs = needNumber(b, "to_ms", `the band of ${where}`);
    if (typeof b.from_strict !== "boolean") {
        fail(`the band of ${where} needs a true or false "from_strict": `
             + JSON.stringify(b.from_strict));
    }
    if (toMs < fromMs) {
        fail(`the band of ${where} ends at ${toMs} before it starts at ${fromMs}`);
    }
    return { from_ms: fromMs, to_ms: toMs, from_strict: b.from_strict as boolean };
}

function readEntries(raw: unknown): Entry[] {
    if (!Array.isArray(raw)) {
        fail(`"entries" is a list: ${JSON.stringify(raw)}`);
    }
    const entries = raw.map(readEntry);
    const seen = new Set<number>();
    for (const e of entries) {
        if (seen.has(e.seq)) {
            fail(`seq ${e.seq} is listed twice`);
        }
        seen.add(e.seq);
    }
    return entries;
}

function freshSlot(entry: Entry, order: number): Slot {
    return {
        entry, state: "pending", outcome: null, clockMs: null, downFrame: null, downMs: null,
        upFrame: null, upMs: null, scoreBefore: null, frameGapMs: null,
        downRead: null, judgedMs: null, order, padBefore: new Map(),
    };
}

// Pending entries in the order they are looked at: by the first time a read
// could send them, then by seq.
function byPlan(a: Slot, b: Slot): number {
    return startMs(a.entry) - startMs(b.entry) || a.entry.seq - b.entry.seq;
}

// Chart order on one element: by chord index, then by seq.
function byChart(a: Slot, b: Slot): number {
    return a.entry.index - b.entry.index || a.entry.seq - b.entry.seq;
}

// Fills each slot's padBefore from the chart order of every element.
function linkPads(slots: Iterable<Slot>): void {
    const onElement = new Map<number, Slot[]>();
    for (const s of slots) {
        for (const el of s.entry.elements) {
            const list = onElement.get(el.id);
            if (list === undefined) {
                onElement.set(el.id, [s]);
            } else {
                list.push(s);
            }
        }
    }
    for (const [id, list] of onElement) {
        list.sort(byChart);
        for (let k = 1; k < list.length; k++) {
            list[k].padBefore.set(id, list[k - 1]);
        }
    }
}

// Whether an entry before `s` on one of its elements is still pending. A
// skipped entry is passed over to the one before it.
function waitsOnPad(s: Slot): boolean {
    for (const [id, first] of s.padBefore) {
        let p: Slot | undefined = first;
        while (p !== undefined && p.outcome === "skipped") {
            p = p.padBefore.get(id);
        }
        if (p !== undefined && p.state === "pending") {
            return true;
        }
    }
    return false;
}

function byOrder(a: Slot, b: Slot): number {
    return a.order - b.order;
}

export class PressSchedule {
    padPath: PadPath;
    kickElements: Set<number>;
    // How many pad reads step() has been called for.
    reads: number;
    startLeadMs: number;
    scoreDelayMs: number;
    capMs: number;
    stallMs: number;
    jumpBackMs: number;
    readScore: () => number;
    slots: Map<number, Slot>;
    // Element id -> the seq holding it down.
    held: Map<number, number>;
    startWall: number | null;
    lastWall: number | null;
    lastClock: number | null;
    lastMove: number | null;
    stopReason: string | null;
    // Whether the clock has moved since the first frame. Until it has, a
    // still clock is a song held before its release, not a stall.
    clockMoved: boolean;
    // The queues a frame reads instead of every slot, so its work follows the
    // presses near the clock, not the schedule's length. queue() builds them
    // at load and step() keeps them.
    //   heads       pending heads by plan, from headsFrom on; slots done
    //               since are dropped as a frame's walk reaches them, and
    //               until then keep their place, so heads[headsFrom..] stays
    //               in byPlan order. The first frame's skip reads it too
    //   waiting     head seq -> its pending later groups, while it is pending
    //   ready       pending later groups whose head is settled
    //   down, up    slots down on the last read, and up but not yet reported
    //   open       how many slots are not yet reported
    heads: Slot[];
    headsFrom: number;
    waiting: Map<number, Slot[]>;
    ready: Set<Slot>;
    down: Set<Slot>;
    up: Set<Slot>;
    open: number;
    // How many slots the last step() looked at, counting each look; the test
    // of a frame's cost reads it.
    examined: number;

    // `config` is the play message; `readScore` reads the game's score, and
    // is called at most once per step.
    constructor(config: PlayConfig, readScore: () => number) {
        const c = config as unknown as { [key: string]: unknown };
        // The play's own hold went with the frame pick: how soon a pad goes
        // down again is the game's rule for its pad path (IN-119).
        if (c.hold_frames !== undefined) {
            fail(`play gives "hold_frames", which the pad path replaced; see the contract above`);
        }
        this.padPath = readPadPath(c.pad_path);
        this.kickElements = readElementIds(c.kick_elements, "kick_elements");
        this.reads = 0;
        this.startLeadMs = needNumber(c, "start_lead_ms", "play");
        this.scoreDelayMs = needNumber(c, "score_delay_ms", "play");
        this.capMs = needNumber(c, "cap_ms", "play");
        this.stallMs = needNumber(c, "stall_ms", "play");
        this.jumpBackMs = needNumber(c, "jump_back_ms", "play");
        this.readScore = readScore;
        const entries = readEntries(c.entries);
        this.slots = new Map(entries.map((e, i): [number, Slot] => [e.seq, freshSlot(e, i)]));
        this.checkHeads(this.slots);
        linkPads(this.slots.values());
        this.held = new Map();
        this.startWall = null;
        this.lastWall = null;
        this.lastClock = null;
        this.lastMove = null;
        this.stopReason = null;
        this.clockMoved = false;
        this.heads = [];
        this.headsFrom = 0;
        this.waiting = new Map();
        this.ready = new Set();
        this.down = new Set();
        this.up = new Set();
        this.open = 0;
        this.examined = 0;
        this.queue();
    }

    // Builds the pending queues from `slots`, at load.
    queue(): void {
        const heads: Slot[] = [];
        this.waiting = new Map();
        this.ready = new Set();
        this.open = 0;
        for (const s of this.slots.values()) {
            this.open += 1;
            const head = s.entry.after_seq;
            if (head === null) {
                heads.push(s);
            } else {
                const list = this.waiting.get(head);
                if (list === undefined) {
                    this.waiting.set(head, [s]);
                } else {
                    list.push(s);
                }
            }
        }
        this.heads = heads.sort(byPlan);
        this.headsFrom = 0;
    }

    // A slot leaves the pending queues for good.
    markDone(s: Slot): void {
        s.state = "done";
        this.open -= 1;
        this.ready.delete(s);
        this.up.delete(s);
    }

    // `s` has its outcome: its later groups stop waiting on it, and are
    // returned.
    settle(s: Slot): Slot[] {
        const list = this.waiting.get(s.entry.seq);
        if (list === undefined) {
            return [];
        }
        this.waiting.delete(s.entry.seq);
        const out: Slot[] = [];
        for (const f of list) {
            this.examined += 1;
            if (f.state === "pending") {
                this.ready.add(f);
                out.push(f);
            }
        }
        return out;
    }

    // The pending slots that may act on this read, by plan: the heads whose
    // startMs the read's clock has reached, and the later groups whose head
    // is settled.
    candidates(nowMs: number): Slot[] {
        const live: Slot[] = [];
        let j = this.headsFrom;
        while (j < this.heads.length && startMs(this.heads[j].entry) <= nowMs) {
            this.examined += 1;
            if (this.heads[j].state === "pending") {
                live.push(this.heads[j]);
            }
            j += 1;
        }
        // The live ones move up against the first head not yet reached, in
        // their order, so the done ones fall out of the queue.
        const from = j - live.length;
        for (let k = 0; k < live.length; k++) {
            this.heads[from + k] = live[k];
        }
        this.headsFrom = from;
        const out = [...live];
        for (const s of this.ready) {
            out.push(s);
        }
        return out.sort(byPlan);
    }

    // Every later group names a head the schedule holds, and every entry an
    // after_act_seqs list names is another entry the schedule holds.
    checkHeads(slots: Map<number, Slot>): void {
        for (const s of slots.values()) {
            const head = s.entry.after_seq;
            if (head !== null && (head === s.entry.seq || !slots.has(head))) {
                fail(`entry ${s.entry.seq} follows seq ${head}, which the schedule does not hold`);
            }
            for (const act of s.entry.after_act_seqs) {
                if (act === s.entry.seq || !slots.has(act)) {
                    fail(`entry ${s.entry.seq} waits for the activating seq ${act}, which the schedule `
                         + `does not hold`);
                }
            }
        }
    }

    // Whether an entry `s` names in after_act_seqs holds it on this read:
    // one still pending, or one that went down on this same read. One that
    // was skipped at load is not waited for.
    waitsOnActivation(s: Slot, read: number): boolean {
        for (const seq of s.entry.after_act_seqs) {
            const act = this.slots.get(seq) as Slot;
            if (act.outcome === "skipped") {
                continue;
            }
            if (act.state === "pending" || read <= (act.downRead as number)) {
                return true;
            }
        }
        return false;
    }

    // One pad read: `frame` is the game frame it runs in, `clockMs` the
    // engine clock as the read is entered, which is the song time a press
    // answered on it is judged at (IN-114), and `wallMs` the wall time, both
    // in ms.
    step(frame: number, clockMs: number, wallMs: number): Step {
        const out: Step = { write: [], release: [], events: [] };
        this.examined = 0;
        if (this.stopReason !== null) {
            return out;
        }
        const read = this.reads;
        this.reads += 1;
        const gap = this.lastWall === null ? null : wallMs - this.lastWall;
        this.lastWall = wallMs;
        let score: number | null = null;
        const scoreNow = (): number => {
            if (score === null) {
                score = this.readScore();
            }
            return score;
        };

        if (this.startWall === null) {
            this.startWall = wallMs;
            this.lastClock = clockMs;
            this.lastMove = wallMs;
            this.skipAtLoad(clockMs, out);
            if (this.allReported()) {
                this.finish("past_end", frame, clockMs, wallMs, out);
                return out;
            }
        } else {
            const reason = this.stopFor(clockMs, wallMs);
            if (reason !== null) {
                this.finish(reason, frame, clockMs, wallMs, out);
                return out;
            }
        }

        // A press answered on this read is judged at this read's clock.
        const now = clockMs;

        // Every press down on the read before goes up first. On the
        // GetButton path slot 53 needs a read that sees a pad not held before
        // it counts that pad again, so a pad that goes up on this read takes
        // no new press until the next one; the kick, read with GetButtonDown
        // on both paths, and every pad on the GetButtonDown path may go down
        // again at once (IN-118, IN-119).
        const busy = new Set<number>();
        const lifting: Slot[] = [];
        for (const s of this.down) {
            this.examined += 1;
            if (read > (s.downRead as number)) {
                lifting.push(s);
            }
        }
        for (const s of lifting.sort(byOrder)) {
            this.lift(s, frame, wallMs, out);
            if (this.padPath === PAD_PATH_HELD) {
                for (const e of s.entry.elements) {
                    if (!this.kickElements.has(e.id)) {
                        busy.add(e.id);
                    }
                }
            }
        }

        const pending = this.candidates(now);
        // A slot sent on this frame frees its later groups; they go down on a
        // later read, so this frame looks at none of them.
        for (let i = 0; i < pending.length; i++) {
            const s = pending[i];
            this.examined += 1;
            const e = s.entry;
            if (!mayGoAt(e, now)) {
                continue;
            }
            if (e.after_seq !== null) {
                // A later group goes down the read after the group it
                // follows, so the game scores the groups in order (SC-38 on
                // docs/clone-hero/06-scoring.md).
                const head = this.slots.get(e.after_seq) as Slot;
                if (head.outcome !== "sent") {
                    fail(`entry ${e.seq} is ready but the group it follows, seq ${e.after_seq}, `
                         + `was not sent`);
                }
                if (read <= (head.downRead as number)) {
                    continue;
                }
            }
            if (e.elements.some((el) => this.held.has(el.id) || busy.has(el.id))) {
                continue;
            }
            if (waitsOnPad(s)) {
                continue;
            }
            // A chord an activation pays goes down on a read after that
            // activation's activating gem, on every pad, so the gem has
            // turned Star Power on before it is judged (SP-17 and SP-19 on
            // docs/clone-hero/05-star-power.md).
            if (this.waitsOnActivation(s, read)) {
                continue;
            }
            s.state = "down";
            this.ready.delete(s);
            this.down.add(s);
            s.outcome = "sent";
            s.clockMs = clockMs;
            s.downFrame = frame;
            s.downRead = read;
            s.downMs = wallMs;
            s.scoreBefore = scoreNow();
            s.frameGapMs = gap;
            s.judgedMs = now;
            for (const el of e.elements) {
                this.held.set(el.id, e.seq);
                busy.add(el.id);
            }
            out.write.push({ seq: e.seq, elements: e.elements });
            if (pastBand(e, now)) {
                out.events.push({ kind: "past_band", seq: e.seq, index: e.index, band: e.band,
                                  clock_ms: clockMs });
            }
            this.settle(s);
        }

        const reporting: Slot[] = [];
        for (const s of this.up) {
            this.examined += 1;
            if (wallMs >= (s.upMs as number) + this.scoreDelayMs) {
                reporting.push(s);
            }
        }
        for (const s of reporting.sort(byOrder)) {
            this.markDone(s);
            out.events.push(this.event(s, scoreNow()));
        }

        if (this.allReported()) {
            this.finish("done", frame, clockMs, wallMs, out);
        }
        return out;
    }

    // Ends play at once, outside any frame: the stop_play message and
    // teardown.
    stop(wallMs: number): Step {
        const out: Step = { write: [], release: [], events: [] };
        if (this.stopReason === null) {
            this.finish("stopped", null, this.lastClock, wallMs, out);
        }
        return out;
    }

    // Why play stops on this frame, or null. The cap comes first, as
    // play_chords asks it before each clock read; the jump back and the
    // stall follow in live.StoppedCheck's order. The stall counts only once
    // the clock has moved: a play can start on a song held still before its
    // release (ch_run_chart's held path), and the hold is not a stall. Every
    // other play starts after the engine search saw the clock move, so its
    // clock moves on its next frame and its stall counts from there as
    // before. The cap counts from the first frame either way.
    stopFor(clockMs: number, wallMs: number): string | null {
        if (wallMs - (this.startWall as number) >= this.capMs) {
            return "cap";
        }
        if (clockMs < (this.lastClock as number) - this.jumpBackMs) {
            return "jumped_back";
        }
        if (clockMs !== this.lastClock) {
            this.lastClock = clockMs;
            this.lastMove = wallMs;
            this.clockMoved = true;
            return null;
        }
        if (this.clockMoved && wallMs - (this.lastMove as number) > this.stallMs) {
            return "frozen";
        }
        return null;
    }

    // On the first frame: every head whose at_ms is less than the start
    // lead ahead of the clock, and every later group of a skipped entry,
    // since a later group goes only after the group it follows went down.
    // The heads skipped are the front of `heads`.
    skipAtLoad(clockMs: number, out: Step): void {
        const seqs: number[] = [];
        const skipped: Slot[] = [];
        const skip = (s: Slot): void => {
            this.markDone(s);
            s.outcome = "skipped";
            seqs.push(s.entry.seq);
            skipped.push(s);
        };
        for (const s of this.heads) {
            this.examined += 1;
            if (!(startMs(s.entry) < clockMs + this.startLeadMs)) {
                break;
            }
            skip(s);
        }
        for (let k = 0; k < skipped.length; k++) {
            for (const f of this.settle(skipped[k])) {
                skip(f);
            }
        }
        seqs.sort((a, b) => a - b);
        out.events.push({ kind: "skipped", seqs, count: seqs.length, clock_ms: clockMs });
    }

    lift(s: Slot, frame: number | null, wallMs: number, out: Step): void {
        s.state = "up";
        this.down.delete(s);
        this.up.add(s);
        s.upFrame = frame;
        s.upMs = wallMs;
        for (const el of s.entry.elements) {
            if (this.held.get(el.id) === s.entry.seq) {
                this.held.delete(el.id);
            }
        }
        out.release.push({ seq: s.entry.seq, elements: s.entry.elements });
    }

    allReported(): boolean {
        return this.open === 0;
    }

    // Lifts every element still down, reports every written entry not yet
    // reported (its score after unread), then the stop.
    finish(reason: string, frame: number | null, clockMs: number | null, wallMs: number,
           out: Step): void {
        for (const s of [...this.down].sort(byOrder)) {
            this.examined += 1;
            this.lift(s, frame, wallMs, out);
        }
        for (const s of [...this.up].sort(byOrder)) {
            this.examined += 1;
            this.markDone(s);
            out.events.push(this.event(s, null));
        }
        this.stopReason = reason;
        out.events.push({ kind: "stop", reason, frame, clock_ms: clockMs, wall_ms: wallMs });
    }

    event(s: Slot, scoreAfter: number | null): object {
        return {
            kind: s.outcome,
            seq: s.entry.seq,
            index: s.entry.index,
            clock_ms_at_press: s.clockMs,
            down_frame: s.downFrame,
            up_frame: s.upFrame,
            down_ms: s.downMs,
            up_ms: s.upMs,
            score_before: s.scoreBefore,
            score_after: scoreAfter,
            frame_gap_ms: s.frameGapMs,
            step_ms: null,
            predicted_judge_ms: null,
            judged_ms: s.judgedMs,
        };
    }
}
