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

## Players and weapons (object.lto, cshell.dll)

From [players.md](players.md).

| Name | Module | RVA | Evidence | Status |
|---|---|---|---|---|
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
