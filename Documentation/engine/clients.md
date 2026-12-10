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

`isLocal = 1` would skip steps 3 and the file check, but marks the bot `CIF_LOCAL` to the game (`GetClientInfoFlags` `ServerDE+0xec` `0x27607` maps flag 2 → 1) and touches `server+0x198`; avoid unless the file check blocks. A synthetic `HCLIENT` handed straight to the shell is worse: `0x1dd92`, the update builder and the ServerDE client functions walk the server list and read most fields above.

Open: whether object.lto treats `CIF_LOCAL` specially; the exact meaning of msgs 6, 8, 10, 13; whether the server file list (`server+0x794`) is non-empty on stock DM maps (pending files block a non-local client); the game's client-data format (players.md).

client.exe (server built in) has the same strings: "New client, id" referenced at `0x549de`, "OnClientEnterWorld returned NULL!" at `0x53da1`, "Removing client, id" at `0x550cf` (byte scans; client.exe not yet imported in Ghidra).

Addresses and their status: [symbols.md](symbols.md).
