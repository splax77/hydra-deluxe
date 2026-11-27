// The slot-53 pieces that touch no game method: where the drums player's pad
// read (slot 53, docs/clone-hero/07-internals.md, IN-113 and IN-114) is and
// whether its first bytes are pad_read.json's, which thread is inside it, and
// the action and return of a hooked Rewired read. kit.ts's "slot-53
// answering" part places the hooks and takes them out through its one
// unhook; this file looks up no game method, places no hook and reads no
// game memory but slot 53's first bytes.

const HEX_BASE = 16;
const HEX_DIGITS = 2;

// pad_read.json's slot 53 fields, as a message carries the file whole.
export interface Slot53Block {
    module: string;
    slot53_rva: string;
    slot53_entry_expect: string;
}

// Slot 53's code address: the module's base plus the file's RVA.
export function slot53Address(block: Slot53Block): NativePointer {
    const rva = block.slot53_rva;
    if (typeof rva !== "string" || !/^0x[0-9A-Fa-f]+$/.test(rva)) {
        throw new Error(`pad_read.json: slot53_rva is not a hex number: ${JSON.stringify(rva)}`);
    }
    return Process.getModuleByName(block.module).base.add(parseInt(rva, HEX_BASE));
}

// The bytes at `at`, as many as `expect` lists, written the way the file
// writes them, and whether they are the file's.
export function entryBytes(at: NativePointer, expect: string): { found: string; same: boolean } {
    if (typeof expect !== "string" || !/^[0-9A-Fa-f]{2}( [0-9A-Fa-f]{2})*$/.test(expect)) {
        throw new Error(`pad_read.json: slot53_entry_expect is not a list of bytes: `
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

// Which thread is inside slot 53. Slot 53's hook calls enter and leave on
// the thread it runs on; a Rewired read answers only when `inside` says its
// thread is the one inside slot 53, so a read from anywhere else is left to
// Rewired.
export class Slot53Thread {
    private thread: number | null = null;

    enter(thread: number): void {
        this.thread = thread;
    }

    leave(thread: number): void {
        if (thread === this.thread) {
            this.thread = null;
        }
    }

    inside(thread: number): boolean {
        return this.thread !== null && thread === this.thread;
    }
}
