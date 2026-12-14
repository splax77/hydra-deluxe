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

## 3. Playing online as a band

### The messages band members send each other

**Band members keep in step with small JSON messages sent inside their room.** JSON is a plain-text format of named values. `SocialManager.OnPlayerMessage` (0x48CD450) reads each message and looks for one of these keys: `type` with the value `setlistSongSelected` (that message also carries a song id and a player id), `FinalStats`, `BandFailed`, `NoFail`, `SyncStart`, `SyncResponse`, `HostAlive`, `StartSong`, `SyncTimeout` and `LoadComplete`. One player is the room's host. The host handles some of these messages and the other players handle the rest.

### Starting a song together

**The host times the start so every player begins at the same moment.** Every time below is Unity's clock since the game started (`Time.realtimeSinceStartupAsDouble`), in seconds, on the machine that reads it. The timers come from `SocialManager`'s class constructor (0x48D6D30); its numbers were read from the game binary, because the decompile does not print them.

1. **Each player says when its song has loaded.** On a player who is not the host, `GameplayManager.InitializeGameplayRoutine.<Begin>d__8.MoveNext` sends `LoadComplete` and then waits. The host skips that message and waits too.
2. **The host measures each player's round trip.** When a player's `LoadComplete` arrives, the host notes its own clock and sends that player a direct `SyncStart` message. The player notes the time of host contact and answers with a direct `SyncResponse` that holds its own clock. The host stores that clock, and the round trip: the time from its `SyncStart` to the answer (`OnPlayerMessage`, 0x48CD450).
3. **The host decides when everyone is ready.** The host calls `SocialManager.HostStartSong` (0x48CB0F0) every frame until it returns true. It throws an error unless the player is in a room, the room is in its gameplay state and the player is the host. It waits for every other player to have a round trip. After 10 seconds (`SyncHandshakeTimeout`) a player with none is left behind.
4. **The host sends each player its start time.** The lead time is the longest round trip plus 1 second. Each synced player gets a direct `StartSong` holding `(its clock + lead) − half its round trip + (host time now − host time at its SyncStart)`. In words: take the player's clock from the handshake, move it on to the host's present moment, add the lead, and take off half the round trip. Half, because the player read its clock about half a round trip after the host sent `SyncStart` (**inferred**; the arithmetic itself is read). The host starts its own song at its clock now plus the lead.
5. **A player left behind goes back to the menu.** The host sends it `SyncTimeout` and logs a warning that the player "failed to sync before the gameplay start timeout". That player logs "Host gave up waiting for this client to sync before the gameplay start" and loads the main menu.

So the song starts for everyone about one longest round trip plus 1 second after the host's last check. A player who has not answered within 10 seconds is left out.

**The host keeps sending a heartbeat until the song starts.** `SocialManager.<HostSendAlivePings>d__309.MoveNext` (0x48EA7C0) sends every other player a direct `HostAlive` message every 2 seconds (`SyncHandshakeRetryInterval`). It stops when the song has a start time. It is started from `SocialManager.<SetRoomStateToGameplay>d__308.MoveNext` (0x4906010); whether only the host starts it is **unverified**. A player who hears nothing from the host for 10 seconds gives up with the error "Timed out waiting for the host to respond." (the same `InitializeGameplayRoutine` wait).

A constant `SyncHandshakeMaxAttempts` equals 5, but no code that reads it was found (**unverified**).

### What the band exchanges while playing

**During a song each player sends a `PlayData` packet to the room.** `GameplayManager.<SendOnlinePlayData>d__212` calls `SocialManager.SendGameplayStatPacket` (state machine 0x49033B0). That method sends nothing, and logs a warning, unless the room is in its gameplay state. Otherwise it calls `RoomHandle.SendPlayData`. `GameplayManager` subscribes to `SocialManager`'s `OnGameplayStatPacketReceived` event, so it hears the other players' packets. The receiving side, `SocialManager.OnPlayDataSync` (0x48CF2E0), accepts a packet only for the current room in its gameplay state, finds the sender by network id and passes the packet on (**unverified**: the second pass did not re-read it).

A `PlayData` packet holds the engine time, score, streak, note index, solo index, solo notes hit, Stage Power meter ticks, the Stage Power activation tick, the singing note and phrase result, the sustain indices, the health ticks and a failed flag (`RebirthCommon.Engine.PlayData` in the type dump). The copy that travels (`RebirthApiClient.Core.Room.PlayData`) adds the Judgements score and its maximum. So the room carries each player's score, streak and Stage Power state during play. How a receiving player's game uses another player's packet, for display only or more, is **unknown**.

This adds to the main page. Its section [What Hydra's numbers can be checked against](README.md#what-hydras-numbers-can-be-checked-against) says the game streams time-stamped inputs to its server. It also sends this score packet to the room.

**The input stream uses its own methods, probably over a separate link (**inferred** from the method names).** The network client has `StartReplay` (with the party, song, speed and players), `ConnectToReplayServer` (0x488EB40), `SendInputs` (a block of bytes, 0x4892EC0) and `EndReplay` (with each player's stats, 0x488F3F0). Only their signatures are known; their bodies are not decompiled.

**Other players' final numbers come from their own games.** At the end of a song each player calls `SocialManager.SendFinalResultStats` (0x48D1FA0). It builds a JSON object from its own result (`ResultStats.ToFinalStatsJson`), puts it under the key `FinalStats` and sends it as a direct message. A receiving player stores it (`StoreFinalResultStats`, 0x48D4F30), and the results screen applies it (`Results.<ApplyFinalResultStats>d__25` calls `SocialManager.TryApplyFinalResultStats`, 0x48D56A0). So the final stats the main page says are applied to other band members are those players' own numbers, relayed through the server, not a score the server worked out. Which players receive the message was not read.

**A band fails together, on the host's word.** The `BandFailed` message is accepted only from the room's host: `OnPlayerMessage` checks the sender's id against the host's and ignores anyone else. It then reads the `NoFail` flag and raises the band-failed event. `SocialManager.HostBroadcastBandFailed` (0x48CAF30) sends it. Which gameplay code calls that is **unverified**. When a band fails is on the main page, [Failing and No Fail](README.md#failing-and-no-fail).

**Whether the server re-scores a run cannot be read from the game.** No decompiled method receives a score the server worked out and applies it to the local player. The only numbers that arrive from outside are other players' `FinalStats` and `PlayData`, which their own games worked out. What the server does with the input stream is **unknown**.

## 4. Parties and matchmaking

**A party is a "room" on the server, and the host drives it.** `SocialManager` holds a room's whole life. A room is described by a `RoomDefinition`: the most members, the most viewers, a visibility (Public 0, FriendsOnly 1, Private 2), a region, a matchmaking filter, and whether members may edit its details. A room's state is one of Menu 0, MusicLibrary 1, DifficultySelect 2, Gameplay 3, Results 4 and VenueSelection 5.

**The default room is a four-person, friends-only room.** `SocialManager`'s class constructor (0x48D6D30) sets the default to 4 members, 0 viewers, friends-only, no region, no filter, and members may not edit it. A room can also hold a custom definition; where one is set was not read.

**The party timers**, all set in that constructor:

| Timer | Value |
|---|---|
| Console session creation timeout | 15 seconds |
| Room creation timeout | 30 seconds |
| Quick search for an open party, total time | 5 minutes |
| Quick search, first wait between tries | 5 seconds |
| Quick search, added to the wait after each try | 2 seconds |
| Host heartbeat period (`SyncHandshakeRetryInterval`) | 2 seconds |
| Song-start handshake timeout (`SyncHandshakeTimeout`) | 10 seconds |

**The room actions the code has** include creating a room, starting and stopping matchmaking, changing visibility, enabling crossplay, starting a song and broadcasting a band fail (`SocialManager.CreateRoomIfNot` 0x48C87C0, `StartMatchmaking` 0x48D4940, `StopMatchmaking` 0x48D4E10, `SetRoomVisibility` 0x48D41B0, `EnableCrossPlay` 0x48C9250, `HostStartSong` 0x48CB0F0, `HostBroadcastBandFailed` 0x48CAF30). Matchmaking seems to pause while the room is full and resume when a place opens (`StopMatchmakingIfRoomIsFull` 0x48D4A60, `ResumeMatchmakingIfPausedForFullRoom` 0x48D1C50; **inferred** from the names). The party menus on top (`CreatePartyMenu`, `SearchOpenPartyMenu`, `MatchmakingView`, `PartyInviteView` and the friends menus) were read by name only.

**A quick search for an open party keeps trying for up to 5 minutes.** `SocialManager.<QuickSearchOpenParty>d__260.MoveNext` (0x48F5B70) tries to join a room. Success ends the search. A network error, being offline, or a refusal from the server (statuses 400, 401 and 403) stops it with "Quick search for an open party stopped". Any other answer waits and tries again. The waits are 5, 7, 9, 11 seconds and so on. When 5 minutes have passed the search ends as timed out. On the menu, `SearchOpenPartyMenu` waits 2 minutes (`<ShowSearchingWaitPopupAfterDelay>d__18.MoveNext`, 0x4B29FB0) and then shows a "long search" dialog, but only if the search is still running. What that dialog's buttons do was not read.

**A Steam invite joins you into the same room.** `SteamworksManager` writes a rich-presence "connect" string that starts with `+joincode`. `SocialManager.JoinRoomFromPlatformInviteAsync` (0x48CC560) joins from it. `SocialManager.LeaveRoomAfterPlatformUserChangedAsync` (0x48CCA50) leaves the room when the Steam user changes. The same join code can arrive on the command line (section 8).

**The friends list refreshes on a timer.** `FriendManagerMenu` uses an 8-character friend code. Its refresh routine (`<RestartFriendsRefreshAfterDelay>d__54.MoveNext`, 0x4B74B70) waits 4 seconds for each of up to 5 quick refreshes, else 15 seconds, then refreshes the list, but only if the connectivity handler's check passes. Unblocking a friend, or approving or denying a request, sets up those 5 quick refreshes. Each refresh starts the routine again, so after the quick ones the list refreshes every 15 seconds.

## 5. The music library

### What is listed and what stays hidden

**The library lists every song the manifest does not mark hidden.** The manifest is the song list inside the game's package ([section 2](README.md#2-song-data-charts-and-audio) of the main page). Each song's chart block can carry a `Hidden` flag (`ChartInfo.Hidden`). When the manifest loads, a hidden song goes on a separate list (`SongContainer.LoadManifest`, 0x4C40BA0).

In the shipped manifest 33 of the 128 songs are hidden. By name they are the 32 tutorial songs and the calibration track. So the 95 listed songs are the real songs.

**A hidden song can still be opened by its id, but it is on no list.** The lookup by id is built from both lists. Every section, the song count and the search read only the listed songs (`SongContainer..ctor` 0x4C47510, `SortByTitle` 0x4C45570, `SearchContext.set_Argument` 0x4B6C0E0).

### Sorting and sections

**The sort menu offers eleven sorts.** They are, in order: Name, Artist, Genre, Year, Song length, five-fret guitar, five-fret rhythm, drums, four-lane pad, five-lane pad and vocals (`SortingAndFilteringMenu..cctor`, 0x4B71930). Album, Playlist and Harmony exist in the code's list of song attributes but are not offered. Each sort has its own section list, built once when the songs load (`SortByTitle` 0x4C45570, `SortByArtistAlbum` 0x4C432B0, `SortByAlbum` 0x4C42B20, `SortByGenre` 0x4C44150, `SortByYear` 0x4C45D80, `SortByLength` 0x4C44D40). Which filters the menu offers is **unverified**: the decompile never shows that list being filled.

**Sorting skips a leading article.** `StringGroup..ctor` (0x4C4A550) keeps the text as typed for display. It also builds a search text: accents removed, lower case, and runs of spaces squeezed to one, with the ends trimmed. The sort key is the search text with a leading "the", "el", "la", "le", "les" or "los" cut off (`StringTransformations..cctor`, 0x4C4B0C0). The search text keeps the article.

**Name sections group songs by their first character.** Each name is put in one group by the first character of its sort key: a digit, a letter from a to z, another plain-keyboard symbol, or anything beyond that. `SortByTitle` (0x4C45570) labels the digit group `0-9`. Which letters share a section, and the symbol group's label, are **unverified**.

**Song length is split into six fixed bands.** Length is stored in milliseconds (`SongInfo.get_SongLengthSeconds`, 0x4C49130, divides by 1000). `SongContainer.SortByLength` (0x4C44D40) puts each song in a band. Each band includes its lower edge and excludes its upper edge, so a song of exactly 2:00 is in the second band.

| Section | Song length |
|---|---|
| `00:00 - 02:00` | under 2 minutes |
| `02:00 - 05:00` | 2 minutes up to, not including, 5 |
| `05:00 - 10:00` | 5 up to 10 minutes |
| `10:00 - 15:00` | 10 up to 15 minutes |
| `15:00 - 20:00` | 15 up to 20 minutes |
| `20:00+` | 20 minutes or more |

Inside a band, shorter songs come first (`LengthComparer.Compare`, 0x4C3D520). Songs of equal length fall back on the standard order below.

**The standard song order is a four-step tie-break** (`MetadataComparer.Compare`, 0x4C3DEB0). The first difference decides:

1. The title: its character group first, then its sort key.
2. The first artist, the same way. Only the first artist counts.
3. The album, the same way.
4. The song's id.

Text is compared by plain character codes (`String.CompareOrdinal`), not by the rules of any language. The field names behind these steps come from their offsets in the type dump (**inferred**).

### Search

**Search finds the typed text inside a song's name or its first artist.** The typed text is cleaned first: spaces squeezed and trimmed (every character below 0x21 counts as a space), then lower case, then accents removed (`SearchContext.set_Argument`, 0x4B6C0E0; `StringTransformations.RemoveUnwantedWhitespace`, 0x4C4AED0). Every listed song is then tested in parallel. A song matches when the cleaned text appears inside its name's search text or its first artist's search text, compared character for character (`SearchNode.Query`, 0x4B6CAC0). The album, genre and year are not searched. A song with no artist at all would make the search throw an error; no shipped song was checked for one.

**Results are ordered by where the match was found.** `Query` keeps both positions, the name's and the artist's; a position is -1 when that field did not match. A song's rank is the earlier of the two, and the name's position on a tie. `SearchNode.CompareTo` (0x4B6C570) then orders two results. A result with a name position of 0 or more counts as "matched in the name", even if the artist matched too.

1. A lower rank comes first.
2. Same rank, both matched in the name: the lower name position comes first, then the standard song order.
3. Same rank, this one matched only in the artist and the other in the name: this one comes first only if its artist position is less than the other's name position.
4. Same rank, this one matched in the name and the other only in the artist: this one comes first if its name position is less than or equal to the other's artist position.
5. Same rank, both matched only in the artist: the lower artist position comes first. Then the first artist decides, then the title, then the album, then the song's id. This chain leads with the artist, unlike the standard order, which leads with the title.

How one text group compares with another inside step 5 (group first or text first) was not read (**unverified**).

### Random songs and the menu music

**A random song is never a hidden one.** `SongContainer.RandomSong` (0x4C47D40) picks one of the listed songs with .NET's `System.Random`, created with no seed in the class constructor (`SongContainer..cctor`, 0x4C46E90). So the pick is not repeatable.

**A tour save that names a missing song loads a random song instead.** `SongEntryIdConverter.Read` (0x4A532E0) logs "Song by id ... was not found. Returning a random song." and returns `RandomSong`'s pick. If the songs are not loaded yet it returns nothing.

**The menu music shuffles a fixed list.** `MusicPlayer.SetupMusicQueue` (0x4B33D70) copies a built-in list of song ids, then draws them out one at a time at random (`UnityEngine.Random.Range`) and queues each song. This is menu audio only and touches no score.

## 6. Practice mode's menu

Practice's effect on Stage Power and health is on the main page, [Practice](README.md#practice). This section is the menu: the section range, the speed and the loop.

**Practice splits the song at the chart's named sections.** `PracticeManager.GameplayInitialize` (0x4BD0DB0) takes the chart's section list, each entry a start time and a name. The player picks a start and an end section, and `PracticeManager.SetSectionRange` (0x4BD1280) sets the range:

- The start time is the start of the start section.
- The end time is the start of the end section. When the end is past the last section, it is the end of the chart's last note plus 1 microsecond. So the end section itself is left out.
- The repeat count goes back to 0.

**The song loops over a window a little wider than the sections.** `SetSectionRange` writes the loop bounds straight into the song player: the start time minus a lead-in, and the end time plus the same lead-in. The lead-in is `_preparationTime`, a number of seconds that the editor limits to 0 to 5. Its value in the game's scene is **unverified**, because it is stored in an asset bundle. Each player's engine is told the range itself, without the lead-in (`PlayerController.SetPracticeRange`, 0x4BF13C0). What the engine does with that range is **unverified**. `PracticeManager.SetTimeRange` (0x4BD13E0) does the same from two times instead of sections, and leaves the repeat count alone.

**The jump back happens in the song player.** `SongPlayer.Update` (0x48FCD30) checks, after updating its times, whether both loop bounds are set and the input time has reached the loop end. If so it seeks back to the loop start and raises its "looped" event. `GameplayManager.OnSongLooped` (0x4BBB7E0) then resets the game to the loop start (`GameplayManager.ResetToTime`). What that reset clears, such as score, streak or health, was not read (**unverified**).

**The fifth loop unlocks an achievement.** `PracticeManager.OnSongLooped` (0x4BD10D0) adds 1 to the repeat count. When the count reaches exactly 5 it unlocks an achievement once. The first check matched it to the achievement field `PracticeMakesPrefect`; the second check did not trace it (**unverified**).

**Restart goes back to the lead-in.** `PracticeManager.ResetPracticeSection` (0x4BD1190) moves the song to the start time minus the lead-in. It works only in Practice.

**Speed moves in steps of 5 percentage points, from 75% to 125%.** `PracticeManager.IncreaseSpeed` (0x4BD1080) adds 5 and `DecreaseSpeed` (0x4BD0D60) takes 5 away, through `SongPlayer.AdjustSpeedPercentage` (0x48F9680). That method keeps the result between 75 and 125, sets the audio speed, and the band's speed follows. Both buttons do nothing outside Practice. What speed does to the hit window is on the main page, [Song speed](README.md#song-speed).

**The same loop serves the tutorials.** `TutorialPlayableSection`, `TutorialVocalsHud` and `AdjustTab` each set a loop with `SongPlayer.SetLoop` and listen for the "looped" event.

## 7. Tutorials and languages

**The tutorials are menu pages plus short lessons played on real charts.** The tutorial menu (`TutorialMenu`) shows tutorials, then chapters, then pages. A page is readable, playable or unavailable, each with its own icon. A playable lesson (`TutorialPlayableSection`) holds a song id, an instrument, a difficulty and a highway setup, and builds a real song player, chart and engine. So the lessons run the same engine as normal play. That each lesson plays one of the hidden tutorial songs is **unverified**: the song ids are set in prefabs, which were not unpacked. The rules for which tutorials need a lesson come from text in `TutorialRunner` only (**unverified**).

The vocals tutorial has its own path (`TutorialVocalsHud.<OnEnable>d__35`). It loads a listed song, `steveouimette&thestagecrew_stagetour`, and plays from its section `Chorus 1A` (less a lead-in) up to its section `Intro Riff Reprisal`.

**The lessons, by the hidden songs' names.** The lesson text is in Unity assets that were not unpacked, so the names are all that is known of what each teaches:

- **Arcade (four- and five-lane pad):** 4-Lane, 5-Lane, Double Yellow, Slides, Stage Power.
- **Drums, Basic:** Single Pads, Two Hands, Kicks, Putting It All Together, Stage Power.
- **Drums, Advanced:** Pro Mode, Expert+, Flam, Lanes.
- **Drums, Pro:** Double Strokes, Accenting, Left-hand Leads.
- **Lead (guitar), Basic:** Green Strums, Single Strums, Single Sustains, Chords, HOPOs, Taps, Stage Power.
- **Lead, Advanced:** Extended Sustains, Anchoring, Alt-Strumming, Rare Chords.
- **Lead, Pro:** Trills, Triplets, Zigzags, Accenting.

**The game's text comes from one file per language.** There are eight: `en-US` (the default), `de-DE`, `es-ES`, `es-419`, `fr-FR`, `it-IT`, `pl-PL` and `pt-BR` (`LocalizationManager` constants). Each is a JSON file inside the game's assets, and text is looked up by a key such as `Menu.TutorialMenu.General.Vocals.NoMic`. That is why the English wording of a menu button is not in the code.

## 8. The command line and the developer console

**The game reads its launch command line for one thing: a party join code.** `SteamworksManager.TryHandleLaunchInvite` (0x498A630) runs once, and only when Steam is ready. It reads Steam's launch command line (`SteamApps.GetCommandLine`); if that is blank it falls back to the program's own arguments (`System.Environment.GetCommandLineArgs`). It looks for the word `+joincode`, and if a code follows, it starts a join with it. No other option is read, so no command-line switch changes how the game plays. Who calls this method is **unverified**: no call was found in the decompile, and one may have been folded into another method.

This corrects one line of the main page. Its list "What does not work" under [What Hydra's numbers can be checked against](README.md#what-hydras-numbers-can-be-checked-against) says the game reads no command-line options. It reads exactly one, the party join code.

**A developer console ships in the build, but no game command was found for it.** The console is Ninjadini, a third-party library (its namespaces hold 30 types in the type dump). It has a key-press trigger with a key field and a switch that allows it in release builds, and settings for which of its panels exist in a release build. Which key opens it, and which of those switches are on, are stored in an asset that was not unpacked. So the main page's "F1" is **unverified**. No decompiled game class names the console's command attributes or interfaces, so no game command was found (the search covers direct calls only).

**The other debug code is logging and tools.** `RebirthClient.Common.Debugging` holds a bridge to the ZLogger logging library, a crash screen (`DebugCrashScreen`) and a frame-time collector (`FrameStatsCollector`); the bodies of the last two were not read. A `MeshCombineStudio.Console` class belongs to a mesh-building tool, not to the game's rules.

## 9. The shared libraries and randomness

### How the game's code is laid out

The game's own code is in three layers. `RebirthCommon.*` is the engine and data: charts, scoring, the song container, lists, maths and logging. `RebirthClient.*` is everything the player sees: menus, the highway, venues, the tour and the network. `_global` holds third-party and generated code. Nothing in `_global` was found to touch a rule, but it was skimmed by file name only (**unverified**). The list and event-tracker classes in `RebirthCommon.Lists`, `.IO.Native` and `.Utils` were read by name only; no rule was found in them (**unverified**).

### Nothing in the drum engine is random

**A drum score depends only on the chart, the modifiers and the press times.** Every file of `RebirthCommon` was searched for calls to `System.Random`, `UnityEngine.Random`, `SquirrelNoise5`, `RngUtil` and `Guid.NewGuid`. The drum loader (`DrumTrack.Create`, 0x4C9F020) and the drum hit logic (`DrumsHitLogic`) call none of them. The real users of randomness are:

| Caller | Source | What it is for |
|---|---|---|
| `GuitarTrack.Create` (0x4CA5E50) | `SquirrelNoise5` | Note Shuffle on guitar and bass |
| `PadTrack.Create` (0x4CAA740) | `SquirrelNoise5` | Note Shuffle on the gamepad |
| `InspireBless.GetScoreForNote`, `GetScoreForPadNoteHit` | the tour's per-song stream, through `Actor.RngGetNextPerSong` (0x4C53060) | a tour Inspiration |
| `SnakeEyes.Use` | a number passed in (where it comes from was not traced) | a tour consumable |
| `CollectionExtensions.PickRandom` | a number passed in (where it comes from was not traced) | a helper the tour uses |
| `SongContainer.RandomSong` | `System.Random` | the random song pick (section 5) |

`RngUtil` is not a random source itself. Its `Range`, `RangeInclusive`, `Percent` and `Probability` turn a number you give them into a value in a range. `InspireBless` gets that number from the tour's own stream; where `SnakeEyes` and `PickRandom` get theirs was not traced (**unverified**). The tour pieces are on [tour-and-modifiers.md](tour-and-modifiers.md).

### Note Shuffle

Note Shuffle is a modifier that moves guitar and gamepad notes to other lanes. It is not offered on drums (the main page's [No Kicks](README.md#no-kicks) section says drums get only No Kicks). It is a different thing from Colour Shuffle, which the main page covers under [Lefty Flip and Colour Shuffle](README.md#lefty-flip-and-colour-shuffle). The modifiers pass maps this modifier (`NoteShuffle`, 0x80) to the name "Wicked Mode" (`findings\pass5-modifiers.md`, line 30, which the second menus checker re-read). Whether the menu offers it on guitar or gamepad belongs to [tour-and-modifiers.md](tour-and-modifiers.md).

**The switch is bit 7 (value 128) of the modifier mask.** `GuitarTrack.Create` (0x4CA5E50) reads it from the instrument selection. The gamepad's `PadTrack.Create` was not re-read for this.

**The same chart and difficulty always shuffle the same way.** When the bit is set, `GuitarTrack.Create` asks the track for a 32-byte hash of the chosen difficulty (`InstrumentTrack.ComputeHash`). The five-fret version, `FiveFretTrack.ComputeHash` (0x4C3A8B0), starts from zero and folds in six pieces: two phrase lists, the two face-off player lists, then the difficulty's notes and its sustains. That the two phrase lists are the Stage Power phrases and the solos is **inferred** from the field layout. Each piece is hashed with SHA-256 on its own, with a tag number in front, and the results are XORed together (`InstrumentTrack.UpdateHash`). The seed is the XOR of that value's eight 32-bit words (`SHA256Wrapper.GetHashCode`, 0x4C63560). So the seed comes from the chart's own notes, not from the clock or the manifest. That a different difficulty gives a different seed is **inferred**; no real chart was hashed. The gamepad's own hash was not read.

**The generator is Squirrel Noise 5 with a counter.** Squirrel Noise 5 is a published noise function that turns a seed and a position into a scrambled number. `SquirrelNoise5.Next(min, max)` (0x4C64200) uses the counter's current value, then adds 1 to it, so the first draw uses position 0. It returns a whole number from `min` up to `max − 1`. `Next(max)` (0x4C64310) and `NextDouble` (0x4C641A0) step the same counter. The position-only versions, `Noise1D` (0x4C64390) and up, keep no state; `Noise2D` to `Noise4D` were not opened (**unverified**).

**How the lanes move.** The lane count comes from the difficulty: 4, 5 or 6 lanes. Any other difficulty value throws an error, whether or not Note Shuffle is on. The game keeps a lane map, which starts as each lane mapped to itself. If Green Yellow Flip, Red Blue Flip or Reflection is on, the map is changed first, and Note Shuffle works on that changed map. For each chord, the game walks the chord's lanes in order. For every lane `i` except lane 0 it draws a lane `j` from 1 up to the lane count minus 1. It swaps the map's entries for `i` and `j` when both of these hold:

1. The time stored for lane `j` is at or before this chord's time. That time is filled from a sustain on the lane; whether it is the sustain's start or end is **unverified**.
2. Either `i` is lower than `j`, or `j` is lower and lane `j` is not part of this chord.

The chord is then written through the map, and its sustains the same way. Lane 0 never moves and is never a target. The map keeps its swaps from one chord to the next.

## Still open

- **What the server does.** Whether it re-scores the input stream, and what the QUIC link carries. The network library is not decompiled.
- **Which QUIC back end runs on Windows** (`RebirthApiManager._CreateQuicProvider`, not decompiled).
- **What the game sends at login** after it gets a Steam ticket.
- **What a receiving player does with another's `PlayData` packet**, and a fresh read of the receive side (`SocialManager.OnPlayDataSync`).
- **Who receives the `FinalStats` message**, and which gameplay code calls `HostBroadcastBandFailed`.
- **Handshake details.** Whether only the host starts the heartbeat, who reads `SyncHandshakeMaxAttempts`, the full text of the straggler warning, and whether the `SyncStart` payload is a whole number or a fraction.
- **The request throttle.** What it limits, and with which numbers.
- **The other connection handlers.** The bodies of `MultiplexConnectivityHandler` and `TwoModeHandler`, and what sets the client's connected flag.
- **Menu error pages.** Which page a lost room connection shows, what the long-search dialog's buttons do, and the rejoin dialog's accept callback.
- **The file check.** What a failed check would do, and a byte scan of the binary for any caller of `VerifyAll`.
- **Library details.** The filter list, which letters share a name section, the symbol group's label, and how one text group compares with another (`StringGroup.CompareTo`).
- **Practice details.** The lead-in's value in the scene, what the engine does with the practice range, what `ResetToTime` clears, and which achievement the fifth loop unlocks.
- **Tutorials.** The lesson text, and which song each lesson plays.
- **The console.** Which key opens it, and whether it works in the release build. Who calls `TryHandleLaunchInvite`.
- **Note Shuffle details.** The gamepad's switch and hash, what the per-lane time is, and the bodies of `Noise2D` to `Noise4D`.
- **Names only.** The small menu classes (`BandSetupScreen`, `CollectionMenu`, `DifficultySelect`, `FriendsMenu`, `GameUpdateScreen`, `LegalInfoMenus`, `LevelUpScreen`, `MainMenu`, `ChangeDisplayNameMenu`, `CreditsDisplay`), `MusicLibrary`, `Leaderboard`, `SetlistMenu`, the playlist and shop menus, `PlayerMuteManager`, `RichPresenceData`, `PlatformRoomJoinUtils` and the event trackers. No scoring or timing rule was found in them, but their bodies were not read.
