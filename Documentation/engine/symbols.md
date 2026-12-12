# Symbols

Build kpc-3a03f879 ([binary.md](binary.md)). RVAs per module; add the module's load base at run time. Code uses `confirmed` entries only.

## Functions

| Name | Module | RVA | Evidence | Status |
|---|---|---|---|---|
| `ObjectDLLSetup(int *nDefs, ServerDE *, int *version)` | `object.lto` | `0xfdab0` | Export; stores arg 2 in `0x16de80`, `*arg3 = 1`, returns array from class list `0x16de84`, count to `*arg1` | confirmed (wrapped by kpcbot, runs 2026-12-10) |
| `GetServerShellFunctions(create *, destroy *)` | `object.lto` | `0xfda20` | Export; writes `0x100fcc10` and `0x100fcef0` to its two arguments | confirmed (wrapped by kpcbot, runs 2026-12-10) |
| `GetServerShellVersion` | `object.lto` | `0xfda40` | Export; returns 2 | candidate |
| `SetInstanceHandle(void *)` | `object.lto` | `0xfda50` | Export; stores to `0x16de78` | candidate |
| `CreateServerShell(ServerDE *)` | `object.lto` | `0xfcc10` | Returned by `GetServerShellFunctions`; `new(0x1b0c)`, ctor `0xfd040`, returns `[0x16de60]` | confirmed (wrapped by kpcbot, runs 2026-12-10) |
| `DeleteServerShell(shell)` | `object.lto` | `0xfcef0` | Returned by `GetServerShellFunctions`; frees the index-file objects | confirmed (wrapped by kpcbot, runs 2026-12-10) |
| `CServerShell::CServerShell` | `object.lto` | `0xfd040` | Called by `CreateServerShell` on the new block; writes vtable and the callback table | candidate |
| `CreateServer` | `server.dll` | `0x2372e` | Export | candidate |
| `DeleteServer` | `server.dll` | `0x23980` | Export | candidate |

## Data

| Name | Module | RVA | Evidence | Status |
|---|---|---|---|---|
| `g_pServerDE` | `object.lto` | `0x16de80` | Written by `ObjectDLLSetup` and `CreateServerShell` from their `ServerDE *` argument | candidate |
| `g_pServerShell` | `object.lto` | `0x16de60` | Written with the new shell in `CreateServerShell`, which returns it | candidate |
| `g_ClassDefList` (head of the class definition list) | `object.lto` | `0x16de84` | Walked through `+4` links by `ObjectDLLSetup` | candidate |
| `g_hInstance` | `object.lto` | `0x16de78` | Written by `SetInstanceHandle` | candidate |
| `CServerShellDE` vtable | `object.lto` | `0x11f20c` | First vtable written by the shell ctor (base class) | candidate |
| `CServerShell` vtable | `object.lto` | `0x11f1c0` | Second vtable written by the shell ctor (derived class) | candidate |

## Structures

| Name | Module | Offset | Evidence | Status |
|---|---|---|---|---|
| shell callback table (`ServerShellDE`) | `object.lto` | `shell+0x04`, 18 pointers to `+0x48` | Shell ctor `0xfd067`..`0xfd0de` writes thunks `0xfd480`..`0xfd650` | candidate |
| shell `OnClientEnterWorld` entry | `object.lto` | `shell+0x10`, cdecl `BaseClass *(shell, HCLIENT, void *data, uint32 len)` | `server.dll` `0x1deb8`; wrapped: local player entered on `client.exe` | confirmed (run 2026-12-10) |
| shell `PostStartWorld` entry | `object.lto` | `shell+0x1c`, cdecl `void(shell)` | `server.dll` `0x2af74`; wrapped: fires once per world start | confirmed (run 2026-12-10) |
| shell `Update` entry | `object.lto` | `shell+0x34`, cdecl `void(shell, float dt)` | `server.dll` `0x2a2e5`; wrapped: ~123/s on Dedicated.exe, 30-58/s on client.exe | confirmed (run 2026-12-10) |
| shell size | `object.lto` | `0x1b0c` | `push 0x1b0c; call new` in `CreateServerShell` | candidate |

## server.dll

| Name | Module | RVA | Evidence | Status |
|---|---|---|---|---|
| `LoadObjectDLL(server)` | `server.dll` | `0xbfcc` | References `"object.lto"`; temp-path copy, then `0x1e62` and `0x2be32` | candidate |
| `LoadObjectDLLSetup(path, ServerDE *, out, version *)` | `server.dll` | `0x1e62` | `LoadLibraryA`, `GetProcAddress("ObjectDLLSetup")`, version must be 1 | candidate |
| `LoadShellDLL(path, "ServerShell", out, 2, version *)` | `server.dll` | `0x2be32` | Builds `Get%sFunctions` / `Get%sVersion`, version must equal arg 4 | candidate |
| `ClientEnterWorld(server, client)` | `server.dll` | `0x1dd92` | Calls `[shell+0x10]`, error string `0x473f0` | candidate |
| shell `Update` call | `server.dll` | `0x2a2e5` | `push float [server+0x1f0]; push shell; call [shell+0x34]` | candidate |
| IAT `LoadLibraryA` / `FreeLibrary` / `GetProcAddress` | `server.dll` | `0x42018` / `0x4201c` / `0x42020` | Import table; `GetProcAddress` hooked by name | confirmed (run 2026-12-10) |
| `TCPDriver::HostSession` | `server.dll` | `0x2dd0e` | String; binds through `0x2d45d`, `0x2d4a0` | candidate |
| `BuildBindAddress(sockaddr *, port)` | `server.dll` | `0x2d45d` | `inet_addr(BindIP)` or `INADDR_ANY` when unset | confirmed (run: bind to 255.255.255.255 traced) |
| `BindIP` storage (`char *`) | `server.dll` | `0x4db48` | Console variable table entry `0x45d98` (name `"BindIP"`) | candidate |
| Server interface vtable (`CreateServer`'s object `0x4e300`) | `server.dll` | `0x42604` | Static ctor `0x23112`; slot `+0x68` host (`0x23534`) | candidate |
| `server->shell` | `server.dll` | `+0x328` | Loaded before every `call [shell+N]` | candidate |
| `server->frameTime` (float) | `server.dll` | `+0x1f0` | Pushed as `Update`'s argument | candidate |
| `client->clientData`, `->clientDataLen` | `server.dll` | `+0x0c`, `+0x10` | `OnClientEnterWorld` arguments | candidate |
| `client->hObject` | `server.dll` | `+0x2a4` | Stored from the returned object's `+0x8` | candidate |

## Dedicated.exe

| Name | Module | RVA | Evidence | Status |
|---|---|---|---|---|
| Frame limiter (`MaxFPS`) | `client.exe` | `0x13570`, value `0xab640` | [dedicated.md](dedicated.md#clientexe); setting `MaxFPS` at the console changed the measured rate | confirmed (run 2026-12-12) |
| `main` | `Dedicated.exe` | `0x1ca0` | Banner, server.dll load, "Ready.", main loop | candidate |
| `ParseCommandLine(argc, argv)` | `Dedicated.exe` | `0x1a30` | `-exec`, `+gamespy_port`, `+variables` | candidate |
| `RegisterCommands` | `Dedicated.exe` | `0x17f0` | `AddCommand` for every built-in | candidate |
| `AddCommand(list, name, handler)` (thiscall) | `Dedicated.exe` | `0x1690` | Called by `0x17f0`; our `bot` command added through it | confirmed (run 2026-12-10) |
| command list | `Dedicated.exe` | `0x13f00` | `this` of every `AddCommand` | confirmed (run 2026-12-10) |
| `ExecLine(const char *)` (cdecl) | `Dedicated.exe` | `0x1b60` | Called for each typed line; our `KPCBOT_EXEC` runs `start` through it | confirmed (run 2026-12-10) |
| `Print(console, fmt, ...)` (cdecl) | `Dedicated.exe` | `0x2c50` | Every console message; our `bot` output shown | confirmed (run 2026-12-10) |
| console object | `Dedicated.exe` | `0x16944` | First argument of `Print` | confirmed (run 2026-12-10) |
| `"debuglevel 0"` | `Dedicated.exe` | `0x10d3c` (`.data`) | Run by the host function before hosting | confirmed (patched by `KPCBOT_DEBUGLEVEL`) |
| `HostGame` | `Dedicated.exe` | `0x3740` | "Failed to host game.", server vtable `+0x68` | candidate |
| command handler | `Dedicated.exe` | — | `void cdecl(Args *{argc, argv[32]}, 0, 0)`, from `0x1630` | confirmed (run 2026-12-10) |
| IAT `timeGetTime` | `Dedicated.exe` | WINMM import | Called each main-loop iteration after "Ready." | confirmed (run 2026-12-10) |

## cshell.dll

| Name | Module | RVA | Evidence | Status |
|---|---|---|---|---|
| start-up variable checks (`runworld`, `host`, `connect`, `playdemo`) | `cshell.dll` | `0xc7a00`..`0xc7c53` | Console variable reads; `+runworld` started PM01 | confirmed for `runworld` (run 2026-12-10) |
| `LoadWorld(world, ...)` single player | `cshell.dll` | `0xcd030` | thiscall, `ret 0x18`; StartGameRequest `m_Type = 4`, no game info | candidate |
| Host Game screen: start host | `cshell.dll` | `0x15560` | thiscall (screen); `m_Type = 0`, game info `0x1c6e00` len 0x1914, `call [g_pClientDE+4]` | candidate |
| Host Game screen: save selections | `cshell.dll` | `0x15490` | gametype = list selection + 1 → settings group 8 idx 5 (`0xdb800`) | candidate |
| Host Game screen: key handler | `cshell.dll` | `0x15100` | item 0xf + Enter/click → `0x15490`, `0x15560` | candidate |
| Fill game info from settings | `cshell.dll` | `0xbf990` | thiscall on `0x1c5db0`; writes `+0x1050` (= `0x1c6e00`) +0x00..+0x3c; run 2026-12-11: scripted host and bots in client.exe ([report](../implementation/reports/m6_ingame_host.md)) | confirmed |
| Join game | `cshell.dll` | `0x19140` | `m_Type = 2`, NetSession at request +0x194 | candidate |
| Settings table / load / set | `cshell.dll` | `0x11f428` / `0xdbb00` / `0xdb800` | 0x58-byte entries; load reads console var by name; `Set(group, idx, float)` ; run 2026-12-11: `+c_MaxPlayers 8` read back as 8 ([report](../implementation/reports/m6_ingame_host.md)) | confirmed |
| Settings object | `cshell.dll` | `0x1d30e4` | value floats at +0x1624 `c_GameType` … ([dedicated.md](dedicated.md)); run 2026-12-11: scripted host and bots in client.exe ([report](../implementation/reports/m6_ingame_host.md)) | confirmed |
| `ClientDE::StartGame` | `cshell.dll` | `[g_pClientDE]+4` | cdecl(StartGameRequest*), `add esp,4` at `0x157a4`, `0xcd28f`; run 2026-12-11: scripted host and bots in client.exe ([report](../implementation/reports/m6_ingame_host.md)) | confirmed |
| Console registrar | `cshell.dll` | `0xc50f0` | `push fn; push name; call [iface+0x40]` × 65; no host/map command | candidate |
| `-host` / `-world` parse (dead) | `client.exe` | `0x6a90` / `0x6aad` | app `0x1d49ee0`+0x74/+0x7c; no reader | candidate |
| `CreateClientShell(ClientDE*)` / `DeleteClientShell` | `cshell.dll` | `0xc5b40` / `0xc5e00` | stored by export `GetClientShellFunctions` `0xc5f30`; create writes `g_pClientDE` (`0xc5b59`), `new(0x17d0)`, ctor `0xc5f70`; run 2026-12-11: scripted host and bots in client.exe ([report](../implementation/reports/m6_ingame_host.md)) | confirmed |
| Console interface `[0x1c8de0]` (= `ClientDE+0x410`): vt+0x40 `Register(name, fn)`, vt+0x28 `RunConsoleString(line)` | `cshell.dll` | `0x1c8de0` | registrar `0xc50f0` (`push fn; push name; call [eax+0x40]`), `0x2794b` (`push "MaxFPS 30"; call [edx+0x28]`), thiscall; command fn cdecl `(argc, argv)` without the command name (`0xc4360`); run 2026-12-11: `bot` registered and run ([report](../implementation/reports/m1_loader.md)) | confirmed |
| `ClientDE+0x220` print line | `cshell.dll` | `[g_pClientDE]+0x220` | `push "Spectator mode ON"; call [ecx+0x220]` (`0xc39b2`); who pops the argument is open (kpcbot restores esp); run 2026-12-11 without fault | candidate |
| `g_pClientShell` | `cshell.dll` | `0x1c8de8` | single write `0xc65b8` in ctor | candidate |
| `CClientShell` vtable / `Update` | `cshell.dll` | `0xff720` / `+0x34` = `0xc8bc0` | 23 slots (Blood 2 order); engine thunk `shell+0x44` = `0xc6950` `jmp [vt+0x34]`; run 2026-12-11: scripted host and bots in client.exe ([report](../implementation/reports/m6_ingame_host.md)) | confirmed |
| shell game state / menu manager | `cshell.dll` | shell `+0x1398` / `+0x1380` | state 2 menu, 1 playing, 5 loading; mgr `new(0x105c)` at `0xc7718`, main menu `[mgr+0x1004]`; run 2026-12-11: scripted host and bots in client.exe ([report](../implementation/reports/m6_ingame_host.md)) | confirmed |
| `EnterLoading(bool)` / `LeaveLoading(state)` | `cshell.dll` | `0xcdc80` / `0xcdcf0` | thiscall shell, `ret 4`; state 5 in/out; run 2026-12-11: scripted host and bots in client.exe ([report](../implementation/reports/m6_ingame_host.md)) | confirmed |
| Host Game screen instance | `cshell.dll` | main menu `+0x220c`; `[0x12816c]` after build | ctors `0x11c30`→`0xd680`→`0x13d80`, vtable `0xfd568`, build vt+8 `0x13f30` | candidate |
| `NetMgr::Init` / select service | `cshell.dll` | `0xbf6d0` / `0x15500` | this `0x1c5db0`; `ClientDE+0x3e8` InitNetworking, `+0x3ec` GetServiceList, `+0x3f0` free, `+0x3f4` SelectService; run 2026-12-11: scripted host and bots in client.exe ([report](../implementation/reports/m6_ingame_host.md)) | confirmed |
| session string builder | `cshell.dll` | `0xdcb30` | cdecl `(buf, 0x1000, name, host, level, type, plrs, maxc)`; run 2026-12-11: scripted host and bots in client.exe ([report](../implementation/reports/m6_ingame_host.md)) | confirmed |
| client data fill | `cshell.dll` | `0xb9910` | thiscall `0x1c8738`; layout in [dedicated.md](dedicated.md); run 2026-12-11: scripted host and bots in client.exe ([report](../implementation/reports/m6_ingame_host.md)) | confirmed |
| settings `SetString(group, idx, str)` / `LoadString(id)` | `cshell.dll` | `0xdb980` / `0xdcca0` | thiscall `ret 0xc` / cdecl; run 2026-12-11: scripted host and bots in client.exe ([report](../implementation/reports/m6_ingame_host.md)) | confirmed |

## Client records (server.dll)

From [clients.md](clients.md).

| Name | Module | RVA | Evidence | Status |
|---|---|---|---|---|
| `g_pServerMgr` | `server.dll` | `0x4e3d0` | Written by `0x2a3a2` (`this`), read as server by `0x20afe` callers, `0x27662` | candidate |
| `CServerMgr` net handler vtable | `server.dll` | `0x42678` | Stored by ctor `0x237d3`; slots `0x20446`, `0x20466` | candidate |
| `CreateClient(server, conn, isLocal)` | `server.dll` | `0x1e3df` | "New client, id %d, for a total of %d."; `new(0x2d8)`; calls shell `+0x08` at `0x1e62f` | confirmed (run 2026-12-10) |
| `NewConnectionNotify(conn, isLocal)` thiscall | `server.dll` | `0x20446` | Vtable slot 1; called from `CNetMgr` `0x1b988` with `conn+0x60 & 1` | candidate |
| `DisconnectNotify(conn)` thiscall | `server.dll` | `0x20466` | Vtable slot 2; → `0x1e7ac` → `0x1fc04` + `0x1e94b` | candidate |
| `FindClientByConn(server, conn)` | `server.dll` | `0x1fc04` | Walks `server+0x2f8` list comparing `+0x2c0` | candidate |
| `RemoveClient(server, client)` | `server.dll` | `0x1e94b` | "Removing client, id %d, leaving %d."; shell `+0x0c` at `0x1e9d1`; `count--` | confirmed (run 2026-12-10) |
| `FreeClient(server, client)` | `server.dll` | `0x1ea24` | Frees `+0x84`, `+0x88`, `+0x90`, `+0x98`, `+0x2bc`, record | candidate |
| `SetClientState(server, client, state)` | `server.dll` | `0x1eb08` | Writes `+0x2b0`; 3 → `0x1eb5f` + `0x1ec0f`; leaving 3 → `0x1eda5` | confirmed (run 2026-12-10) |
| `CanEnterWorld(server, client)` | `server.dll` | `0x1eb5f` | "didn't get CFLAG_GOT_HELLO"; tests `+0x2b8` `0x100`, `2`, `1` | confirmed (run 2026-12-10) |
| `ConnectClientToWorld(server, client)` | `server.dll` | `0x1ec0f` | "sm_ConnectClientToWorld"; state 2, `+0x2b4 = 0` | confirmed (run 2026-12-10) |
| `PutClientInWorld(server, client)` | `server.dll` | `0x1dd92` | Calls shell `+0x10` at `0x1deb8` when `+0x2b4 == 3` or local; state 3 | confirmed (run 2026-12-10) |
| `ClientExitWorld(server, client)` | `server.dll` | `0x1eda5` | Calls shell `+0x14` at `0x1eddd`; clears `+0x2a4` | candidate |
| `UpdateClient(server, client)` | `server.dll` | `0x1ee30` | Per tick from `0x29ecf`; state 1 → `0x1eb08(3)`, 2 → `0x1dd92` | confirmed (run 2026-12-10) |
| `SendToClient(server, client, id, packet, alsoAttached, flags)` | `server.dll` | `0x20afe` | Skips send when `client+0x2c0 == 0` | candidate |
| `CNetMgr::Send(netmgr, packet, conn, flags)` thiscall | `server.dll` | `0x1b63b` | Returns 0 for NULL `conn` | candidate |
| `CNetMgr::Disconnect(netmgr, conn, reason)` thiscall | `server.dll` | `0x1b60c` | "CNetMgr::Disconnect called"; no-op for NULL | candidate |
| `ProcessClientPackets(server)` | `server.dll` | `0x21261` | Dispatch through `.data 0x4df00` by `id & 0x3f` | candidate |
| `OnHello` (msg 5) | `server.dll` | `0x21601` | "got CMSG_HELLO"; sets `+0x0c`, `+0x10`, flag `0x100` | candidate |
| `OnEnterWorldAck` (msg 9) | `server.dll` | `0x215d5` | Sets `+0x2b4` to 1 or 3 | candidate |
| `ServerDE::KickClient(HCLIENT)` | `server.dll` | `0x27662` | `ServerDE+0xf8` (stored at `0x25b75`); → `0x1e94b([0x4e3d0], c)` | candidate |
| `ServerDE::GetClientInfoFlags(HCLIENT)` | `server.dll` | `0x27607` | `ServerDE+0xec`; flag `2` → `CIF_LOCAL` (1) | candidate |
| `ServerDE::SetClientUserData` / `GetClientUserData` | `server.dll` | `0x2763f` / `0x27652` | `ServerDE+0xf0` / `+0xf4`; `client+0x2a8` | candidate |
| `ServerDE::GetClientPing(HCLIENT, float *)` | `server.dll` | `0x246f3` | "ServerDE::GetClientPing"; NULL conn → error `0x49` | candidate |
| `CLocalDriver` connect | `server.dll` | `0x148d0` | Sets `conn+0x60 = 1`, calls `0x1b988` | candidate |
| `StartWorld(mgr, name, flags, time)` thiscall | `server.dll` | `0x2ac86` | "Loaded world: %s" with `name`; opens `"%s.dat"`, file record to `mgr+0x1a4` | candidate |
| current world file record | `server.dll` | `mgr+0x1a4`; name = `[[mgr+0x1a4]]+0x16` (`"<name>.dat"`), length word `+0x14` | `0x230ee` → `0xa24c`; key copy in `0xa098` | candidate |
| `g_pServerMgr` | `client.exe` | `.data 0xacc6c` | Written by `0x66620` (`this`; `0xacc70` = `+0x314`), called first by `0x58200`; run 2026-12-11: scripted host and bots in client.exe ([report](../implementation/reports/m6_ingame_host.md)) | confirmed |
| `NewConnectionNotify` thiscall | `client.exe` | `0x58200` | Vtable `0x9787c` slot 1; → `0x546e0` | candidate |
| `CreateClient(server, conn, isLocal)` | `client.exe` | `0x546e0` | "New client, id" at `0x549dd`; same offsets as `server.dll` ([clients.md](clients.md#clientexe-built-in-server)); run 2026-12-11: scripted host and bots in client.exe ([report](../implementation/reports/m6_ingame_host.md)) | confirmed |
| `RemoveClient(server, client)` | `client.exe` | `0x550b0` | "Removing client, id" at `0x550ce`; shell `+0x0c` at `0x5516f` | candidate |
| `ForceRemote` cvar | `client.exe` | `.data 0xab66c` | Cvar table `0xa1ce4`/`0xa1cec`; read in `0x546e0` | candidate |
| `SetClientState` / `CanEnterWorld` / `ConnectClientToWorld` | `client.exe` | `0x552a0` / `0x55310` / `0x55390` | `+0x2b0`, `mgr+0x190`, `+0x2b4 = 0` | candidate |
| `OnHello` / `OnEnterWorldAck` / msg 11 | `client.exe` | `0x5adc0` / `0x5ad20` / `0x5aca0` | `+0x0c`/`+0x10`/`0x100`; `+0x2b4` 1/3; shell `+0x24` | candidate |
| `StartWorld` | `client.exe` | `0x671c0` | "Loaded world" at `0x67406`; `mgr+0x1a4` via `0x5cf00`, name via `0x5d090` → `0x24500` (`+0x16`); run 2026-12-11: scripted host and bots in client.exe ([report](../implementation/reports/m6_ingame_host.md)) | confirmed |
| `CPacket::ReadString` / reader vtable | `client.exe` | `0x4f370` / `.rdata 0x97b28` | Same packet offsets (`+0x38`, `+0x3a`, `+0x3c`, `+0x58`, `+0x5c`) and slot order as `server.dll` `0x1da4f` / `0x42464` | candidate |

## ServerDE

From [serverde.md](serverde.md).

| Name | Module | RVA | Evidence | Status |
|---|---|---|---|---|
| `CreateServerDE(mgr)` | `server.dll` | `0x23ebc` | `new(0x2e4)`, vtable `0x4273c`, `+0x2d8`/`+0x2dc`/`+0x2e0`; called at `0x29718`, stored `mgr+0x430` | candidate |
| `FillServerDE(ServerDE *)` | `server.dll` | `0x2590b` | 179 `mov [eax+off], fn` stores `+0x04`..`+0x2d4` | candidate |
| ServerDE vtable | `server.dll` | `0x4273c` | 75 slots, `CSBase::*` strings | confirmed (run 2026-12-10) |
| CommonLT vtable | `server.dll` | `0x426f4` | 18 slots, `CommonLT::*` strings | candidate |
| PhysicsLT vtable | `server.dll` | `0x42698` | 23 slots, `PhysicsLT::*` strings | candidate |
| server manager global | `server.dll` | `0x4e3d0` | Read by every ServerDE implementation | confirmed (run 2026-12-10) |
| `g_pPhysicsLT` | `object.lto` | `0x16de64` | Shell ctor `0xfd128` stores `ServerDE+0x2dc` | candidate |
| `g_pCommonLT` | `object.lto` | `0x16de68` | Shell ctor `0xfd134` stores `ServerDE+0x2d8` | candidate |
| `GetNextClient` | `server.dll` | `0x274c9` | `ServerDE+0xcc`; list `mgr+0x2f8` | candidate |
| `GetClientName` | `server.dll` | `0x27593` | `ServerDE+0xe4`; `client+0x2bc` | candidate |
| `GetClientID` | `server.dll` | `0x2757f` | `ServerDE+0xe0`; `client+0x2ac` | candidate |
| `Set/GetClientUserData` | `server.dll` | `0x2763f`/`0x27652` | `ServerDE+0xf0/+0xf4`; `client+0x2a8` | candidate |
| `Set/GetClientInfoFlags` | `server.dll` | `0x275b9`/`0x27607` | `ServerDE+0xe8/+0xec`; `client+0x2b8` | candidate |
| `KickClient` | `server.dll` | `0x27662` | `ServerDE+0xf8`; "Removing client" | candidate |
| `GetClientPing` | `server.dll` | `0x246f3` | ServerDE vtable `+0xcc`; string | candidate |
| `GetTime` / `GetFrameTime` | `server.dll` | `0x27084` / `0x27090` | `ServerDE+0x24/+0x28`; `mgr+0x20c` / `+0x1f0` | candidate |
| `GetObjectPos` / `SetObjectPos` | `server.dll` | `0x281e2` / `0x28213` | `ServerDE+0x1d0/+0x1d4`; `obj+0x40` | confirmed (run 2026-12-10) |
| `GetObjectRotation` / `SetObjectRotation` | `server.dll` | `0x28496` / `0x28505` | `ServerDE+0x1e8/+0x1ec`; strings | candidate |
| `HandleToObject` / `ObjectToHandle` | `server.dll` | `0x26e16` / `0x26e09` | `ServerDE+0x130/+0x12c` | candidate |
| `IntersectSegment` / `CastRay` | `server.dll` | `0x20345` / `0x261a5` | `ServerDE+0x90/+0x94` | candidate |
| `StartMessage` / `EndMessage` | `server.dll` | `0x24faf` / `0x25244` | ServerDE vtable `+0xac/+0xb4` | candidate |
| `RunGameConString` / `GetGameConVar` | `server.dll` | `0x245f8` / `0x2468a` | CommonLT vtable `+0x28/+0x34` | candidate |

### Object handles in messages

Packets are byte-aligned (no bit packing): buffer `pkt+0x58`, read position word `pkt+0x3c`; the message reader/writer (`LMessage`) is embedded at `pkt+8`, its `+8` = packet, its `+4` = object handler. An object is one little-endian **16-bit id**, `0xffff` = NULL; on a network packet (`pkt+0x44` bit 0 clear) the id is the engine object's `+0x70` word.

| Name | Module | RVA | Evidence | Status |
|---|---|---|---|---|
| `CSBase::ReadFromMessageObject(hRead)` | `server.dll` | `0x610a` | ServerDE vtable `0x4273c` +0x64 (object.lto `0xfea92` calls `[g_pServerDE]+0x64`); string at `0x612f`; calls reader `vt+0x38(&hObj)`, returns hObj; `ret 4` | candidate |
| `LMessage` vtable (reader/writer) | `server.dll` | `0x42464` | ctor `0x13f2c`; slot 1 `0x13f62` byte via `0x1202e`; `+0x38` ReadObject `0x140fb`: if `this+4` handler, `handler->vt[0](this, &hObj)`, else reads a word (`0xc9ec`) and returns NULL | candidate |
| Server object handler (`mgr+0x30c`) | `server.dll` | vtable `0x42a28`, ctor `0x2bf26` | created at `0x293de` (`this+4` = server mgr); copied into each client packet's reader `+4` by `0x2bd05` (`pkt+0xc = mgr+0x30c`) before `OnMessage` (`0x215a7`) | candidate |
| handler `ReadObject` (slot 0) | `server.dll` | `0x2bf38` | word `id` (`0xc9ec`); `0xffff` → NULL; network: `id < mgr+0x410` and `mgr+0x40c[id*8]` byte == 1 → HOBJECT = `[mgr+0x40c + id*8 + 4]`; `pkt+0x44` bit 0 set (save/load): searches the 11 object lists `g_pServerMgr+0x6ac` for `obj+0x72 == id` | candidate |
| handler `WriteObject` (slot 1) | `server.dll` | `0x2bfc3` | writes word `hObj+0x70` (save/load: `+0x72`), NULL → `0xffff`, via `0xca59` | candidate |
| object id `obj+0x70` (word) | `server.dll` | `0x2a87a` | object creation `0x2a765`: `obj+0x70 = id`, table `mgr+0x40c[id] = {byte 1, obj}`; HOBJECT = this engine object pointer | candidate |
| `CSBase::WriteToMessageObject` (ClientDE `+0x38`) | `client.exe` | `0x1dfe0` | ClientDE vtable `0x975c0` slot `+0x38`, string `0xa1004`; calls writer `vt+0x78` (`0x3c900` in `LMessage` vtable `0x97b28`) → `[writer+4]->vt[1](writer, hObj)` | candidate |
| client object handler | `client.exe` | vtable `0x97890` | slot 1 `0x16b30` writes word `hObj+0x70` (NULL branch `0x16bf8`); slot 0 `0x16a80` reads word, `0xffff` → NULL, else lookup `0x56a0` | candidate |

## Players and weapons (object.lto, cshell.dll)

From [players.md](players.md).

| Name | Module | RVA | Evidence | Status |
|---|---|---|---|---|
| `MID_CON_COMMAND` flags table | `object.lto` | `0x16d8a0` (+4·id), handlers `0x16d98c` | filled by `0xfba60` from the shell ctor; dispatch `0xfb910`; `spectator` (0x2d) flags 3 | confirmed (run 2026-12-11: flags read 3; set to 0, a client's `spectator` was granted) |
| `ServerDE+0x1f8` GetObjectFlags(HOBJECT) | `server.dll` | `0x28233` | [serverde.md](serverde.md) | confirmed (run 2026-12-11: a player reads `0x010d2c8f`, bit `0x2000` cleared by the client's `spectator`) |
| Spectator toggle | `cshell.dll` | `0xc3920` → `0xbd1a0` | clears client object flag `0x2000`, sends `MID_PLAYER_FLAGS` `0x22` (`0xcd3c0`); server `0xf2da0` copies it | confirmed (run 2026-12-11) |
| `CServerShell::OnAddClient` | `object.lto` | `0xfdf50` | Shell vtable `0x11f1c0` slot 2; logs `"OnAddClient (id %d)"` | candidate |
| `CServerShell::OnClientEnterWorld(hClient, data, len)` | `object.lto` | `0xfe2a0` | Slot 4; log `"OnClientEnterWorld..."`; copies 0x44 dwords to `0x15ba58`, returns `0xfe0a0` result | confirmed (run 2026-12-10) |
| `CServerShell::OnClientExitWorld` | `object.lto` | `0xfe320` | Slot 5; `SetClientUserData(h, 0)` | candidate |
| `CServerShell::OnMessage(hClient, BYTE id, HMESSAGEREAD)` | `object.lto` | `0xfe3a0` | Slot 9; prints `"Server OnMessage: %i %s"` with `0x142c24[id]`; `ret 0xc` | confirmed (run 2026-12-10) |
| `CServerShell::OnCommandOn/Off` (empty) | `object.lto` | `0xfd420` | Slots 11, 12 both point to a lone `ret` | candidate |
| `CServerShell::Update` | `object.lto` | `0xffb70` | Slot 13; `ShowServerTicks` string | candidate |
| `CServerShell::CreatePlayer(hClient)` | `object.lto` | `0xfe0a0` | Called by `0xfe2a0`; `GetClientName`, client-ref walk, `CreateObject`, `"Created Player with id %d"` | candidate |
| `CServerShell::AttachPlayer(player, hClient)` | `object.lto` | `0xfdfb0` | Writes `player+0x120`, `SetClientUserData`, sends MID 0x16/0x17 | candidate |
| `CreatePlayerObject(ObjectCreateStruct *)` | `object.lto` | `0xee8b0` | `SDE+8 GetClass("CPlayerObj")`, `SDE+0x18 CreateObject` | candidate |
| `ObjectCreateStruct::ObjectCreateStruct` | `object.lto` | `0x523f0` | Initialises the 0x280-byte struct passed to `0xee8b0` | candidate |
| `CPlayerObj` ClassDef | `object.lto` | `0x1488c8` | Name ptr `0x131c74`, construct `0xee6d0`, size 0x2b8 at +0x24 | candidate |
| `CPlayerObj::CPlayerObj` | `object.lto` | `0xee960` | Called by construct fn `0xee6d0`; writes vtable `0x11efb0` | candidate |
| `CPlayerObj` vtable | `object.lto` | `0x11efb0` | Written by `0xee960` | candidate |
| `BaseClass::EngineMessageFn` | `object.lto` | `0xd3870` | vtable slot 1; switch on MID 0..12 to vt+0xc.. | candidate |
| `CPlayerObj::PreCreate` (applies client data) | `object.lto` | `0xeeda0` / `0xef0c0` | vt+0xc; `0xef0c0` reads `0x15ba58..0x15bb64` into the player | candidate |
| `CPlayerObj::Update` | `object.lto` | `0xefbc0` | vt+0x14 (MID_UPDATE); `SetNextUpdate(0.001)`, weapon `vt+0x14` | candidate |
| `CPlayerObj::OnPlayerPosition(msg)` | `object.lto` | `0xf2990` | OnMessage case 0x10; byte, vector, 3 words, byte; physics vt+0x14, vt+0x40 | confirmed (run 2026-12-10) |
| `CPlayerObj::OnPlayerUpdate(msg)` | `object.lto` | `0xeef90` | Case 0x11 via `0xfeff0`; word flags, 2 floats, CompPosition, byte | confirmed (run 2026-12-10) |
| `CPlayerObj::OnMultiplayerInit(hClient, msg)` | `object.lto` | `0xf4be0` | Case 0x17; 2 strings, 2 floats, byte | confirmed (run 2026-12-10) |
| `CPlayerObj::OnPlayerFlags(msg)` | `object.lto` | `0xf2da0` | Case 0x22 | candidate |
| `CPlayerObj::OnUseAction(msg)` | `object.lto` | `0xf2e00` | Case 0x1f | candidate |
| `CPlayerObj::UpdateCommands` | `object.lto` | `0xef410` | Builds `+0x134` from `SDE+0x134(hClient, cmd)` or `+0x12c` | confirmed (run 2026-12-10) |
| `CPlayerObj::UpdateRespawn` | `object.lto` | `0xef960` | `test [+0x134],0x2800`; state 2 or 3; calls `0x102620`, `0xf2690`, `0xf15c0` | confirmed (run 2026-12-10) |
| `CPlayerObj::SetState(s)` | `object.lto` | `0xf0670` | Writes `+0x198`; sends MID 0x13 `"Sent MID_PLAYER_STATE_CHANGE..."` | candidate |
| `CPlayerObj::Respawn(startName)` | `object.lto` | `0xf12a0` | Via `0xf15c0` and OnMessage 0x17; `"Could not find any multi..."`; `+0x1cc = +0x1c8`, `SetState(1)` | candidate |
| `CPlayerObj::FindMultiStartPoint` | `object.lto` | `0xf1070` | Switch on `shell+0x1f8` | candidate |
| `CPlayerObj::OnDamage(DamageInfo *)` | `object.lto` | `0xf3bc0` | vtable `0x11efb0`+0x50; `+0x1cc -= *dmg`, `SetState(3)`, `+0x250 +=` | candidate |
| `ComputeFragDelta(killer, victim, ...)` | `object.lto` | `0xfc380` | Returns +1 / -penalty / ±3 | confirmed (run 2026-12-10) |
| `SendAddFrag(hClient, delta)` → MID 0x49 | `object.lto` | `0xfc270` | `push 0x49; push 0; call [+0xac]` | candidate |
| `SendDeathMsg` → MID 0x73 | `object.lto` | `0xf3f80` | `push 0x73`; 3 bytes | candidate |
| `CheckFragLimit` | `object.lto` | `0xfc430` | `shell+0x1d4` vs `+0x250` | candidate |
| `CPlayerObj::GiveItem(id, n, notify)` | `object.lto` | `0xf3440` | Health item 0x17 → `0xf43c0`; sends MID 0x62 | candidate |
| `CPlayerObj::UpdateAnimFlags` | `object.lto` | `0xf2840` | Packs pitch/yaw/weapon/Fire into user flags | candidate |
| `CPlayerObj::UpdateAnimation(force)` | `object.lto` | `0xef820` → `0xef850` | Called from `Update` at `0xefd68` after `0xef410`; alive (`+0x198 == 1`): `0xee1b0` picks indices, `0xee430` legs, `0xee470` torso; else random `DeathA..E` (`0xd6720(0x53,0x57)`) | candidate |
| `CPlayerObj::PickAnims(p, &legs, &torso)` | `object.lto` | `0xee1b0` | `+0x134 & 0x618` → run (`0xede30`) or, with `& 1` Slow, walk (`0xedc70`); else stand (`0xedff0`); crouch = `+0x2a4`; `& 0x800` → attack variant for torso | candidate |
| `PlayerAnimSet::SetLegs` | `object.lto` | `0xee430` → `0xee3a0` | Table `0x1643d0 + char*0x109c`; `SDE+0x280 SetModelLooping`, `SDE+0x270 SetModelAnimation(player+8, idx)` when the index changes | candidate |
| `PlayerAnimSet::SetTorso` | `object.lto` | `0xee470` | Table `0x164694 + char*0x109c`; sends MID 0x1e (`MID_PLAYER_TORSO_ANIM`, word idx \| 0x4000/0x6000/0x8000 flags) | candidate |
| `PlayerAnimSet::Load(hModel, type)` | `object.lto` | `0xead30` | Resolves 0xb1 names (`Stand`=0, `Run`=0xd, `Walk`=0x28, `Jump`=0x51/0x52, `Crouch`=0x58, `CrouchRun`=0x73, `CrouchWalk`=0x8e, ...) with `SDE+0x25c GetAnimIndex` | candidate |
| `CPlayerObj::ForcePosition` | `object.lto` | `0xf3130` | `++[+0x1b0]`, sends MID 0x14 | candidate |
| `CPlayerObj::CreateWeapons` | `object.lto` | `0xf48f0` | Fills `+0x5c..+0x8c` with 13 weapon objects | candidate |
| Weapon base vtable | `object.lto` | `0x11ab64` | Written by base ctor `0x5fbd0` | candidate |
| `Weapon::Deselect(id, bool)` | `object.lto` | `0x5fc50` | vt+4; `owner+0x58 = 0` | candidate |
| `Weapon::Select(bool)` | `object.lto` | `0x5fc90` | vt+8; `owner+0x58 = this` | candidate |
| `Weapon::Fire(FireInfo *)` (base) | `object.lto` | `0x5fcc0` | vt+0xc; reads FireInfo +0x0c/+0x1c/+0x28/+0x34/+0x41/+0x44 | candidate |
| `Weapon::StopAttack` | `object.lto` | `0x5fe30` | vt+0x10; `this+0x70 = 0` | candidate |
| `Weapon::Update(dt)` | `object.lto` | `0x5fe40` | vt+0x14; called from player Update | candidate |
| `g_MessageIdNames` (`char *[0x74]`) | `object.lto` | `0x142c24` | Indexed by id in OnMessage debug print | candidate |
| `g_ClientData` (0x110 bytes) | `object.lto` | `0x15ba58` | Written by `0xfe2a0`, read by `0xef0c0` | candidate |
| `g_PlayerList` | `object.lto` | `0x157724` | Iterated in `Update` and `MULTIPLAYER_INIT` | candidate |
| `CWeapon::Fire(FireInfo *)` server ammo/refire check | `object.lto` | `0x5fe50`, `0x60130` | Called from `0x5fcc0`; compare/consume data+0xc8 AmmoPerShot | candidate |
| `CPlayerObj::CreateWeapons` id map | `object.lto` | `0xf48f0` | Ctor data blocks `weapon+8` matched to `0xdd530` registrations (data+0xc4 BaseAmmoCount) | candidate |
| `g_pClientDE` | `cshell.dll` | `0x1c8dfc` | `[ecx]+0xb0` called with message ids before Write calls | candidate |
| `ClientDE` vt `+0xb0 StartMessage`, `+0xb4` send to server | `cshell.dll` | — | `push id; call [eax+0xb0]` … `push msg; call [edx+0xb4]` in `0x96f50`, `0x96fd0`, `0x840e0` | candidate |
| `CClientWeapon` base vtable | `cshell.dll` | `0xff02c` | 26 slots shared by 13 weapon vtables (`0x96fd0` at +0x4c in all) | candidate |
| `CClientWeapon::Deselect(newId, send)` → MID 0x2c | `cshell.dll` | `0x94fe0` / `0x96f50` | `push 0x2c; call [+0xb0]`; WriteByte arg | candidate |
| `CClientWeapon::Select(send)` → MID 0x2d | `cshell.dll` | `0x950e0` / `0x96f90` | `push 0x2d`; WriteByte `data+0` | candidate |
| `CClientWeapon::StartFire` | `cshell.dll` | `0x951d0` | vt+0x18; ammo check `0x96490` vs data+0xc8, frame stamp +0x7c | candidate |
| `CClientWeapon::Fire(b0, origin, rot)` | `cshell.dll` | `0x95310` | vt+0x1c; `push 0; call [eax+0x4c]` | candidate |
| `CClientWeapon::Update(dt, pos*, rot*)` | `cshell.dll` | `0x95b80` | vt+0x28; loop `push -1; call [eax+0x1c]` while `+0xe0` | candidate |
| `CClientWeapon::OnModelKey` | `cshell.dll` | `0x96a70` | `"attack"` (`0x110154`) → `inc [ebp+0xe0]` | candidate |
| `CClientWeapon::SendAttack` → MID 0x31 | `cshell.dll` | `0x96fd0` | `push 0x31`; byte, vector, vector, byte, opt. object/word, vt+0x50 | confirmed (run 2026-12-10) |
| `CClientWeapon::ComputeFireOrigin` | `cshell.dll` | `0x960c0` | `"hide_muzzle"`/`"#muzzle"` socket → `this+0xc4` | candidate |
| Draco / Twister `StopFire` → MID 0x32 | `cshell.dll` | `0x840e0` / `0x94460` | vt+0x38 overrides; `push 0x32`, no writes | candidate |
| Galaxion `Fire` / extra writer (aflags 0x20) | `cshell.dll` | `0x86d40` / `0x86da0` | `push 0x20`; two WriteVector | candidate |
| MagmaCannon `Fire` / extra writer (aflags 0x10) | `cshell.dll` | `0x894d0` / `0x895a0` | `push 0x10`; WriteWord seed `0x1c067c` | candidate |
| Thornblade `SendAttack` override (aflags 0x01) | `cshell.dll` | `0x93a50` | vtable `0xfef3c`+0x4c; `or al,1` if `[ecx+0x2fe0]` | candidate |

## Structures used by bots (confirmed by runs 2026-12-10)

| Name | Module | Offset | Evidence | Status |
|---|---|---|---|---|
| server manager: client list | `server.dll` | `+0x2f8` sentinel, `+0x2fc` first node; node `+4` next, `+8` client | `bot list`/`bot kick` walk it | confirmed (run 2026-12-10) |
| client record: data, length | `server.dll` | `+0x0c`, `+0x10` | Bot's client data reached `OnClientEnterWorld` | confirmed (run 2026-12-10) |
| client record: player HOBJECT, user data (game player), id | `server.dll` | `+0x2a4`, `+0x2a8`, `+0x2ac` (word) | Logged after enter; `+0x2a8` used to find players | confirmed (run 2026-12-10) |
| client record: state | `server.dll` | `+0x2b0`: 1 waiting, 2 putting in world, 3 in world | Bot state 1 → 3 | confirmed (run 2026-12-10) |
| client record: flags | `server.dll` | `+0x2b8`: `0x100` got hello, `2` local | Bot admitted only with both | confirmed (run 2026-12-10) |
| client record: connection | `server.dll` | `+0x2c0` (null for bots) | Bots run with null; no crash in any run | confirmed (run 2026-12-10) |
| message reader (`HMESSAGEREAD`) | `server.dll` | vtable: `+4` byte, `+8` word, `+0xc` dword, `+0x10` float, `+0x20` vector, `+0x28` compressed position; `+8` packet: `+0x3a` end, `+0x3c` position, `+0x58` buffer (strings, `0x1da4f`) | Our reader read by the game's handlers (0x17, 0x10, 0x11, 0x15, 0x2d, 0x31) | confirmed (run 2026-12-10) |
| `CPlayerObj` fields | `object.lto` | `+0x08` HOBJECT, `+0xfc` yaw, `+0x198` state (1 alive, 3 dying, 2 dead), `+0x1b0` move code, `+0x1cc` health (float), `+0x250` frags | Logged across deaths, respawns and frags | confirmed (run 2026-12-10) |
| ServerDE function pointers | `server.dll` | `+0x134` IsCommandOn(HCLIENT, cmd) → byte; `+0x1d0` GetObjectPos(HOBJECT, DVector *) | Wrapped / called by bots | confirmed (run 2026-12-10) |

## World files and BSP (server.dll)

From [world.md](world.md). The `.DAT` v127 layout is also confirmed by our reader (`src/nav/kpcworld.cpp`) on PM01..PM10.

| Name | Module | RVA | Evidence | Status |
|---|---|---|---|---|
| `CServerMgr::LoadWorld(stream)` | `server.dll` | `0x2a3d0` | String `CServerMgr::LoadWorld`; calls `0x6e61`, stores world at `this+0x19c`, registers `bsp+0x68` texture names | candidate |
| `LoadWorldFile(ctx)` | `server.dll` | `0x6e61` | Version check `0x7f`/`0x39`; `new(0xd0)`; reads main BSP, model count, models twice, bounds; "World load: %d ticks" | candidate |
| `ReadWorldBsp(ctx, world, main, out, ...)` | `server.dll` | `0x7251` | `new(0x168)`; read sequence above; v127 extra u16 at `0x7aef` | candidate |
| `PolyCollide(poly)` | `server.dll` | `0x247b` | `test [surf+0x4c],1`; loops `poly+0x44` vertices from `poly+0x48` | candidate |
| physics move against the world (PBlocks) | `server.dll` | `0x341e` | "World %s doesn't have PBlocks!"; grid `bsp+0x150..0x164` | candidate |
| `ServerDE::GetNextPoly(HPOLY *)` | `server.dll` | `0x270f3` | String; walks `world+8`/`+0xa4` | candidate |
| `CommonLT::GetPolyTextureFlags` | `server.dll` | body `0x24535`..`0x24593` (entry not pinned) | `0x24596(hpoly)` -> `[+0x14]` -> `u16 [surf+0x50]` | candidate |
| `SPhysicsLT::SetClipFlags` / `SetClipToFlags` | `server.dll` | `0x24296` / `0x24306` | write `u16 obj+0xa8` / `obj+0xaa` | candidate |
| world file version | `server.dll` | `0x4d9c0` | Written by `LoadWorldFile` first read; tested `== 0x7f` | candidate |
| world | `server.dll` | `mgr+0x19c` | `GetNextPoly`, `LoadWorld` | candidate |
| BSP, polygon, surface, node offsets | `server.dll` | see Runtime layout | `ReadWorldBsp` stores, `PolyCollide`, `GetPolyTextureFlags` | candidate |
| object ClipToFlags | `server.dll` | `obj+0xaa` (u16), default `0x4003` | `0x1d60d`, `0x18881` | candidate |

## Player movement (cshell.dll, object.lto)

From [movement.md](movement.md).

| Name | Module | RVA | Evidence | Status |
|---|---|---|---|---|
| `g_vPlayerDimsMin` (-20,-46,-20) | object.lto | `0x168660` | init `0xee750` |
| `g_vPlayerDimsStand` (20,46,20) | object.lto | `0x168650` | init `0xee780` |
| `g_vPlayerDimsCrouch` (20,14,20) | object.lto | `0x168640` | init `0xee7b0` |
| `CPlayerObj::GetHeadOffset(DVector *)` | object.lto | `0xf5440` | max.y − 12 / − 6 by +0x2a4 |
| speed globals Avatar jump/run/walk, swim, accel, mult, jmult, Elder jump/run/walk | object.lto | `0x1488f8`, `0x1488fc`, `0x148900`, `0x148904`, `0x148908`, `0x14890c`, `0x148910`, `0x148918`, `0x14891c`, `0x148920` | read by `0xee960`, `0xf22e0`; written by `0xf58c0` |
| `LoadPlayerSpeeds()` | object.lto | `0xf58c0` | `[Player]` keys of EXTERNAL_DATA |
| `CPlayerObj::UpdateSpeeds(items)` | object.lto | `0xf22e0` | picks Elder/Avatar, sets +0x130 \|= 0x10 |
| `CPlayerObj::WriteSpeeds(msg)` | object.lto | `0xf0030` | 7 floats +0xa0..+0xb8 + friction |
| `CPlayerObj::SendPhysicsUpdate()` | object.lto | `0xf0410` | `MID_PHYSICS_UPDATE` 0x26, word flags = +0x130 |
| `g_pPhysicsLT` (client) | cshell.dll | `0x1c8de4` | GetVelocity/SetVelocity/MoveObject calls in the move code |
| `g_vDims{Min,Stand,Crouch}` (client) | cshell.dll | `0x1c5d88`, `0x1c5d78`, `0x1c5d68` | inits `0xba5d0`, `0xba600`, `0xba630` |
| `CMoveMgr::Update` | cshell.dll | `0xbcf40` | frame order above |
| `CMoveMgr::UpdateControlFlags` | cshell.dll | `0xbaa80` | command → MM+0x44 bits |
| `CMoveMgr::UpdateCrouch` | cshell.dll | `0xbe590` | |
| `CMoveMgr::UpdateMotion` | cshell.dll | `0xbc560` | Get/SetVelocity around the step |
| `CMoveMgr::GetWishVelocity` | cshell.dll | `0xbafd0` | wish dir, MM+0x88 |
| `CMoveMgr::ApplyFriction(vel, 0.5)` | cshell.dll | `0xbbb00` | |
| `CMoveMgr::Accelerate(dir, wish, vel, a)` | cshell.dll | `0xbbbd0` | |
| `CMoveMgr::MoveNormal` / `MoveLiquid` / `MoveLadder` | cshell.dll | `0xbc3c0` / `0xbc2c0` / `0xbc230` | |
| `CMoveMgr::UpdateStop` | cshell.dll | `0xbcde0` | |
| `CMoveMgr::MoveLocalSolidObject` | cshell.dll | `0xbca10` | `PHY+0x5c`, `PHY+0x40` |
| `CMoveMgr::UpdateOnGround` | cshell.dll | `0xbad10` | `PHY+0x44`, normal.y ≥ 0.76 |
| `CMoveMgr::SendPosition` | cshell.dll | `0xbcb80` | `MID_PLAYER_POSITION` writer |
| `GetObjectFlagBits(hObj)` | cshell.dll | `0xdab60` | 0x2000→1, 0x200000→2, client flag 1→4 |
| `CMoveMgr::OnPhysicsUpdate(msg)` | cshell.dll | `0xbd870` | reads flags 1/4/8/0x10/0x40/0x80 |
| `g_fViewYaw`, `g_fViewPitch` (radians; pitch + = down) | cshell.dll | `0x1d8a04`, `0x1d8a08` | `0xe4d50` copies both; clamp ±1.5508 at `0xe4ce2`/`0xe4d03` | candidate |
| `UpdateViewAngles()` | cshell.dll | `0xe4840` | mouse/joystick `AxisYaw`/`AxisPitch`, LookUp bit 0x4000 → pitch −, LookDown 0x8000 → + | candidate |
| `SendPlayerUpdate()` → MID 0x11 | cshell.dll | `0xc8650` | `push 0x11` at `0xc8729`; word flags, float pitch, float yaw, CompPos, byte | candidate |
| `PackPitch(pitch, uflags*)` / `PackYaw(yaw, uflags*)` | object.lto | `0xf2770` / `0xf27b0` | pitch·80.85 → byte 0; (yaw+π) mod 2π ·40.58 → byte 1 | candidate |
| `CMoveMgr::CreateObject(model, skin)` | cshell.dll | `0xbd230` | OT_MODEL, flags `0xe208a` (\|4 in MP) |
| `CMoveMgr::UpdateContainers` | cshell.dll | `0xbb950` | |
| `CMoveMgr::GetContainerDepth(hContainer)` → 0–5 | cshell.dll | `0xbb840` | feet point `CDE+0x368`; top = pos.y + `PHY+0x28` max.y; step 18.4 | candidate |
| `CMoveMgr::ApplyContainerPhysics` (currents) / `ApplyLiquid(entry, vel)` | cshell.dll | `0xbba20` / `0xbb440` | drag, container gravity, gravity flag off | candidate |
| `CMoveMgr::CheckWaterJump` / `WaterJump` | cshell.dll | `0xbbdf0` / `0xbc190` | traces 64 at origin and +48; v = 240 flat, y 423.75 | candidate |
| `CMoveMgr::ReadContainers(msg)` / `ReadContainer` | cshell.dll | `0xbd660` / `0xbd570` | entry +0x1c code, +0x28 id, +0x10 current, +0xd grav, +0xc visc, +0x20 hidden, +0xe level, +0x24 hObj | candidate |
| liquid tables depth/grav/visc/speed cap | cshell.dll | `0x118ab0` / `0x118ac8` / `0x118ae8` / `0x118b04` | read by `0xbb440` | candidate |
| `IsCameraInLiquid(shell)` | cshell.dll | `0xcde20` | `shell+0x13c8` +0x180, set by `0xb9cc0` | candidate |
| `CPlayerObj::WriteContainers(msg)` / `WriteContainer` | object.lto | `0xf0230` / `0xf0100` | ≤ 32 entries, volume +0x54/+0x78/+0x74/+0x70/+0x85 | candidate |
| `CVolume` ctor / PreCreate / AffectPhysics / Damage / Update | object.lto | `0x34130` / `0x343d0` / `0x34f40` (vt+0x34) / `0x34cf0` (vt+0x70) / `0x34a60` | ClassDef `0x12de20`, vtable `0x119520`; +0x54 id, +0x58 tick, +0x64 damage, +0x68/+0x6c spread, +0x70 visc idx, +0x74 grav idx, +0x78 current, +0x85 hidden | candidate |
| `CWater` ctor / PreCreate | object.lto | `0x367d0` / `0x36870` | ClassDef `0x12dfa8`, vtable `0x1195bc`, code 1; other liquids in [movement.md](movement.md) | candidate |
| `RandomSpread(base, lo, hi)` | object.lto | `0xd6aa0` | volume damage amount | candidate |
| PhysicsLT (KPC) slots | both | vt+0x10 GetVelocity, +0x14 SetVelocity, +0x2c SetObjectDims(h,min,max,flags), +0x40 MoveObject(h,pos,teleport), +0x44 GetStandingOn, +0x4c GetGlobalForce, +0x50 SetGlobalForce, +0x5c UpdateMovement | call sites above |

## Weapons and inventory (object.lto)

From [weapons.md](weapons.md); all candidate.

| Name | RVA | Prototype / note |
|---|---|---|
| `LoadWeaponData` | `0xdd530` | reads `[Weapon] Min/MaxDamage, MeleeRange, AmmoPerShot, BaseAmmoCount` into the blocks |
| `IniGetFloat` | `0xdafd0` | `__thiscall(ini 0x15bce0, section, key, float* out)`, writes only if found |
| `CWeapon::Fire` (base) | `0x5fcc0` | refire + ammo check, aim at target (aflags 0x80) |
| `CWeapon::IsOutOfAmmo` | `0x5fe50` | returns 1 when ammo < AmmoPerShot |
| `CWeapon::UseAmmo(n)` | `0x60130` | inventory `vt+4(ammoType, n)` |
| `CWeapon::GetAmmo` | `0x60170` | `Count(data+4)` |
| `CWeapon::FireProjectile(player, info, flag)` | `0x5fe90` | switch on id: 9 `0x625c0`, 10 `0x60e90`, 12 `0x57020`, 14 `0x5cf40` |
| `Galaxion::FireVortex(player, info, flag)` | `0x57020` | creates the vortex, aim trace (flags 7, filter `0x102730` skips shooter, pierces non-world objects), base = world hit point, axis = normal, length ≤ `MaxVacuumDist`; candidate |
| `galaxionProjectile_t` | ClassDef `0x131c00`, create `0x56ec0`, ctor `0x56f10`, vtable `0x11a9b4`, `Update` `0x57c80`, gather `0x57840` | +0x54 base, +0x60 normal, +0x6c length, +0x94/+0xa8/+0xbc timers, +0xd0 weapon, +0xd4 shooter HOBJECT, +0xd8 count, +0xdc 100 × 0x1c entries (hobj, class idx, vel, w), +0xbcc last time; candidate |
| Galaxion settings | `0x131b48` VacuumTime 2.0, `0x131b4c` VacuumRadius 400, `0x131b50` MaxVacuumDist 1000, `0x131b54` StartDelayTime 1.0 (defaults; `0x56d00` reads `[Galaxion]`) | candidate |
| `Stargaze::FireStar(player, info)` | `0x5cf40` | creates `stargazeProjectile_t` (`0x5cda0`), copies FireInfo 0x40 bytes to +0x54, +0x94 = 10 s, +0xac = shooter HOBJECT, select pass `0x5d080(this, 0)`, +0x1f8 = 1.0 s, update 0.05 s; candidate |
| `stargazeProjectile_t` | ClassDef `0x132cb0` (size 0x210), ctor `0x5cdf0`, vtable `0x11aab4`, `Update` slot 5 `0x5d970`, select `0x5d080(this, final)`, save `0x5de30` | +0x54 origin, +0x60 rotation, +0x70 forward, +0x94 life timer, +0xa8 weapon, +0xac shooter, +0xb0 marked count, +0xb4 slot count, +0xb8 20 × 0x10 slots {hobj, dist (99999), byte skipDeadCheck, byte keep, factor 1.0} (ctor `0x5ce80`), +0x1f8 delay timer, +0x20c last time; candidate |
| Stargaze settings | `0x132ca8` DamageDist (default 1000; DM file 2000), `0x132cac` MaxToDamaged (default 5, ≤ 20; not in the file); read by weapon ctor `0x5cbd0`; cone half-angle π/4 const `0x11ab28` | candidate |
| `MID_UFLAG2_WP_TRIGGER` 0x6e (client → server) | `0xfea86` | `ReadFromMessageObject` (`CSBase vt+0x64`; payload = one 16-bit object id, [Object handles in messages](#object-handles-in-messages)), clears user flags2 `0x4000000` of that object; no sender check; only clearer of the bit in object.lto (`and 0xfbffffff` only here and on `player+0x260`); confirmed 2026-12-11: bots-only 1v1, Stargaze 0/14 shots did damage without it, 8/18 and 18/41 (nearly all kills) with the bot sending it, object as our reader's raw HOBJECT |
| Stargaze client star → sends 0x6e | `cshell.dll` `0x91da0` / `0x92c90` | per-target effect: flight object +0x44 (`0x92210` states 0..2), when done builds the blast object `0x92c90(pos, target)` whose ctor sends `StartMessage(0x6e)`, `WriteObject(target)` (`0x92fda`..`0x92fff`); candidate |
| Vortex class table | `0x131b58` | 14 × {class name, damage factor, pull factor}; CPlayerObj 1/1; candidate |
| Trace filters | `0x102730` `hObj && hObj != userData`; `0x102770` (PhysicsLT `+0x48` test, then `SDE+0x2d8`) | candidate |
| `Timer` helpers | `0xdd2a0` Start(t), `0xdd350` Tick(dt) → progress 0..1, `0xdd3e0` Tick → done, `0xdd420` Tick → still running | candidate |
| `CWeapon::SendSelect` | `0x60190` | server → client `0x2c` |
| Weapon vtables | Fists `0x11a984`, Claws `0x11a8c0`, Punisher `0x11aa4c`, Thorn `0x11ab30`, Twister `0x11ab48`, Scourge `0x11aa64`, Magma `0x11aa30`, Zero `0x11ac04`, Windblade `0x11ab7c`, Draco `0x11a8e0`, Galaxion `0x11a99c`, Lance `0x11aa7c`, Stargaze `0x11aa9c` | slots `+4` Deselect, `+8` Select, `+0xc` Fire, `+0x10` StopAttack, `+0x14` Update |
| `CInventory::Find(id)` | `0xdd170` | node or 0 |
| `CInventory::Count(id)` | `0xdd190` | node+8 or 0 |
| Inventory list (confirmed, run 2026-12-10) | `player+0x54` → `+4` head; node `+4` id, `+8` count, `+0xc` next | bots log `2:1 5:1` (Fists, Thornblade) at spawn |
| `CInventory::Add`, `Remove` | `0x102500`, `0x102580` | vtable `0x11efa8` slots 0, 1 |
| `CPlayerObj::GiveItem(id, n, notify)` | `0xf3440` | pickup rules above |
| `CPlayerObj::HasArtifact(id)` | `0xf25f0` | ids 0x27..0x2c → `+0x260` bits 26..31 |
| `RegisterCharacterWeapons` | `0xffda0` | by character global `0x15b4ec`, all when multiplayer |
| `ApplyDeathmatchWeaponData` | `0xff8b0` | SpiritLance `DeathmatchAmmoPerShot`, respawn times |
| Item table | `0x141e40` | 0x20 per id: name, model, skin, sound |
| Free-ammo flag | `0x156784` | byte; bypasses ammo checks |
| OnMessage `0x2c`/`0x2d`/`0x32`/`0x31` cases | `0xfe526`/`0xfe582`/`0xfe5d6`/`0xfe60e` | jump table `0xfef0c`, index `0xfef80` |
| `CDraco::Fire` / `StopAttack` / `Update` | `0x55120` / `0x55160` / `0x55180` | Fire ignores FireInfo after base checks |
| `CreateDracoBeam(player)` | `0x553d0` | class `dracoFlameFx_t` (`0x131670`), beam +0x58 player, +0x5c weapon, +0x60 source |
| `CDracoBeam` vtable / update / build / damage | `0x11a8fc` / `0x555a0` / `0x55710` / `0x55a90` | source `weapon+0x78` vt+0 `0x55240` returns player +0x104, +0x110 |
| `CTwister::Fire` / `Update` / `DamageCone(dt)` | `0x5f1b0` / `0x5f200` / `0x5f2a0` | sphere at player +0x104, radius `0x1333e8` (DamageRange), max `0x1333ec` (MaxDamageList), loader `0x5f070` |
| `GetForward(rot*, out*)` | `0x53850` | `SDE+0xd0(rot, up, right, out)` |
| `RotationVectors(rot; fwd, up, right)` | `0x53820` | `__thiscall`, reorders to `SDE+0xd0(rot, a2, a3, a1)` |

## Pickup items (object.lto)

From [items.md](items.md); all candidate.

| Name | Module | RVA | Evidence |
|---|---|---|---|
| item record table | object.lto | `0x141e38` | 0x20-byte records, names "Health", "Gauntlets", ids 0..0x2e |
| `pickupItem_t` ClassDef / vtable | object.lto | `0x13e5d8` / `0x11df8c` | name ptr, size 0xe8; ctor `0xcb740` |
| `pickupItem_t::PreCreate` | object.lto | `0xcb850` | `MiscFlags`, `Respawn Time` props |
| `pickupItem_t::InitialUpdate` | object.lto | `0xcba40` | reads `0x13e5c0..d0` by id |
| `pickupItem_t::Update` | object.lto | `0xcbf10` | respawn countdown `+0x7c` |
| `pickupItem_t::TouchNotify` | object.lto | `0xcc120` | vt+0x1c, base dispatch case 3 `0xd39f0` |
| `pickupItem_t::Give(player)` | object.lto | `0xcc180` | instant table `0x13e818` / vt+0x70 |
| `pickupItem_t::Hide(final)` / `Show` | object.lto | `0xcc570` / `0xcc080` | flag masks `0xfffefffe` / `0x10001` |
| pickup registry | object.lto | `0x15b090` | `0xcb630` max 1000, add `0xcb660` |
| global respawn floats | object.lto | `0x13e5c0`..`0x13e5d0` | Weapon, Ammo, Armor, Items, Artifacts; set by `0xff8b0` |
| `MiscFlags` filter | object.lto | `0xf9000` | bits 8/0x10 SP/MP, 1/2/4 skill |
| skill | object.lto | `0x15b678` | console `"Skill = %i"` `0xfb710` |
| `CPlayerObj::GiveHealth(n)` | object.lto | `0xf43c0` | `+0x1cc` vs `+0x1c8` |
| `CPlayerObj::SetArmor(id)` / `HasArmor(id)` | object.lto | `0xf2510` / `0xf25f0` | bits 26..31 of `+0x260` |
| `CPlayerObj::IsDead` | object.lto | `0xf5d30` | vt+0x60; state 2/3 |
| `grapple_t` ClassDef | object.lto | `0x141bf8` | size 0x80; `InitialUpdate` `0xdc020` user flags2 `0x90000000` |
| client Scourge grapple trace | cshell.dll | `0x8d2e0` | `MaxGrappleDist`, test `0x10000000`, `(pos)` `ret 0xc`; target = hit point → `+0x470`, state `+0x464 = 1` |
| Scourge grapple state update | cshell.dll | `0x8c5c0` | from `0x8c290` when `+0x464 != 0`; states 1 engage, 2 pull, 3 hang; release test `0x8c6bf` |
| Scourge `StartFire` / slot 0x10 | cshell.dll | `0x8bc80` / `0x8bbf0` | vt+0x18: while grappling sets `+0x78`; vt+0x10: refuses switch in states 1/2, stops in 3 |
| grapple engage / stop | cshell.dll | `0x8d660(x,y,z)` / `0x8d6b0` | `0xbe630`+`0xbe6f0(800)`+send 0x6c / `0xbe650`+send 0x6d |
| send 0x6c / 0x6d | cshell.dll | `0x8d5e0` / `0x8d620` | byte `[0x1c8734]` (local client id) |
| `MaxGrappleDist` | cshell.dll | `0x111d24` | float, default 512, `[Scourge]` key loaded in ctor `0x8baa0` |
| MM grapple: set target / clear / speed | cshell.dll | `0xbe630` / `0xbe650` / `0xbe6f0` | `MM+0x10` on, `+0x14..+0x1c` target; `+0x20 = s`, `+0x24 = 2s` |
| MM grapple: speed off band / near target | cshell.dll | `0xbe670` / `0xbe720(d, snap)` | \|v\| ∉ [0.7, 1.3]·`MM+0x20`; distance ≤ d (snap: `CDE+0x26c` SetObjectPos) |
| MM velocity update (grapple pull) | cshell.dll | `0xbc560` | gravity `0x20000` off, v = dir·`MM+0x20`, 0 within 75, +300/s to `MM+0x24` |
| OnMessage 0x6c / 0x6d | object.lto | `0xfe90b` / `0xfe995` | broadcast SFX bytes 0x40, 0x0d/0x0e, client id; payload unread |

## Game settings and teams (object.lto, Dedicated.exe)

From [teams.md](teams.md); all candidate.

| Module | RVA | Name | Evidence |
|---|---|---|---|
| Dedicated.exe | `0x417248` | game-info block (0x1914 bytes) | stores after each `0x3f40("<var>")` in `0x3740` |
| Dedicated.exe | `0x34e0` | build `start*` flag word → `0x417284` | `or` per string |
| object.lto | `0xfdd10` | shell game-info init/copy → `shell+0x1d0` | `SDE+4`, `rep movsd 0x645`, `"gametype_name %s"` |
| object.lto | `0x13fed4` | `char *[5]` game-type names | pointers to SinglePlayer..DeathTag |
| object.lto | `0x13fee8` | `char *[]` team names | Earth, Wind, Fire, Water |
| object.lto | `0xf9eb0` / `0xf9f00` / `0xfa040` / `0xfa430` | console `Teamplay` / `GameType` / `FriendlyKillPenalty` / `PlayerTeam` | format strings `0x14a85c`, `0x14a880`, `0x14a964`, `0x14ab00` |
| object.lto | `0xfc380` | `int __stdcall KillValue(killer, victim, bool*, bool*)` (thiscall on `0x16da78`, `ret 0x10`) | listing above |
| object.lto | `0xfc2e0` | `int __stdcall ConquerValue(killer, victim)` (`ret 8`) | max/min over `g_PlayerList` `+0x250` |
| object.lto | `0xfc430` | `FragLimitCheck(killer)` thiscall on `0x16da78` | `shell+0x1f0 == 0`, `+0x1d4` |
| object.lto | `0xfc470` | `TeamFragLimitCheck()` thiscall on `0x16da78` | 8 team sums |
| object.lto | `0xfc520` | `CheckGameEnd()` thiscall on `0x16da78` | called from `Update` `0xffbb8` |
| object.lto | `0x16da78` | game-end state | fields above |
| object.lto | `0xf08a0`, `0xf0a20` | PlayerStart collectors (`== gametype`, `!= arg`) | `SDE+0xa8("PlayerStart")`, `+0x1d4` compare |
| object.lto | `0x14a2a0` | `PlayerStart` ClassDef (props `0x1686d4`, 4 props) | name `0x1489d0` |
| object.lto | `CPlayerObj+0x24c` | team (dword) | uses above |
| object.lto | `CPlayerObj+0x254` | single-player score (`AddToScore`, `MID_HUD_SCORE` 0x60 in `0xf54b0`) | not used in DM |
