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
// game's reads; tools/ch_mcp/tests/test_press_schedule.py drives it with plain
// Node. It holds no number of its own: the start lead, the score delay, the
// cap, the stall, the jump-back tolerance, the pad path and the kick's
// elements all come in the play message.
//
// ---- The contract (kit.ts and kit_tools.py both use these names) ----
//
// The play message's fields (PlayConfig), every time in ms:
//   entries         the schedule, a list of Entry
//   pad_path        which Rewired read slot 53 asks the pads with: the word
//                   "GetButtonDown" or "GetButton" (IN-118), as kit.ts's pad
//                   read found it. Required; there is no default
//   kick_elements   the kit element ids slot 53 reads with GetButtonDown on
//                   either path (the kick, IN-118), a list of whole numbers
//   cymbal_elements the kit element ids bound to the cymbal actions slot 53
//                   asks on the GetButtonDown path only (IN-118), a list of
//                   whole numbers. On the GetButton path the play, and any
//                   retime, that presses one is refused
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
// An entry goes down on the first pad read whose clock is at or past its
// at_ms and inside its band and its window: the same pick as the keys
// route's play_chords in tools/ch_probe/experiments/play_chart.py. A read
// before the band fires nothing and marks nothing. The first read past the
// band's back edge marks the entry no_frame_in_band: it then goes down on the
// first read inside its window at or past no_frame_aim_ms when the entry
// gives one, else on that read itself, and its event says no_frame_in_band.
// An entry with no read left inside its window is not sent: it is dropped.
//
// A press is answered "down" on one read and goes back up on the next. When
// a pad may go down again is the game's rule (IN-119): on the GetButtonDown
// path a pad may be answered down on back-to-back reads; on the GetButton
// path a pad that went up on a read is answered not held on that read, so it
// may go down again only on the read after. The kick is read with
// GetButtonDown on both paths (IN-118), so its elements follow the
// GetButtonDown rule whatever the pad path.
//
// One Entry (one Press of tools/ch_probe/experiments/play_chart.py), every
// time in song ms:
//   seq             the entry's sequence number, unique in the schedule
//   index           its chord's index
//   at_ms           the time it should be judged at (the schedule's chord
//                   time plus its aim_ms)
//   band            where it may be judged, {from_ms, to_ms, from_strict}:
//                   to_ms is inside, from_ms is inside unless from_strict.
//                   Optional; with none, the band is the window
//   window_from_ms  the front and back edge of its chord's hit window, both
//   window_to_ms    inside (TM-25). Optional, both or neither: a probe entry
//                   gives neither, and then fires on the first read at or
//                   past at_ms with no edge at all
//   no_frame_aim_ms once a read has come past the band, the time the
//                   fallback read waits for (a squeeze-in's plain fallback
//                   gives its chord's time); null or left out: the first
//                   read past the band. Only with a band
//   elements        the kit elements it presses, each {id, value}, as the
//                   kit's press message carries them; a number is also the
//                   strength GetAxis is answered with
//   after_seq       for a later order group, the seq of the group it goes
//                   down the read after; null for a head. A later group
//                   fires on the first read after that group's down read
//                   whose pads are free, and is dropped once a read is past
//                   its window's back edge
//   end_read_after  the chord whose Star Power end read retimes this entry
//                   (Press.end_read_after), or null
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
//   "sent"     one per entry that went down, once its score after is read,
//              or play stopped: seq, index, clock_ms_at_press (the clock of
//              its down read), down_frame and up_frame (the game frame of
//              its down read and of the read it went up on), down_ms, up_ms,
//              score_before (the score at its down read), score_after (the
//              score at the first read at least score_delay_ms after it went
//              up; null when play stopped first), frame_gap_ms (wall time
//              since the read before its down read; null on the first read),
//              agent_note, and:
//                step_ms             null: no frame step is measured
//                predicted_judge_ms  null: no judge time is predicted
//                judged_ms           the clock of its down read, the song
//                                    time the game judged it at (IN-114)
//                judged_in_band      whether judged_ms is inside its band
//                                    (its window when it has no band); null
//                                    with neither
//                no_frame_in_band    true when a read came past its band
//                                    first, and it took the fallback read
//   "dropped"  one per entry that came due with no read left inside its
//              window, and one per later group whose head was dropped: the
//              same fields as "sent", with clock_ms_at_press that of the
//              read it was dropped on, down_frame, up_frame, down_ms, up_ms,
//              judged_ms and judged_in_band null, and score_after equal to
//              score_before
//   "stop"     once, last: reason, frame (null for stop()), clock_ms (the
//              last clock seen), wall_ms
// agent_note is "" or "retime_missed": the entry has an end_read_after whose
// retime had not arrived when it came due.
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
//
// retime(read_after, entries, remove) applies the retime message Python posts
// after the end read after chord read_after; kit_tools.retime_message says
// what the message carries. A listed entry replaces its pending slot, a seq in
// `remove` deletes its pending slot, and every pending slot neither names
// stays as it is. A named entry that already fired, dropped or was skipped is
// ignored. It returns {removed, ignored}, each a list of seqs. A retime whose
// later groups would name a head the schedule no longer holds changes
// nothing. Its arrival is what clears retime_missed for that read.

export interface Element {
    id: number;
    value: number | boolean;
}

export interface Band {
    from_ms: number;
    to_ms: number;
    from_strict: boolean;
}

export interface Window {
    from_ms: number;
    to_ms: number;
}

export interface Entry {
    seq: number;
    index: number;
    at_ms: number;
    band: Band | null;
    window: Window | null;
    no_frame_aim_ms: number | null;
    elements: Element[];
    after_seq: number | null;
    end_read_after: number | null;
}

// The two Rewired reads slot 53 may ask the pads with (IN-118).
export const PAD_PATH_DOWN = "GetButtonDown";
export const PAD_PATH_HELD = "GetButton";
export type PadPath = typeof PAD_PATH_DOWN | typeof PAD_PATH_HELD;

export interface PlayConfig {
    entries: Entry[];
    pad_path: PadPath;
    kick_elements: number[];
    cymbal_elements: number[];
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

export interface Retimed {
    removed: number[];
    ignored: number[];
}

type State = "pending" | "down" | "up" | "done";
type Outcome = "sent" | "dropped" | "skipped" | null;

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
    note: string;
    // A read came past its band before it went down, so it takes the
    // fallback read.
    noFrameInBand: boolean;
    // The pad read it went down on, counted from the play's first.
    downRead: number | null;
    judgedMs: number | null;
    // Its place in `slots`' order, which the releases and reports of one
    // frame keep.
    order: number;
    // For a head, see wakeMs().
    wakeMs: number;
}

const RETIME_MISSED = "retime_missed";

function inWindow(w: Window | null, ms: number): boolean {
    return w === null || (ms >= w.from_ms && ms <= w.to_ms);
}

function beforeBand(b: Band, ms: number): boolean {
    return b.from_strict ? ms <= b.from_ms : ms < b.from_ms;
}

function inBand(b: Band, ms: number): boolean {
    return !beforeBand(b, ms) && ms <= b.to_ms;
}

// The band an entry is picked inside: its own, else its window, else none.
function bandOf(e: Entry): Band | null {
    if (e.band !== null) {
        return e.band;
    }
    return e.window === null ? null : { from_ms: e.window.from_ms, to_ms: e.window.to_ms, from_strict: false };
}

// Whether a head goes down on a read judged at `ms`: the first read at or
// past where it aims, inside its window, and inside its band unless a read
// has already come past the band (`fallback`). In its fallback it aims at
// no_frame_aim_ms when it gives one; with none, at the first read past the
// band, which is the read that turned it to its fallback.
function fires(e: Entry, fallback: boolean, ms: number): boolean {
    if (!inWindow(e.window, ms)) {
        return false;
    }
    if (fallback) {
        return e.no_frame_aim_ms === null || ms >= e.no_frame_aim_ms;
    }
    const b = bandOf(e);
    return ms >= e.at_ms && (b === null || inBand(b, ms));
}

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

// On the GetButton path slot 53 asks the cymbals by other actions than the
// ones the kit binds them to, and which would answer which cymbal is not
// read, so no entry there may press a cymbal (IN-118).
function refuseCymbalsOnHeldPath(path: PadPath, cymbals: Set<number>, entries: Entry[]): void {
    if (path !== PAD_PATH_HELD) {
        return;
    }
    for (const e of entries) {
        const hit = e.elements.find((el) => cymbals.has(el.id));
        if (hit !== undefined) {
            fail(`entry ${e.seq} presses cymbal element ${hit.id} on the ${PAD_PATH_HELD} pad path, `
                 + "where slot 53 asks the cymbals by other actions than the kit binds them to "
                 + "(IN-118 on docs/clone-hero/07-internals.md); refused");
        }
    }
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
    // The keys the frame pick replaced: a sender that still gives one was
    // built for the old contract, and is refused rather than half read.
    for (const gone of ["last_send_ms", "after_ms"]) {
        if (o[gone] !== undefined) {
            fail(`${where} gives "${gone}", which the frame pick replaced; see the contract above`);
        }
    }
    const band = readBand(o.band, where);
    const window = readWindow(o, where);
    const noFrameAim = maybeNumber(o, "no_frame_aim_ms", where);
    if (noFrameAim !== null && band === null) {
        fail(`${where} gives "no_frame_aim_ms" with no "band"`);
    }
    return {
        seq, index,
        at_ms: needNumber(o, "at_ms", where),
        band,
        window,
        no_frame_aim_ms: noFrameAim,
        elements: checked,
        after_seq: maybeNumber(o, "after_seq", where),
        end_read_after: maybeNumber(o, "end_read_after", where),
    };
}

function readBand(raw: unknown, where: string): Band | null {
    if (raw === undefined || raw === null) {
        return null;
    }
    if (typeof raw !== "object") {
        fail(`${where} has a "band" that is not an object: ${JSON.stringify(raw)}`);
    }
    const b = raw as { [key: string]: unknown };
    const fromMs = needNumber(b, "from_ms", `${where}'s band`);
    const toMs = needNumber(b, "to_ms", `${where}'s band`);
    if (typeof b.from_strict !== "boolean") {
        fail(`${where}'s band needs a true or false "from_strict": ${JSON.stringify(b.from_strict)}`);
    }
    if (fromMs > toMs) {
        fail(`${where}'s band starts after it ends: ${fromMs} > ${toMs}`);
    }
    return { from_ms: fromMs, to_ms: toMs, from_strict: b.from_strict };
}

function readWindow(o: { [key: string]: unknown }, where: string): Window | null {
    const fromMs = maybeNumber(o, "window_from_ms", where);
    const toMs = maybeNumber(o, "window_to_ms", where);
    if ((fromMs === null) !== (toMs === null)) {
        fail(`${where} needs both "window_from_ms" and "window_to_ms", or neither`);
    }
    if (fromMs === null || toMs === null) {
        return null;
    }
    if (fromMs > toMs) {
        fail(`${where}'s window starts after it ends: ${fromMs} > ${toMs}`);
    }
    return { from_ms: fromMs, to_ms: toMs };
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

// A retime's "remove": the seqs it takes out, each a whole number, none twice.
function readSeqs(raw: unknown): number[] {
    if (!Array.isArray(raw)) {
        fail(`"remove" is a list: ${JSON.stringify(raw)}`);
    }
    const seen = new Set<number>();
    for (const seq of raw) {
        if (!Number.isInteger(seq)) {
            fail(`"remove" holds seqs, each a whole number: ${JSON.stringify(seq)}`);
        }
        if (seen.has(seq)) {
            fail(`seq ${seq} is removed twice`);
        }
        seen.add(seq);
    }
    return raw as number[];
}

// A head that is not yet in its fallback pick does nothing on a read whose
// clock is below this: it cannot fire before its window's
// front edge (or, with no window, its band's front edge, or with neither its
// at_ms), and cannot turn to its fallback or be dropped before its band's or
// window's back edge. step() looks at no head before this, which is what keeps
// a frame's work to the presses near the clock.
function wakeMs(e: Entry): number {
    const b = bandOf(e);
    if (e.window !== null) {
        return Math.min(e.window.from_ms, (b as Band).to_ms);
    }
    return b === null ? e.at_ms : b.from_ms;
}

function freshSlot(entry: Entry, order: number): Slot {
    return {
        entry, state: "pending", outcome: null, clockMs: null, downFrame: null, downMs: null,
        upFrame: null, upMs: null, scoreBefore: null, frameGapMs: null, note: "",
        noFrameInBand: false, downRead: null, judgedMs: null,
        order, wakeMs: wakeMs(entry),
    };
}

// Pending entries in the order they are looked at: by planned judge time, so a
// head always comes before its later groups, then by seq.
function byPlan(a: Slot, b: Slot): number {
    return a.entry.at_ms - b.entry.at_ms || a.entry.seq - b.entry.seq;
}

function byOrder(a: Slot, b: Slot): number {
    return a.order - b.order;
}

function byWake(a: Slot, b: Slot): number {
    return a.wakeMs - b.wakeMs || byPlan(a, b);
}

// The first place at or after `from` in `list`, sorted by `order`, that does
// not come before `s`. Both orders end on seq, so no two slots tie.
function placeOf(list: Slot[], from: number, s: Slot, order: (a: Slot, b: Slot) => number): number {
    let lo = from;
    let hi = list.length;
    while (lo < hi) {
        const mid = (lo + hi) >> 1;
        if (order(list[mid], s) < 0) {
            lo = mid + 1;
        } else {
            hi = mid;
        }
    }
    return lo;
}

function insertSorted(list: Slot[], from: number, s: Slot, order: (a: Slot, b: Slot) => number): void {
    list.splice(placeOf(list, from, s, order), 0, s);
}

function removeSorted(list: Slot[], from: number, s: Slot, order: (a: Slot, b: Slot) => number,
                      what: string): void {
    const at = placeOf(list, from, s, order);
    if (list[at] !== s) {
        fail(`seq ${s.entry.seq} is pending but not at its place in ${what}`);
    }
    list.splice(at, 1);
}

export class PressSchedule {
    padPath: PadPath;
    kickElements: Set<number>;
    cymbalElements: Set<number>;
    // How many pad reads step() has been called for.
    reads: number;
    startLeadMs: number;
    scoreDelayMs: number;
    capMs: number;
    stallMs: number;
    jumpBackMs: number;
    readScore: () => number;
    slots: Map<number, Slot>;
    // The reads whose retime has arrived, by read_after chord.
    retimedReads: Set<number>;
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
    // at load; step() keeps them, and retime() changes them for the slots it
    // replaces or removes, leaving them as queue() would build them.
    //   heads       pending heads by wakeMs, from headsFrom on; slots done
    //               since are dropped as a frame's walk reaches them, and
    //               until then keep their place, so heads[headsFrom..] stays
    //               in byWake order
    //   planHeads   pending heads by plan, for the first frame's skip
    //   fallback    pending heads in their fallback pick
    //   waiting     head seq -> its pending later groups, while it is pending
    //   ready       pending later groups whose head is settled
    //   down, up    slots down on the last read, and up but not yet reported
    //   open       how many slots are not yet reported
    heads: Slot[];
    headsFrom: number;
    planHeads: Slot[];
    fallback: Set<Slot>;
    waiting: Map<number, Slot[]>;
    ready: Set<Slot>;
    down: Set<Slot>;
    up: Set<Slot>;
    open: number;
    nextOrder: number;
    // Head seq -> the seqs of every slot, in any state, whose after_seq names
    // it, so a retime checks a removed head without walking every slot.
    followers: Map<number, Set<number>>;
    // How many slots the last step() looked at, counting each look; the test
    // of a frame's cost reads it.
    examined: number;
    // How many slots the last retime() looked at, counting each look the way
    // `examined` does. The binary search that places a head in a sorted
    // queue is left out: it grows with the log of the queue's length, not
    // with the slots the retime names.
    retimeExamined: number;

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
        this.cymbalElements = readElementIds(c.cymbal_elements, "cymbal_elements");
        this.reads = 0;
        this.startLeadMs = needNumber(c, "start_lead_ms", "play");
        this.scoreDelayMs = needNumber(c, "score_delay_ms", "play");
        this.capMs = needNumber(c, "cap_ms", "play");
        this.stallMs = needNumber(c, "stall_ms", "play");
        this.jumpBackMs = needNumber(c, "jump_back_ms", "play");
        this.readScore = readScore;
        const entries = readEntries(c.entries);
        refuseCymbalsOnHeldPath(this.padPath, this.cymbalElements, entries);
        this.slots = new Map(entries.map((e, i): [number, Slot] => [e.seq, freshSlot(e, i)]));
        this.nextOrder = entries.length;
        this.checkHeads(this.slots);
        this.followers = new Map();
        for (const e of entries) {
            this.follow(e);
        }
        this.retimeExamined = 0;
        this.retimedReads = new Set();
        this.held = new Map();
        this.startWall = null;
        this.lastWall = null;
        this.lastClock = null;
        this.lastMove = null;
        this.stopReason = null;
        this.clockMoved = false;
        this.heads = [];
        this.headsFrom = 0;
        this.planHeads = [];
        this.fallback = new Set();
        this.waiting = new Map();
        this.ready = new Set();
        this.down = new Set();
        this.up = new Set();
        this.open = 0;
        this.examined = 0;
        this.queue();
    }

    // Builds the pending queues from `slots`, at load. The down and up
    // sets hold no pending slot, so a retime leaves them as they are.
    queue(): void {
        const heads: Slot[] = [];
        this.fallback = new Set();
        this.waiting = new Map();
        this.ready = new Set();
        this.open = 0;
        for (const s of this.slots.values()) {
            if (s.state !== "done") {
                this.open += 1;
            }
            if (s.state !== "pending") {
                continue;
            }
            const head = s.entry.after_seq;
            if (head === null) {
                heads.push(s);
                if (s.noFrameInBand) {
                    this.fallback.add(s);
                }
            } else if ((this.slots.get(head) as Slot).outcome === null) {
                const list = this.waiting.get(head);
                if (list === undefined) {
                    this.waiting.set(head, [s]);
                } else {
                    list.push(s);
                }
            } else {
                this.ready.add(s);
            }
        }
        this.planHeads = this.startWall === null ? [...heads].sort(byPlan) : [];
        this.heads = heads.sort(byWake);
        this.headsFrom = 0;
    }

    // A slot leaves the pending queues for good.
    markDone(s: Slot): void {
        s.state = "done";
        this.open -= 1;
        this.ready.delete(s);
        this.fallback.delete(s);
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
    // wakeMs the read's clock has reached, the heads in their fallback pick,
    // and the later groups whose head is settled.
    candidates(nowMs: number): Slot[] {
        const out: Slot[] = [];
        {
            const live: Slot[] = [];
            let j = this.headsFrom;
            while (j < this.heads.length && this.heads[j].wakeMs <= nowMs) {
                this.examined += 1;
                if (this.heads[j].state === "pending") {
                    live.push(this.heads[j]);
                }
                j += 1;
            }
            // The live ones move up against the first head not yet reached,
            // in their order, so the done ones fall out of the queue.
            const from = j - live.length;
            for (let k = 0; k < live.length; k++) {
                this.heads[from + k] = live[k];
            }
            this.headsFrom = from;
            for (const s of live) {
                if (!s.noFrameInBand) {
                    out.push(s);
                }
            }
        }
        for (const s of this.fallback) {
            out.push(s);
        }
        for (const s of this.ready) {
            out.push(s);
        }
        return out.sort(byPlan);
    }

    // Every later group names a head the schedule holds.
    checkHeads(slots: Map<number, Slot>): void {
        for (const s of slots.values()) {
            const head = s.entry.after_seq;
            if (head !== null && (head === s.entry.seq || !slots.has(head))) {
                fail(`entry ${s.entry.seq} follows seq ${head}, which the schedule does not hold`);
            }
        }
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
        // A slot settled on this frame frees its later groups; one that comes
        // after it by plan is looked at on this frame too, in its place.
        const settled = (s: Slot, at: number): void => {
            for (const f of this.settle(s)) {
                if (byPlan(f, s) > 0) {
                    let k = at + 1;
                    while (k < pending.length && byPlan(pending[k], f) < 0) {
                        k += 1;
                    }
                    pending.splice(k, 0, f);
                }
            }
        };
        for (let i = 0; i < pending.length; i++) {
            const s = pending[i];
            this.examined += 1;
            const e = s.entry;
            let headLost = false;
            if (e.after_seq !== null) {
                const head = this.slots.get(e.after_seq) as Slot;
                if (head.outcome === null || (head.outcome === "sent" && read <= (head.downRead as number))) {
                    continue;
                }
                headLost = head.outcome !== "sent";
            }
            const note = e.end_read_after !== null && !this.retimedReads.has(e.end_read_after)
                ? RETIME_MISSED : "";
            const drop = (): void => {
                this.markDone(s);
                s.outcome = "dropped";
                s.clockMs = clockMs;
                s.scoreBefore = scoreNow();
                s.frameGapMs = gap;
                s.note = note;
                out.events.push(this.event(s, s.scoreBefore));
                settled(s, i);
            };
            if (headLost) {
                drop();
                continue;
            }
            let fire: boolean;
            if (e.after_seq !== null) {
                // A later group goes down the read after the group it
                // follows, so the game scores the groups in order (SC-38 on
                // docs/clone-hero/06-scoring.md), unless its window is gone.
                if (e.window !== null && now > e.window.to_ms) {
                    drop();
                    continue;
                }
                fire = true;
            } else {
                const band = bandOf(e);
                if (!s.noFrameInBand && band !== null && now > band.to_ms) {
                    // This read is past the band, and no read before it took
                    // the press: none lands inside now.
                    s.noFrameInBand = true;
                    this.fallback.add(s);
                }
                if (e.window !== null && now > e.window.to_ms) {
                    drop();
                    continue;
                }
                fire = fires(e, s.noFrameInBand, now);
            }
            if (!fire || e.elements.some((el) => this.held.has(el.id) || busy.has(el.id))) {
                continue;
            }
            s.state = "down";
            this.ready.delete(s);
            this.fallback.delete(s);
            this.down.add(s);
            s.outcome = "sent";
            s.clockMs = clockMs;
            s.downFrame = frame;
            s.downRead = read;
            s.downMs = wallMs;
            s.scoreBefore = scoreNow();
            s.frameGapMs = gap;
            s.note = note;
            s.judgedMs = now;
            for (const el of e.elements) {
                this.held.set(el.id, e.seq);
                busy.add(el.id);
            }
            out.write.push({ seq: e.seq, elements: e.elements });
            settled(s, i);
        }

        const reporting: Slot[] = [];
        for (const s of this.up) {
            this.examined += 1;
            if (s.judgedMs !== null && wallMs >= (s.upMs as number) + this.scoreDelayMs) {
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

    retime(readAfter: number, raw: unknown, rawRemove: unknown): Retimed {
        if (!Number.isInteger(readAfter)) {
            fail(`a retime needs a whole "read_after": ${JSON.stringify(readAfter)}`);
        }
        const entries = readEntries(raw);
        refuseCymbalsOnHeldPath(this.padPath, this.cymbalElements, entries);
        const remove = readSeqs(rawRemove);
        this.retimeExamined = 0;
        const listed = new Set(entries.map((e) => e.seq));
        const removed: number[] = [];
        const ignored: number[] = [];
        // The pending slots that go, and the seqs whose slot is replaced or
        // added.
        const gone = new Set<number>();
        for (const seq of remove) {
            const s = this.slots.get(seq);
            this.retimeExamined += 1;
            if (s === undefined) {
                fail(`a retime removes seq ${seq}, which the schedule does not hold`);
            }
            if (listed.has(seq)) {
                fail(`a retime both lists and removes seq ${seq}`);
            }
            if (s.state === "pending") {
                gone.add(seq);
                removed.push(seq);
            } else {
                ignored.push(seq);
            }
        }
        const apply: Entry[] = [];
        const fresh = new Set<number>();
        for (const e of entries) {
            const s = this.slots.get(e.seq);
            if (s !== undefined) {
                this.retimeExamined += 1;
            }
            if (s !== undefined && s.state !== "pending") {
                ignored.push(e.seq);
            } else {
                apply.push(e);
                fresh.add(e.seq);
            }
        }
        // Checked before anything changes, so a bad retime leaves the
        // schedule as it was. Every later group names a head the schedule
        // will hold: a slot it gives names one, and so does every slot that
        // stays as it was, unless the head it names is removed.
        const holds = (seq: number): boolean => fresh.has(seq) || (this.slots.has(seq) && !gone.has(seq));
        for (const e of apply) {
            const head = e.after_seq;
            if (head !== null && (head === e.seq || !holds(head))) {
                fail(`entry ${e.seq} follows seq ${head}, which the schedule does not hold`);
            }
        }
        for (const seq of gone) {
            for (const f of this.followers.get(seq) ?? []) {
                this.retimeExamined += 1;
                if (!gone.has(f) && !fresh.has(f)) {
                    fail(`entry ${f} follows seq ${seq}, which the schedule does not hold`);
                }
            }
        }
        for (const seq of gone) {
            const s = this.slots.get(seq) as Slot;
            this.unqueue(s);
            this.unfollow(s.entry);
            this.slots.delete(seq);
            this.open -= 1;
        }
        // A replaced slot keeps its place in `slots`, and its order; a new
        // one goes after every slot there was, in the order listed. Every
        // slot is in `slots` before any is queued, so a later group finds
        // its head whatever order the retime lists them in.
        const queued: Slot[] = [];
        for (const e of apply) {
            const old = this.slots.get(e.seq);
            let order: number;
            if (old === undefined) {
                order = this.nextOrder;
                this.nextOrder += 1;
                this.open += 1;
            } else {
                this.unqueue(old);
                this.unfollow(old.entry);
                order = old.order;
            }
            const s = freshSlot(e, order);
            this.slots.set(e.seq, s);
            this.follow(e);
            queued.push(s);
        }
        for (const s of queued) {
            this.enqueue(s);
        }
        this.retimedReads.add(readAfter);
        return { removed, ignored };
    }

    // A pending slot leaves the pending queues, as a retime replaces or
    // removes it.
    unqueue(s: Slot): void {
        const head = s.entry.after_seq;
        if (head === null) {
            removeSorted(this.heads, this.headsFrom, s, byWake, "the heads");
            this.fallback.delete(s);
            if (this.startWall === null) {
                removeSorted(this.planHeads, 0, s, byPlan, "the heads by plan");
            }
            return;
        }
        this.ready.delete(s);
        const list = this.waiting.get(head);
        if (list === undefined) {
            return;
        }
        this.retimeExamined += list.length;
        const at = list.indexOf(s);
        if (at >= 0) {
            list.splice(at, 1);
        }
        if (list.length === 0) {
            this.waiting.delete(head);
        }
    }

    // A fresh pending slot joins the pending queues where queue() would put
    // it.
    enqueue(s: Slot): void {
        const head = s.entry.after_seq;
        if (head === null) {
            insertSorted(this.heads, this.headsFrom, s, byWake);
            if (this.startWall === null) {
                insertSorted(this.planHeads, 0, s, byPlan);
            }
            return;
        }
        this.retimeExamined += 1;
        if ((this.slots.get(head) as Slot).outcome === null) {
            const list = this.waiting.get(head);
            if (list === undefined) {
                this.waiting.set(head, [s]);
            } else {
                list.push(s);
            }
        } else {
            this.ready.add(s);
        }
    }

    follow(e: Entry): void {
        if (e.after_seq === null) {
            return;
        }
        const set = this.followers.get(e.after_seq);
        if (set === undefined) {
            this.followers.set(e.after_seq, new Set([e.seq]));
        } else {
            set.add(e.seq);
        }
    }

    unfollow(e: Entry): void {
        if (e.after_seq === null) {
            return;
        }
        const set = this.followers.get(e.after_seq) as Set<number>;
        set.delete(e.seq);
        if (set.size === 0) {
            this.followers.delete(e.after_seq);
        }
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
    // lead ahead of the clock, and every later group of a skipped head.
    // The heads skipped are the front of planHeads. Heads are judged first, so
    // every later group of a skipped head is skipped; a later group that
    // follows a later group is skipped when that one is skipped and comes
    // before it by plan. One that is not skipped is left ready, and the frame
    // drops it.
    skipAtLoad(clockMs: number, out: Step): void {
        const seqs: number[] = [];
        const skipped: Slot[] = [];
        const skip = (s: Slot): void => {
            this.markDone(s);
            s.outcome = "skipped";
            seqs.push(s.entry.seq);
            skipped.push(s);
        };
        for (const s of this.planHeads) {
            this.examined += 1;
            if (!(s.entry.at_ms < clockMs + this.startLeadMs)) {
                break;
            }
            skip(s);
        }
        this.planHeads = [];
        for (let k = 0; k < skipped.length; k++) {
            const x = skipped[k];
            for (const f of this.settle(x)) {
                if (x.entry.after_seq === null || byPlan(x, f) < 0) {
                    skip(f);
                }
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
        const band = bandOf(s.entry);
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
            agent_note: s.note,
            step_ms: null,
            predicted_judge_ms: null,
            judged_ms: s.judgedMs,
            judged_in_band: band === null || s.judgedMs === null ? null : inBand(band, s.judgedMs),
            no_frame_in_band: s.noFrameInBand,
        };
    }
}
