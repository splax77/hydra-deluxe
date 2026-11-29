// The one place the agents find the game's song clock: the live GameManager.
// state.ts calls lookUpGameManager; clock.ts and trace.ts call findGameManager,
// which is the same lookup with its failure as one line of text.
//
// It finds the GameManager through nextGameManagerUpdate, the one one-shot
// hook on GameManager.Update, which the kit agent's engineByPath also uses.
// It never asks the garbage collector for instances: that walk stops the
// game's world, and a stop froze the game for good once (the safety section
// of docs/agents/clone-hero-mcp.md says how). It also owns isDestroyed, the
// one test of whether a Unity object is destroyed, which menu.ts calls for the
// menu classes.

import "frida-il2cpp-bridge";

// The image and class that hold the song clock, as the Il2CppDumper dump names
// them.
const ASSEMBLY_NAME = "CloneHero";
const CLASS_NAME = "GameManager";

// The field of UnityEngine.Object, the base class of every MonoBehaviour,
// that holds the native object behind the managed one (the dump's class
// Object in namespace UnityEngine). Unity clears it when it destroys the
// object, while the managed object can stay on the heap until the collector
// runs.
const NATIVE_OBJECT_FIELD = "m_CachedPtr";

// How long the lookup waits for a GameManager.Update. The game draws a frame
// many times within it, and every frame of a loaded song enters Update, so a
// song is found well inside it. At a menu no Update comes and every read
// waits it out, so it is kept short. It stays under READ_CAP_S in
// tools/ch_mcp/frida_tools.py (removed; git show b205e16ed:tools/ch_mcp/frida_tools.py), the cap the Python side gives the whole state
// read, so the reply reaches Python before Python gives up;
// tests/test_frida_attach.py (removed; git show b205e16ed:tools/ch_mcp/tests/test_frida_attach.py) checks that.
const UPDATE_WAIT_MS = 1000;

// The game methods this file looks up, by name. It only hooks them and never
// calls one; tests/test_frida_attach.py (removed; git show b205e16ed:tools/ch_mcp/tests/test_frida_attach.py) checks both.
export const ALLOWED_CALLS = ["Update"];

export const GAME_MANAGER = CLASS_NAME;

export interface LiveGameManager {
    gm: Il2Cpp.Object;
    // How many live GameManagers the lookup saw (the hook sees one), and how
    // many destroyed ones it skipped.
    instances: number;
    destroyed: number;
}

export interface NoLiveGameManager {
    reason: string;
    destroyed: number;
}

export function isDestroyed(obj: Il2Cpp.Object): boolean {
    return obj.field<NativePointer>(NATIVE_OBJECT_FIELD).value.isNull();
}

// How the one-shot hook is placed and taken out. The kit agent does both on
// the game's main thread; the state agent does both on the thread it runs on.
export type Runner = (fn: () => void) => Promise<void>;

const direct: Runner = async (fn) => {
    fn();
};

// `read`'s result for the first GameManager.Update that returns within
// capMs, run on the game's main thread with the GameManager the call ran on,
// or null when no Update returned in that time. A throw from `read` rejects.
// The hook is out again before this settles, whichever way it ends.
// GameManager.Update is entered every frame while a song is loaded, also
// while it is paused or held (TM-67 on docs/clone-hero/03-timing.md: it
// returns early), so a held song is found. Call it inside Il2Cpp.perform.
export async function nextGameManagerUpdate<T>(capMs: number, read: (self: NativePointer) => T,
                                               run: Runner = direct): Promise<T | null> {
    let done: (r: T) => void = () => {};
    let failed: (e: unknown) => void = () => {};
    const taken = new Promise<T>((resolve, reject) => { done = resolve; failed = reject; });
    let seen = false;
    const placed: { listener: InvocationListener | null } = { listener: null };
    await run(() => {
        const update = Il2Cpp.domain.assembly(ASSEMBLY_NAME).image.class(CLASS_NAME)
            .method("Update", 0);
        if (update.virtualAddress.isNull()) {
            throw new Error(`${CLASS_NAME}.Update has no code address`);
        }
        placed.listener = Interceptor.attach(update.virtualAddress, {
            onEnter(args) {
                // An instance method gets its object first.
                this.self = args[0];
            },
            onLeave() {
                if (seen) {
                    return;
                }
                seen = true;
                try {
                    done(read(this.self as NativePointer));
                } catch (e) {
                    failed(e);
                }
            },
        });
    });
    let timer: ReturnType<typeof setTimeout> | null = null;
    const cap = new Promise<null>((resolve) => {
        timer = setTimeout(() => resolve(null), capMs);
    });
    try {
        return await Promise.race([taken, cap]);
    } finally {
        if (timer !== null) {
            clearTimeout(timer);
        }
        const l = placed.listener;
        placed.listener = null;
        if (l !== null) {
            await run(() => l.detach());
        }
    }
}

// The live GameManager the next GameManager.Update ran on; or, when none ran
// within UPDATE_WAIT_MS or the one it ran on is destroyed, why. Call it
// inside Il2Cpp.perform. state.ts calls it on every read, so at a menu every
// read waits UPDATE_WAIT_MS.
export async function lookUpGameManager(): Promise<LiveGameManager | NoLiveGameManager> {
    const assembly = Il2Cpp.domain.tryAssembly(ASSEMBLY_NAME);
    if (assembly === null) {
        return { reason: `${ASSEMBLY_NAME} assembly not found`, destroyed: 0 };
    }
    if (assembly.image.tryClass(CLASS_NAME) === null) {
        return { reason: `${CLASS_NAME} not found`, destroyed: 0 };
    }
    const self = await nextGameManagerUpdate(UPDATE_WAIT_MS, (p) => p);
    if (self === null) {
        return {
            reason: `no live ${CLASS_NAME}: no ${CLASS_NAME}.Update ran within `
                + `${UPDATE_WAIT_MS} ms (no song is loaded, as at a menu)`,
            destroyed: 0,
        };
    }
    const gm = new Il2Cpp.Object(self);
    if (isDestroyed(gm)) {
        return { reason: `no live ${CLASS_NAME}: the one Update ran on is destroyed`, destroyed: 1 };
    }
    return { gm, instances: 1, destroyed: 0 };
}

// lookUpGameManager, with its failure as the error text an agent sends.
export async function findGameManager(): Promise<LiveGameManager | string> {
    const found = await lookUpGameManager();
    return "gm" in found ? found : found.reason;
}
