# Dedicated server and launch paths

Addresses: [symbols.md](symbols.md) (module `Dedicated.exe`, image base `0x400000`).

## Dedicated.exe

- `main` (`0x1ca0`) prints the banner, loads `server.dll` and calls `CreateServer`, registers its console commands (`0x17f0`), parses the command line (`0x1a30`), prints "Host name", "Message of the day" and "Ready.", then loops: poll console input (`_kbhit`/`_getch`, `0x26c0`), and every 8 ms (`timeGetTime`) update the server (`0x3dd0`).
- **Command line** (`0x1a30`): only `-exec <file>` and `+gamespy_port <n>`. For any other argument it formats `"+%s"` for each name in its variable table (`0x410448`..`0x410550`) into a stack buffer and never compares or uses it, so `+fraglimit 3`, `+hostname x` and the rest are dropped (confirmed 2026-12-11: `+fraglimit 3` never ended a level, 32 frags in 60 s; the host name stayed the default). The same values work from an `-exec` file or typed at the console before `start` (`fraglimit 3` ended PM01 at 3 frags and the server moved on through the map list). Switches `-nogamespy`, `-logfile` and `-debuginfo` are read earlier (`0x1930`). Functions such as `start` are **not** accepted on the command line, and not in an `-exec` file either: the file goes to the engine console, which knows variables only.
- **Console commands** are a linked list at `0x413f00` of records `{handler, next, name[32], ...}` (300 bytes, `new`ed by `0x1720`). `AddCommand` (`0x1690`, thiscall on the list) adds one; a handler is `void cdecl(Args *, 0, 0)` with `Args = {int argc; char *argv[32]; ...}`, `argv[0]` the command name. Built-ins: `start`, `stop`/`end`, `quit`, `exec`, `kick`, `kick_id`, `list_ids`, `nextlevel`, `say`, `msg`.
- `ExecLine` (`0x1b60`, cdecl `(const char *line)`) tokenises a line, runs a matching command, else passes it to the engine console (`0x3df0`).
- `Print` (`0x2c50`, cdecl `(console 0x416944, fmt, ...)`) writes to the console through the CRT, which ends in `WriteFile` on stdout.
- **Host** (`0x3740`, from `start`): runs `"debuglevel 0"` on the engine console (string at `0x410d3c`), reads the game variables, then calls the server's host function (server interface vtable `+0x68`, `server.dll` `0x23534` → net manager `+0x30`). On failure it prints "Failed to host game."

## Binding (both hosts)

The engine's TCP driver (`server.dll` `0x2dd0e` `TCPDriver::HostSession`; the same code is built into `client.exe`) binds UDP to `inet_addr(BindIP)` (`0x2d45d`), or `INADDR_ANY` when the `BindIP` console variable is unset. Its default is an empty string, and on current Windows `inet_addr("")` is `INADDR_NONE`: the bind goes to `255.255.255.255:42972`, fails with WSAEADDRNOTAVAIL, and hosting fails with `LT_CANTBINDTOPORT`. Setting `"BindIP" "0.0.0.0"` fixes it; kpcbot does the same in its `bind` import hook ([loader contract](../contracts/loader_contracts.md)). The message appears only at engine debug level 2 or higher.

## client.exe

- `psycho.exe` (the launcher) starts it with `CreateProcessA` and this command line (1.13 + Win10 patch, recorded 2026-12-10): `.\CLIENT.EXE -windowtitle "The Nightmare Child" -exedir "." -rez ".\psycho.rez" -rez "." -rez ".\KPCPatch.rez"`, working directory the game folder. Launcher settings live in `HKCU\Software\Third Law Interactive\Psycho Circus Launcher\1.0` (`UseCommandLine`, `CommandLine` append extra arguments).
- `client.exe` contains its own server (no `server.dll`): it loads `object.lto` itself through its `GetProcAddress` import, with the same `Get%sFunctions` scheme.
- `+runworld <world>` (read by `cshell.dll` at start-up, `0xc7ac9`) starts the world on the built-in server straight away, as single player (see below). A non-empty `+host` only makes the start-up return without starting anything; `+connect <addr>` joins (`0xc71d0`).
- The game rewrites `autoexec.cfg` in its folder on exit, keeping `+` variables given on the command line.
- Frame limiter `0x13570(frame ticks)`: if console variable `MaxFPS` (float `0xab640`, table entry `0xa20b8`) is not 0, it is clamped to 10..200 and the frame is padded to 1/`MaxFPS` by 1 ms waits (`0x28660(1)`, not traced further; at most 500) until the wait exceeds what is left; it stops only once it overshoots. Observed 2026-12-12 (1.13 + Win10 patch, windowed, 60 Hz display, `KPCBOT_FRAMES`): `MaxFPS 60` gives 57 fps (frames 17-19 ms), 62 gives 60.0 fps, 64 about 60.5, 0 about 900 fps. Each frame's `Update` in `cshell.dll` took about 1 ms (drawing and flip included); vsync was not in effect.

## Hosting from client.exe (candidate, static analysis 2026-12-11)

No command-line or console route starts a multiplayer host; only the Host Game screen does. All RVAs `cshell.dll` (base `0x20000000`) unless marked.

| What | Where | Evidence |
|---|---|---|
| `+runworld` = single player | `0xc7ac9` → `0xccde0`, `0xcd030` | `0xcd030` zeroes a StartGameRequest, sets `m_Type = 4` (STARTGAME_NORMAL, `0xcd18d`), game-info pointer/len stay 0 → `ClientDE+4 StartGame` (`0xcd28c`); object.lto keeps its defaults, gametype 0 |
| `+host` | `0xc7a75`..`0xc7ab2` | read after `connect`; if non-empty, jump to `0xc7c51` (return 0): no world, no menu. No other `host` reader in cshell |
| `-host`, `-world` (client.exe) | client.exe `0x6a90`, `0x6aad` | parsed into app `0x1d49ee0`+0x74/+0x7c; +0x74 never read, the `+0x7c` getter (`0x28810`) has no caller: dead |
| cshell console commands | registrar `0xc50f0` | `ClientDE` console `+0x40` list: no host/map/start command. `GameType n` (`0xc4360`, n < 5) only stores setting group 8 idx 5 |
| Host Game: start | `0x15560` (screen method) | `m_Type = 0` STARTGAME_HOST (`0x156b9`); world = first map-list entry, else selected world-list entry; NetHost from `0x1c5db4` (0x104c bytes); game info `0x1c6e00` (0x1914); client data `0x1c8738` (0x110); `call [g_pClientDE+4]` (`0x157a1`) |
| Host Game: fill game info | `0xbf990` (this `0x1c5db0`) | copies the cached settings (below) into game info +0x00..+0x3c, layout as in [teams.md](teams.md) |
| Host Game: save menu | `0x15490` | gametype = game-type list selection + 1 (so ≥ 1), `NetServiceName` from a resource string |
| Host Game: key handler | `0x15100` | item `0xf` + Enter (0x0d) or click (1) → `0x15490`, `0x15560`; item 0x10 = back; Up/Down (0x26/0x28) move and wrap |
| World list | `0x15940` | `GetFileList("worlds/deathmatch")` (`ClientDE+0x54`), `.DAT` files as `"worlds/deathmatch/<name>"`; preselects the entry equal (`_stricmp`) to `c_StartMap` |

Settings behind the screen: table `0x11f428` (0x58-byte entries: name, default, id, type), loaded by `0xdc060` → `0xdbb00`, which reads the console variable of the same name (`+0x34` GetConsoleVar, `+0x38` float) into the cached value. So `+c_Var value` on the command line presets the screen. Values read at host time (settings object `[0x1d30e4]`):

| Offset | Variable | Goes to |
|---|---|---|
| +0x1480 | `c_AutoRespawn` | info +0x1c |
| +0x14d4 | `c_TimeLimit` | info +0x08 |
| +0x1528 | `c_FragLimit` | info +0x04 (< 0 → 0) |
| +0x157c | `c_Teamplay` | info +0x20 (0..3) |
| +0x15d0 | `c_H2H` | info +0x34 |
| +0x1624 | `c_GameType` | info +0x00 (overwritten by the screen, `0x15490`) |
| +0x1678 / +0x16cc | `c_RespawnMode` / `c_RespawnType` | info +0x24 / +0x28 |
| +0x1720 / +0x1774 | `c_SuicidePenalty` / `c_FriendlyKillPenalty` | info +0x0c / +0x10 |
| +0x17c8 | `c_AllowFOVChange` | info +0x14 (byte) |
| +0x181c / +0x1870 | `c_CharacterSelection` / `c_CharacterChange` | info +0x2c / +0x30 |
| +0x18c8 | `c_ServerName` (string) | session name |
| +0x1918 | `c_MaxPlayers` | info +0x18, NetHost +0x08 |
| +0x19c0 | `c_NetPort` | NetHost +0x00 |
| +0x1a14 | `c_KeepItems` | info +0x38 |
| +0x1a6c | `c_StartMap` (string) | world-list preselection |
| +0x1b10 / +0x1b64 | `c_StartWithGauntlets` / `c_StartWithBelt` | info +0x3c bits 1 / 2 |

KPC StartGameRequest (from `0x15560`, `0x19140`, `0xcd030`): +0x000 type, +0x004 world[100], +0x068 TCP address, +0x0cc record, +0x130 playback, +0x194 NetSession*, +0x198 NetHost (0x104c), +0x11e4 flags, +0x11e8 game info*, +0x11ec length, +0x11f0 client data*, +0x11f4 length; size 0x11f8.

### Scripted host without the screen (candidate, static analysis 2026-12-11)

Globals and hooks (cshell.dll):

| What | Where | Evidence |
|---|---|---|
| `CreateClientShell(ClientDE*)` / `DeleteClientShell` | `0xc5b40` / `0xc5e00` | export `GetClientShellFunctions` `0xc5f30` stores both; create sets `g_pClientDE` `[0x1c8dfc]` = arg (`0xc5b59`), `[0x1c8de4]` = `ClientDE+0x414`, `[0x1c8de0]` = `ClientDE+0x410`, then `new(0x17d0)` + ctor `0xc5f70` |
| `g_pClientShell` | `0x1c8de8` | only write `0xc65b8` (`mov [0x1c8de8], esi` in ctor `0xc5f70`) |
| `CClientShell` vtable | `0xff720` (base `0xff77c`) | 23 slots, Blood 2 `CClientShellDE` order; `+0x34 Update` = `0xc8bc0`, `+0x44 OnEngineInitialized` = `0xc74c0`, `+0x20 OnEnterWorld` = `0xc7d20`, `+0x14 OnMessage` = `0xcad30` |
| engine callback table in the shell | shell `+0x04..+0x58` | ctor writes thunks `fn(shell, …)` → vtable; `shell+0x44` = `0xc6950` (`jmp [vt+0x34]`, Update) |
| game state | shell `+0x1398` | 2 menu (`0xc748e`, `0xc6f51`), 1 playing (`0xc6f72`, `0xcb2a3`), 4 single-player load (`0xcd305`), 5 loading; Update `0xc8bc0` returns at once only when 0 |
| enter / leave loading state | `0xcdc80(bool)` / `0xcdcf0(state)` | thiscall `g_pClientShell`, `ret 4`; enter sets 5 unless already 5, leave restores only from 5 |
| state 5 → 1 | `0xcb290`..`0xcb2e2` (OnMessage) | `state == 5` → 1, then `0xad3c0` and `0xc6f30(0,0,0)` (menu off, menu manager `0x2ad20`) |
| OnEnterWorld with state ≠ 5 | `0xc7d79`..`0xc7d94` | same `0xad3c0` + `0xc6f30(0,0,0)`: a host started from state 2 also leaves the menu |
| menu manager | `[shell+0x1380]` | `new(0x105c)` ctor `0x2a3e0` in OnEngineInitialized (`0xc7718`); `+0xfd0` mode, `+0x1004` main menu (`new(0xc61c)`, ctor `0x210f0`, built in `0x2abf0`) |
| Host Game screen | main menu `+0x640` → `+0x1798` → `+0x434` (= main menu `+0x220c`) | ctors `0x11c30`, `0xd680`, `0x13d80` (vtable `0xfd568`); `[0x12816c]` = screen, set by its build (vt+8 `0x13f30`) |
| screen build `0x13f30` | vt+8 | `NetMgr::Init`, list controls (`+0x68` game types, `+0x84` world list, `+0x88` map list), world list `0x15940` (call `0x148cb`, fills `+0xac` list / `+0xb0` count, next at `+0x80`) |
| `NetMgr` | `0x1c5db0` | +0 service list head, +4 NetHost (`0x1c5db4`), +0x1050 game info (`0x1c6e00`) |
| `NetMgr::Init` | `0xbf6d0` | sets console `prediction`, `ClientDE+0x3a4(0)`, `+0x3e8(0,0)` (InitNetworking; ≠0 → `al=0`), frees old list `+0x3f0`, `+0x3ec(&[0x1c5db0])` (GetServiceList); `al=1` ok |
| select service | `0x15500` | `ecx` unused; walks `[0x1c5db0]` (name +0x18, next +0x98), name = `0xbf850(c_NetServiceName)`, match → `ClientDE+0x3f4(handle +0)` |
| service names | `0x1169c0` / `0x1169d0` | `"Internet TCP/IP"` ↔ resource string 6 (then Serial 7, Modem 8, IPX 9); `0x15490` stores `LoadString(6)` (`0xdcca0`) in `c_NetServiceName` |
| settings `Set(group, idx, float)` / `SetString` | `0xdb800` / `0xdb980` | thiscall `[0x1d30e4]`, `ret 0xc`; group 8: idx 5 `c_GameType`, 0xf `c_NetServiceName`, 0x12 `c_StartMap` |
| session string | `0xdcb30(buf, 0x1000, name, host, level, type, plrs, maxc)` | cdecl; keys `NAME`, `HOST`, `LEVL`, `TYPE`, `PLRS`, `MAXC`; NULL strings skipped (`0xdca00`) |
| client data fill | `0xb9910` | thiscall `0x1c8738`: +0 `c_PlayerClass`, +4 `c_PlayerName`[0x7e], +0x83 `c_PlayerTitle`[0x7e], +0x104 `c_PlayerColor`, +0x108 `c_PlayerBrightness`, +0x10c `c_PlayerTeam` (byte) |
| game info reset | `0xbfbb0` | called by `0xbf990`: zeroes +0x40 maps[50][0x7f] and count +0x1910 (`0x1c8710`) |
| map list into game info | `0x16030` | screen method; no map list → maps[count++] = selected world (`strncpy 0x7e`) |

`0x15560` order: zero NetHost and game info, `[0x1c8714] = 0`; NetHost +0 `c_NetPort`, +4 0, +8 `c_MaxPlayers & 0xff`, +0xc session string (`0xdcb30`, host `"ClientHost"`, level = selected world-list item text, type = `c_GameType`, plrs 0); `0xbf990`; `0x16030`; menu popup `0x2b800(0xc)` on `[screen+0x50]`; `0xcdc80(0)`; request on the stack (world `\`→`/`); `0xb9910`; `ClientDE+4`. Return 0 = success (no further action); else `0xcdcf0(2)`, `0xbf6d0`, message `0x204`.

Scripted sequence (main thread, shell state 2): `0xbf6d0` (this `0x1c5db0`) → `Set(8,5,1.0)` → `SetString(8,0xf,LoadString(6))` → `0x15500` → NetHost and game info as above with world `"worlds/deathmatch/PM01"`, maps[0] = world, count 1 → `0xb9910` → `0xcdc80(0)` → `ClientDE+4(&req)`; on failure `0xcdcf0(2)`.
