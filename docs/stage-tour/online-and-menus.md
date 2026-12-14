# Stage Tour: online play, menus and the shared code

This page covers the parts of Stage Tour that sit around the engine. They are the file check at start-up, logging in, playing online as a band, parties, the menus, the command line, the developer console and the shared code libraries. Little of it changes a drum score. It matters for Hydra because it says what the game sends to its server, what it trusts from other players, and which menus decide what a player sees.

Everything here was read from the game's decompiled code, the same way as the [main page](README.md). Its section [Where this comes from](README.md#where-this-comes-from) says how the code was recovered. Each claim names its method and its RVA (the method's address inside `GameAssembly.dll`). A plain claim was read. A claim marked **inferred** follows from code that was read but not itself read line by line. A claim marked **unverified** rests on code that was not read, or not read far enough. A claim marked **unknown** could not be settled from the code at all.

Two later passes covered these areas. Each sent a scout, then a fresh checker who tried to disprove every claim against the code. Their reports are in the work folder's `findings\`: `pass5-network-platform-check.md`, `pass6-network-platform-check.md`, `pass5-menus-misc-check.md` and `pass6-menus-misc-check.md`. Where the two passes disagree, this page follows the later one.

**What could not be read.** The game's network library (`RebirthApiClient.*`, which holds `RebirthApiManager` and `RoomHandle`) is not in the decompile. Only its class, field and method names and their RVAs are in the dump. So what travels over the wire, and everything the server does, is mostly out of reach. Nothing on this page comes from contacting a server. No key, token or password is copied here.

## 1. The file integrity check

**The game carries SHA-256 values for 26 plugin files, but in this build it never checks them.** SHA-256 is a standard file fingerprint: change one byte of a file and its value changes.

The table is `FileIntegrityHashes.Entries`, built in its class constructor (0x4979DF0). Each entry is a path and an encrypted hash written as hex. The 26 paths are the files named in the game's string table that start with `Plugins/`. Twenty-four sit under `Plugins/x86_64/`: `AssetLoading.dll`, `Cysharp.Net.Http.YetAnotherHttpHandler.Native.dll`, `DynamicLibraryLoaderHelper-x64.dll`, `EOSSDK-Win64-Shipping.dll`, `GfxPluginNativeRender-x64.dll`, `Microsoft.Xbox.Services.GDK.C.Thunks.dll`, `RtMidi.dll`, `SGEWrapper.dll`, `XCurl.dll`, `XGameRuntime.Thunks.dll`, `crashpad_wer.dll`, `flex-ui.dll`, `fmodstudio.dll`, `fmodstudioL.dll`, `libHttpClient.GDK.dll`, `libonigwrap.dll`, `libusb-1.0.dll`, `opus.dll`, `quiche.dll`, `quiche_wrapper.dll`, `resonanceaudio.dll`, `sentry.dll`, `steam_api64.dll` and `xaudio2_9redist.dll`. Two sit under `Plugins/ARM64/`: `Cysharp.Net.Http.YetAnotherHttpHandler.Native.dll` and `fmodstudioL.dll`. The hash values are not recorded here.

The hashes are hidden with a simple cipher. `FileIntegrityHashCrypto.TryDecryptEncryptedHex` (0x49B1460) calls `TryXorWithVersionKey` (0x49B1C00), which XORs each byte with a key byte. `TryDeriveKey` (0x49B1680) builds that key from a fixed text constant and the game's version string. The key is not copied here.

The check itself is `FileIntegrityCheckRoutine.VerifyAll` (0x4979780). For each entry it joins the data folder and the path and turns that into a full path. The full path must start with the data folder, compared without regard to case. Then the file must exist, its hash must decrypt, and the file's own SHA-256 (`TryComputeFileSha256`, 0x4979540) must match. The method stops at the first failure and returns its message: "invalid file path", "missing file", "failed to decrypt hash", "failed to hash file" or "hash mismatch" (with the expected and actual values). It returns nothing when every entry passes.

**Nothing calls `VerifyAll`.** The routine's entry point, `FileIntegrityCheckRoutine.Begin` (0x4979480), starts the state machine `<Begin>d__4.MoveNext` (0x498E6F0). That body only writes a successful result, with no error text, and finishes. It never reads the table. A text search of the whole decompile finds no other call to `VerifyAll` or `TryComputeFileSha256` (**inferred** that none exists: no byte scan of the game binary was done).

The routine does run at start-up, and passes. `GlobalVariables.<LoadPrerequisites>d__107.MoveNext` (0x4A92440) queues the Steamworks routine, then this one, then the connectivity checks, then the settings and the localization loaders. What the game would do with a failure message is **unknown**: no code that reads it exists in the decompile.

This corrects one line of the main page. Its section [Decryption](README.md#decryption) says the game checks the SHA-256 of `AssetLoading.dll`. The game carries that hash, among 26, but does not check it in this build. The main page's advice still stands: a tool should load the user's own unmodified copy and never patch it.

## 2. Servers and logging in

### Which servers the game talks to

**The game talks to one company server over HTTPS.** `GlobalVariables.SingletonAwake` (0x4A85610) builds the network client, `RebirthApiManager`, with the address `https://stagetour.io/`, and stores it as `GlobalVariables.GameServer`. The same text is the client's private constant `SERVER_URL`.

**A second address, for QUIC, is a constant of the same client (`QUIC_URL`).** QUIC is a fast network protocol that runs over UDP. What uses that address is in the library that is not decompiled. The game holds five QUIC back ends. Only two can open a connection: `QuicheQuicProvider`, which wraps the native `quiche.dll`, and `MsQuicQuicProvider`. Quiche's `IsConnectionSupported` (0x4AD6030) is true while the provider is alive and has its native handle; `MsQuicQuicProvider` shares one body for both of its getters (0x4AD1320). Quiche cannot listen for connections. Which back end the game picks is **unverified**: `RebirthApiManager._CreateQuicProvider` (0x4895260) is not decompiled. What the QUIC link carries is **unknown**.

**The server's request paths all start with `/api/`.** The game's string table holds 65 of them. Their callers are in the undecompiled library, so the paths show only what the game can ask for:

- **Account:** log in, log out, register, delete, metadata, rich presence (the status line a friends list shows), email and password binding and reset, and binding to an outside login or device. There is also a ping path and an `alpha` path.
- **Friends:** list, send a request, accept, remove, block, unblock, auto-add, auto-block, and metadata.
- **Rooms (parties):** join, leave, kick, hand over the host role, settings, start and stop matchmaking, invites, crossplay on and off, adding and removing local players, publishing and subscribing to messages, and a track stream.
- **Scores and stats:** leaderboards (with a band score form), stats, recent plays, gameplay analytics, reports and notifications.
- **Two paths about replays and music:** `/api/player/replay/` and `/api/player/music/download`. Their callers were not read. No method of `RebirthApiManager` has "download" in its name.

The string table also holds a local address, `http://localhost:8969/stream`, whose user was not found. The Steam app id in the code, `SteamworksManager.APP_ID`, is 4452700, the same id the main page uses to [find the install](README.md#how-hydra-will-get-the-songs).

### Logging in

**A failed login never stops the game from loading.** `ApiClientLoadRoutine.<Begin>d__6.MoveNext` (0x4A3B5C0) first starts the network client. If a saved login token exists, it logs in with it. If that fails it logs a warning ("Failed to login. Error code") and carries on. With no saved token it skips the login. Every path ends with a successful result.

**A first login on this Steam build uses a Steam ticket.** `SteamLogin.<Login>d__2.MoveNext` (0x4A3ED70) fails if Steam is not running. Otherwise it asks Steam for a web-API ticket (`SteamUser.GetAuthTicketForWebApiAsync`), and logs a failure if Steam gives none. `SteamLogin.LoginResult.GetTicketString` (0x4A2E3D0) writes the ticket's bytes as lower-case hex. What the game then sends to the server is **unknown**.

**Epic and Nintendo logins exist, but refuse on this build.** `EpicLogin.Login` (0x4A2DA30) and `NintendoLogin.<Login>d__1.MoveNext` (0x4A3EA40) each log that their login "is not supported on this platform". The platform list (`SocialUserPlatform`) is Steam 0, Xbox 1, PS5 2, NintendoSwitch 3, Epic 4 and Unknown 5. The only real platform code in the build is the Steam one (`SteamworksManager`), beside a do-nothing default.

**If the server answers "unauthorized", the game logs in again quietly.** `ServerEventHandler`'s unauthorized handler (0x4A92EF0) returns false when there is no saved token. Otherwise it logs in again with the token and returns true, whatever that login's result was. Its network-error handler (0x4A92AC0) logs "Network Error" and returns false. The same class has handlers for a ban, room invites and friend events; their bodies were not read.

The account menu (`AccountSettingsMenu`) has log-in, register and log-out paths, a Steam login, a Steam register and a display-name change. That list is from the method names only.

### Platform checks that always pass

**The Steam layer places no limit of its own on online play.** `SteamworksManager.DoEntitlementCheckForOnlinePlay` (0x4987790) and `EnsureCrossplayPermission` (0x4987A50) both return true at once. `DoCheckForGameUpdate` (0x4987720) returns false. `PlatformAllowsCrossplay` shares a one-line body that returns true (0x9B81D0). This holds for these methods only; other code was not searched for further limits.

Several more checks share one body that always returns false (0xAF94D0). So the game never reports that it needs an update (`RequiresGameUpdate`, on Steam and on the default platform). Two party checks, `SocialManager.IsOnlinePlayBlockedByLocalPlayers` and `IsLocalPlayerJoinBlockedByOnlinePlay`, always answer "not blocked". `AccountSettingsMenu.IsPlatformOnly` is always false. No caller of those last three was found, so what the false changes is **unverified**.

### A request throttle with no known user

`APIRequestThrottler<TPayload>` is a generic rate limiter: it delays a write when too many came too fast. Its rule (`GetWriteDelayLocked`, 0x2054440) keeps the times of recent writes. A write waits when the writes inside a long "sustain" window reach one limit, or the writes inside a short "burst" window reach another. The wait is the longer of the two. The constructor (0x2055150) requires both limits to be at least 1 and both windows to be positive, and adds a margin to each window. The defaults are a 15-second burst window, a 300-second sustain window and a 250-millisecond margin. No caller was found, so which requests it limits, and with which limits, is **unknown**.

### Connection status

**The game checks its connection every 3 seconds, without asking the server anything.** `SSEConnectivityHandler.RegisterConnectivityCheck` (0x4986E50) starts a loop (`<CheckStatusRoutine>d__14.MoveNext`, 0x498F5D0) that calls `CheckConnectionNow` (0x4986450), waits 3 seconds and repeats. "SSE" is server-sent events, a way for a server to push messages down an open link. `CheckConnectionNow` sends no request. It reads flags the network client already holds:

1. With no network client, it logs "GameServer not initialized, skipping" and stops.
2. The status is Unknown unless the player is logged in.
3. If logged in, not in offline mode and the client has not finished its first connection attempt, the status stays Unknown.
4. Otherwise it is Connected or Disconnected, from the client's `IsConnected` flag. This includes offline mode.

A change of status is logged. A change to Disconnected runs the connection-lost notice. A change from Disconnected back to Connected or Unknown runs the connection-restored notice. The object those flags are read from comes from a helper that is not decompiled; its field offsets match the network client (**inferred** that it is the same client). What sets `IsConnected` is **unknown**. Two other handlers, `MultiplexConnectivityHandler` and `TwoModeHandler`, were not read, so whether any handler pings the server is **unverified**.

**When the link is lost, the game can offer offline mode.** `TwoModeHandler.AskToEnterOfflineMode` (0x498CD00) shows the offline-mode dialog. That class has four notice methods: connection lost, connection restored, a network request failed, and a network request refused. Only their names were read.

**The menus react to a lost room.** `MenuNetworkErrorHandler` handles three cases:

- `<HandleRoomConnectionLostAsync>d__22.MoveNext` (0x4A719D0) does nothing if it is already running, or if the game's network-status screen is showing. Otherwise it logs "Room connection lost" and resets the menu page. Which page it shows was not traced.
- `<ShowPendingMembersLeftAsync>d__39.MoveNext` (0x4A76540) acts only for a host on the results screen whose room holds one member or fewer. It sets the room back to the menu state, and if that works and the room is still empty, shows the empty-party warning.
- `<LeaveEmptyPartyAsync>d__28.MoveNext` (0x4A73390) leaves the room if the player is in one. It then clears every local player's ready state, resets the menu pages and closes the dialog.

**A player who drops out can rejoin.** `RejoinManager.<CheckForRejoin>d__2.MoveNext` (0x4A705E0) runs when the player is in no room but the client remembers a previous one. It rejoins that room straight away, reads its settings and status, then shows a two-button "game in progress" dialog. Decline leaves the room (`RejoinManager.<>c.<CheckForRejoin>b__2_1`, 0x4A79640). Accept leads to `RejoinManager.<StartRejoin>d__3` (0x4A77580), which loads the gameplay scene (**inferred**: the accept button's own callback was not traced).
