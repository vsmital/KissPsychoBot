# Engine clients (`HCLIENT`)

How `server.dll` creates, advances, messages and removes its client records, and how a bot can own one with no network connection. Build kpc-3a03f879; all RVAs are `server.dll` unless noted. Every entry is `candidate` (Ghidra decompile and capstone reads, no run yet).

## Server manager

One server object (`CServerMgr`, vtable `0x42678`, ctor `0x237d3`). Global pointer `g_pServerMgr` at `.data 0x4e3d0` (set by `0x2a3a2`, which every entry point calls; `0x4e3d4` = server+`0x314`).

| Offset | Content |
|---|---|
| `+0x190` | 1 = no world running (set by world end `0x2af8f`); client admission (`0x1eb5f`) refuses while non-zero |
| `+0x198` | flags; bit 2 = a local client exists (set/cleared only in `0x1e3df`/`0x1e94b`) |
| `+0x19c` | current world |
| `+0x220` | `CNetMgr` (send `0x1b63b`, disconnect `0x1b60c`, receive loop `0x21261`) |
| `+0x2f4` | client count |
| `+0x2f8` | client list head: circular list of 12-byte nodes `{prev, next, client}`; walk from `[+0x2fc]` via `+4` until `server+0x2f8` |
| `+0x328` | game server shell (callback table, [interface.md](interface.md)) |

Vtable `0x42678` (net handler interface, called by `CNetMgr`): slot 1 `0x20446` `NewConnectionNotify(conn, isLocal)` → `0x1e3df(server, conn, isLocal)`; slot 2 `0x20466` `DisconnectNotify(conn)` → `0x1e7ac` (find client by `conn` with `0x1fc04`, then `0x1e94b`).

## Creation

`CreateClient` `0x1e3df(server, conn, isLocal)` (cdecl), sole caller `0x20446`:

1. `isLocal` forced to 0 when `[0x4db8c]` is set; `new(0x2d8)`, ctor `0x1e78e`, `memset 0`.
2. `isLocal` → flags `|= 2`, `server+0x198 |= 2`. Always flags `|= 8`, state = 1, name = 1-byte empty heap string.
3. Builds the file-transfer object (`0xc34e`, size `0x7c`) at `+0x84` with `conn`; links the node at `+0x00` at the head of the server list; `count++`.
4. ID = lowest unused value < 255; **no max-clients check** (the "already has max players" test is in the TCP driver).
5. Calls `OnAddClient` (shell `+0x08`, site `0x1e62f`), sends msgs 4 and `0xc` (id, isLocal), queues server files, then `0x1eb08(server, client, 1)`.

Local path: `CLocalDriver` `0x148d0` sets `conn+0x60 = 1` (unless `[0x4db8c]`), then `NewConnectionNotify` `0x1b988` passes `conn+0x60 & 1` as `isLocal`. This is how the client.exe host joins its own server.

## Record layout (`0x2d8` bytes)

| Offset | Content | Evidence |
|---|---|---|
| `+0x00` | list node `{prev, next, self}` (`+0x08` = record) | `0x1e3df`, unlink in `0x1e94b` |
| `+0x0c` / `+0x10` | client data pointer / length (from `CMSG_HELLO`, `operator new`; not freed by `0x1ea24`) | `0x21601` |
| `+0x14` | update-rate timer | ctor `0x152a5`; msg 7 handler `0x21418` |
| `+0x2c` | 4 × `{packet*, ?, size}` batched-send buffers | `0x1e78e`, `0x20b69`, freed `0x1eaeb` |
| `+0x5c`/`+0x68` | attach node / parent client (`AttachClient` `0x1e7cc`) | `0x1e7cc`, `0x1e8bb` |
| `+0x6c` | view position (vis origin of the update builder) | `0x1f517` |
| `+0x78` | list of clients attached to this one | `0x1e3df`, `0x20afe` |
| `+0x84` | file-transfer object (pending count at `obj+0x3c`) | `0x1e3df`, `0x1eb5f` |
| `+0x88` | per-object state array (`server+0x3c8` entries × 4) | `0x1e3df`, `0x1dd92` |
| `+0xa0`, `+0x19f` | two 255-byte sets, `+0x2a0` selects | `0x21418` |
| `+0x2a4` | player `HOBJECT` (from `OnClientEnterWorld` result `+0x8`) | `0x1dd92` |
| `+0x2a8` | user data (`ServerDE+0xf0`/`+0xf4`) | `0x2763f`, `0x27652` |
| `+0x2ac` | client ID (ushort) | `0x1e3df` |
| `+0x2b0` | state: 0 none, 1 `WAITINGTOENTERWORLD`, 2 `PUTTINGINWORLD`, 3 in world | `0x1eb08`, `0x1ec0f`, `0x1dd92` |
| `+0x2b4` | enter-world handshake: 0 after `0x1ec0f`; msg 9 sets 1 (byte 0) or 3 (byte ≠ 0); `0x1dd92` moves 1 → 2 | `0x215d5`, `0x1dd92` |
| `+0x2b8` | flags: `0x2` local, `0x8` set at creation, `0x10`/`0x20` force update, `0x100` `CFLAG_GOT_HELLO` (msg 5); `0x1` checks files | `0x1e3df`, `0x21601`, `0x1eb5f`, `0x1fc31` |
| `+0x2bc` | name (`char *`, heap; copied by `0x2b102`) | `0x1e3df`, `0x29b1b` |
| `+0x2c0` | connection (`CNetMgr` connection, may be NULL) | `0x1e3df` |
| `+0x2d4` | list (`0x9e0a(500,0)`) | `0x1e3df`, `0x1ea24` |

## State machine

Each server update walks the clients (`0x29ecf` → `0x1ee30`):

| State | Action |
|---|---|
| 1 | `0x1eb08(...,3)` → `0x1eb5f` admits when `server+0x190 == 0`, flag `0x100` set, and (flag `2`, or no pending files) → `0x1ec0f` `sm_ConnectClientToWorld`: sends msgs 5, `0x10`, 6, state = 2, `+0x2b4 = 0`; a local client goes straight to `0x1dd92` |
| 2 | `0x1dd92`: if `+0x2b4 == 1` or local, send world state (`0x1e0e0`, `0x1e015`, `0x1fc55`), `+0x2b4 = 2`; if `+0x2b4 == 3` or local, call `OnClientEnterWorld(client, +0xc, +0x10)` (site `0x1deb8`), store `+0x2a4`, state = 3 |
| any | then `0x1ee70`: file-transfer tick |

Client messages: `0x21261` reads packets from `CNetMgr`, finds the client by `conn` (`0x1fc04`), dispatches on `id & 0x3f` through the table at `.data 0x4df00` (filled by `0x2133f`): 5 `0x21601` hello, 6 `0x2153e`, 7 `0x21418`, 8 `0x213a4`, 9 `0x215d5` enter-world ack, 10 `0x2155e`, 11 `0x2158a` → `OnMessage` (shell `+0x24`), 13 `0x21656`; other ids go to the file-transfer object.

World change (`0x2af8f`) sets every client to state 1 (state 3 → `0x1eda5`: `OnClientExitWorld`, `+0x2a4 = 0`, msg 5). Clients re-enter through the same path, so `+0x2b4` must reach 3 again.

## Sending

`SendToClient` `0x20afe(server, client, msgId, packet, alsoAttached, flags)`: writes the id, then `if (client+0x2c0) CNetMgr::Send 0x1b63b(server+0x220, packet, conn, flags)`; with `alsoAttached` also each attached client's connection. Remote clients batch through `0x20b69` (msg `0xe`), which ends in `0x20afe`. Broadcasts `0x20ab4` and `0x20c48` skip NULL connections; `0x1b63b` returns 0 for a NULL connection.

Every read of `client+0x2c0` in `.text` (linear sweep: `0x1fb5f`, `0x1fc1c`, `0x20ad8`, `0x20b12`, `0x20b42`, `0x20c6c`, `0x2472d`, `0x29bad`, `0x29c33`) is NULL-checked or passes it to a NULL-checking callee (`0x1b60c`). `GetClientPing` (`0x246f3`) returns error `0x49` for NULL. **A record with `conn = NULL` never touches the network layer.** `0x1fb5b` ("connection busy") returns 0 for NULL, so the per-client update builder `0x1f517` still runs for a state-3 bot (CPU only, output dropped).

## Removal

`RemoveClient` `0x1e94b(server, client)`: detach (`0x1e8bb`, `0x1e91f`), `0x1eb08(...,0)` (state 3 → `OnClientExitWorld`), clear `server+0x198` bit 2 if local, `OnRemoveClient` (shell `+0x0c`, site `0x1e9d1`), unlink, `count--`, free (`0x1ea24`: file transfer, arrays, name, record). Callers: `DisconnectNotify` `0x1e7ac`, server shutdown `0x29766` (all clients), `ServerDE+0xf8` `KickClient(HCLIENT)` `0x27662` (direct, no connection call). Kick by ID `0x29c04` (`.text 0x235d5`) instead asks `CNetMgr::Disconnect` (no-op for NULL).

## Virtual client (assessment)

Feasible with the engine's own function and **no dummy connection**: pass `conn = NULL`.

1. On the server thread (our `Update` wrapper), with a world running: `c = 0x1e3df([0x4e3d0], NULL, 0)`. `OnAddClient` runs.
2. Mimic `CMSG_HELLO`: `c+0x0c` = our client-data buffer (kept alive by us), `c+0x10` = length, `c+0x2b8 |= 0x100`.
3. Next tick the engine moves it to state 2; when `c+0x2b0 == 2` set `c+0x2b4 = 3` (the msg 9 ack). Next tick `OnClientEnterWorld` builds the player; `c+0x2a4` holds it. Repeat 3 after every world change.
4. Drop: `0x1e94b([0x4e3d0], c)` or `ServerDE+0xf8`.

**World change (observed 2026-12-11, both hosts).** The old world's objects, players included, are freed when it ends; the client keeps its user data (`+0x2a8`) pointing at the old player and its state may stay 3 until the engine puts it back (`ConnectClientToWorld`, `OnClientEnterWorld`, a new player). A client message delivered in between reaches the game's handler with the freed player: the game writes into freed memory, and in `client.exe` (heap reused at once) a later `MID_PLAYER_MULTIPLAYER_INIT` crashes in the weapon cleanup `0xf4ba0`/`0x5fc10` or in the heap. New player objects reuse old addresses, assigned to other clients.

`isLocal = 1` would skip steps 3 and the file check, but marks the bot `CIF_LOCAL` to the game (`GetClientInfoFlags` `ServerDE+0xec` `0x27607` maps flag 2 → 1) and touches `server+0x198`; avoid unless the file check blocks. A synthetic `HCLIENT` handed straight to the shell is worse: `0x1dd92`, the update builder and the ServerDE client functions walk the server list and read most fields above.

Open: whether object.lto treats `CIF_LOCAL` specially; the exact meaning of msgs 6, 8, 10, 13; whether the server file list (`server+0x794`) is non-empty on stock DM maps (pending files block a non-local client); the game's client-data format (players.md).

## World name

`StartWorld` (`server.dll` `0x2ac86`, thiscall `(mgr, name, flags, time)`; prints "Loaded world: %s" with `name`) opens `sprintf("%s.dat", name)` through the resource manager at `mgr+0x784` (`0x22fad(mgr+0x784, path, 1, mgr+0x1a4)`) and keeps the file record at `mgr+0x1a4`. The name is not stored elsewhere in the manager.

Chain (both hosts): `rec = [g_pServerMgr+0x1a4]` (NULL before the first world); `entry = [rec+0]` (hash entry); `entry+0x16` = NUL-terminated path as passed, e.g. `worlds/deathmatch/PM01.dat` (case as given); `word [entry+0x14]` = length incl. NUL. Evidence: `0x230ee` returns `0xa24c([rec],0)` = `entry+0x16`; `0xa098` copies the key to `entry+0x16`, length at `+0x14`; StartWorld itself uses this to compare the new name with the current one (`0x2acbd`). `rec+8` (word) is the file id sent in msg 6 (`0x1ed31`). Only written by StartWorld (`0x2adb7`) and zeroed by the manager init (`0x29647`); stays valid after a world ends.

## client.exe (built-in server)

client.exe (base `0x1ca0000`, no relocations) contains the same server code, compiled with different optimisation (FPO, inlined packet reads, SEH frames). All `candidate` (capstone reads, no run).

| server.dll | client.exe | Item | Same layout | Evidence in client.exe |
|---|---|---|---|---|
| `.data 0x4e3d0` | `.data 0xacc6c` | `g_pServerMgr` (`+4`: `mgr+0x314`) | yes | `0x66620`: `mov [0xacc6c], ecx; add ecx, 0x314; mov [0xacc70], ecx`, called first by `NewConnectionNotify` |
| `0x42678` | `.rdata 0x9787c` | net handler vtable | yes | slot 1 `0x58200`, slot 2 `0x58230` (`0x97880`, `0x97884`) |
| `0x20446` | `0x58200` | `NewConnectionNotify(conn, isLocal)` thiscall | yes | `call 0x66620`; `push isLocal, conn, this; call 0x546e0; ret 8` |
| `0x1e3df` | `0x546e0` | `CreateClient(server, conn, isLocal)` cdecl | yes | `[0xab66c]` check, `new(0x2d8)`, `rep stosd 0xb6`; `or [esi+0x2b8],2` / `or [mgr+0x198],2` (`0x547a7`); state `+0x2b0=1`, flags `|=8` (`0x547da`); `+0x84` = `0x2a060(...)`; link at `mgr+0x2f8` (`0x5490e`), `inc [mgr+0x2f4]`; `+0x2c0 = conn`, `+0x2a4 = 0`, `+0x2ac` id < 255 (`0x54972`..`0x549b7`); `+0x2d4`; log `0x549dd`; `call [[mgr+0x328]+8]` (`0x549ef`); msgs 4, `0xc` via `0x595b0`; `0x552a0(mgr, c, 1)` |
| `0x1e94b` | `0x550b0` | `RemoveClient(server, client)` cdecl | yes | log `0x550ce`; `test [esi+0x2b8],2` → `and [mgr+0x198],~2` (`0x55147`); `0x552a0(...,0)`; `call [[mgr+0x328]+0xc]` (`0x5516f`); unlink, `dec [mgr+0x2f4]`, free `0x551a0` |
| `0x4db8c` | `.data 0xab66c` | `ForceRemote` console variable | yes | cvar table `.data 0xa1ce4` → "ForceRemote", `0xa1cec` → `0xab66c` (server.dll `0x45eec`/`0x45ef4`); read at `0x5473c` (CreateClient), `0x16480`, `0x3d980` (local driver sets `conn+0x60 = 1` at `0x3d98f`) |
| `0x1eb08` | `0x552a0` | `SetClientState` | yes | `+0x2b0`; 3 → `0x55310` + `0x55390`; leaving 3 → `0x556b0` |
| `0x1eb5f` | `0x55310` | `CanEnterWorld` | yes | `[mgr+0x190] != 0` → 0; then `+0x2b8` `0x100`, `2`, `1` (no log string in client.exe) |
| `0x1ec0f` | `0x55390` | `ConnectClientToWorld` | yes | `+0x2b0 = 1→2` (`0x55665`), `+0x2b4 = 0` (`0x5566b`); extra: local client (`flag 2`) stores `[mgr+0x19c]` in client global `0xaacd8` (`0x5542f`) |
| `0x1dd92` | `0x53c00` | `PutClientInWorld` | yes | `+0x2b4` 1/2/3 (`0x53c2a`, `0x53d1d`, `0x53d2d`); `call [[mgr+0x328]+0x10](shell, c, [c+0xc], [c+0x10])` (`0x53d86`..`0x53d96`); `+0x2a4 = ret+8` (`0x53de1`) |
| `0x21601` | `0x5adc0` | `OnHello` (msg 5) | yes | `+0x10` = len, `+0x0c` = `new(len)` (`0x5ae42`, `0x5ae56`); `+0x2b8 |= 0x100` (`0x5ae66`) |
| `0x215d5` | `0x5ad20` | `OnEnterWorldAck` (msg 9) | yes | `+0x2b4 = 1` / `3` (`0x5ada0`, `0x5adb3`) |
| `0x2158a` | `0x5aca0` | msg 11 → `OnMessage` | yes | trailing byte from packet end `+0x38` (inlined `0x216ae`); `call [[mgr+0x328]+0x24](shell, c, id, msg+8)` (`0x5ad08`) |
| `0x2763f` / `0x27652` | `0x61b30` / `0x61b50` | `ServerDE` Set/GetClientUserData | yes | `[c+0x2a8]` |
| `0x2ac86` | `0x671c0` | `StartWorld` | yes | `mgr+0x19c`, `+0x1a4`, `+0x784` (`0x671fb`..`0x6721a`), `+0x190` (`0x67269`); log at `0x67406`; `0x5cf00(mgr+0x784, path, 1, mgr+0x1a4)` (`0x67305`) |
| `0x230ee` / `0xa24c` | `0x5d090` / `0x24500` | file record name | yes | `[rec]` → `entry+0x16`, length `word entry+0x14` |
| `0x1da4f` | `0x4f370` | `CPacket::ReadString` (thiscall packet) | yes | `+0x3c` pos, `+0x3a` end, `+0x58` buffer, `+0x5c` size |
| `0x42464` | `.rdata 0x97b28` | reader vtable (ctor `0x13f2c` / `0x3b7c0`) | yes | 16 slots; `+4` byte `0x3b810`, `+8` word `0x3b8c0`, `+0xc` dword `0x3b970`, `+0x10` float `0x3ba20`, `+0x14` string `0x3bad0` (→ `0x4f370`), `+0x20` vector `0x3bd90`, `+0x28` compressed position `0x3bf70` (uses reader `+4`); all read packet `[reader+8]`: bound `+0x38` length and `+0x5c` size, pos `+0x3c`, error flag `+0x44 |= 2` |

CreateClient differences: none for `conn = NULL`. No max-client or single-local-client check in either copy (client.exe only inlines the message writes and adds an overflow log). The only client.exe-only behaviour found is the `0xaacd8` world publish for a local (flag 2) client in `ConnectClientToWorld` (global read by client code at `0x15d18`); a non-local bot (flag 2 clear) never reaches it.

Addresses and their status: [symbols.md](symbols.md).
