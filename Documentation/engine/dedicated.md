# Dedicated server and launch paths

Addresses: [symbols.md](symbols.md) (module `Dedicated.exe`, image base `0x400000`).

## Dedicated.exe

- `main` (`0x1ca0`) prints the banner, loads `server.dll` and calls `CreateServer`, registers its console commands (`0x17f0`), parses the command line (`0x1a30`), prints "Host name", "Message of the day" and "Ready.", then loops: poll console input (`_kbhit`/`_getch`, `0x26c0`), and every 8 ms (`timeGetTime`) update the server (`0x3dd0`).
- **Command line** (`0x1a30`): only `-exec <file>`, `+gamespy_port <n>` and `+<variable> <value>` for the variables in its table (`0x410448`); switches `-nogamespy`, `-logfile` and `-debuginfo` are read earlier (`0x1930`). Functions such as `start` are **not** accepted on the command line, and not in an `-exec` file either: the file goes to the engine console, which knows variables only.
- **Console commands** are a linked list at `0x413f00` of records `{handler, next, name[32], ...}` (300 bytes, `new`ed by `0x1720`). `AddCommand` (`0x1690`, thiscall on the list) adds one; a handler is `void cdecl(Args *, 0, 0)` with `Args = {int argc; char *argv[32]; ...}`, `argv[0]` the command name. Built-ins: `start`, `stop`/`end`, `quit`, `exec`, `kick`, `kick_id`, `list_ids`, `nextlevel`, `say`, `msg`.
- `ExecLine` (`0x1b60`, cdecl `(const char *line)`) tokenises a line, runs a matching command, else passes it to the engine console (`0x3df0`).
- `Print` (`0x2c50`, cdecl `(console 0x416944, fmt, ...)`) writes to the console through the CRT, which ends in `WriteFile` on stdout.
- **Host** (`0x3740`, from `start`): runs `"debuglevel 0"` on the engine console (string at `0x410d3c`), reads the game variables, then calls the server's host function (server interface vtable `+0x68`, `server.dll` `0x23534` → net manager `+0x30`). On failure it prints "Failed to host game."

## Binding (both hosts)

The engine's TCP driver (`server.dll` `0x2dd0e` `TCPDriver::HostSession`; the same code is built into `client.exe`) binds UDP to `inet_addr(BindIP)` (`0x2d45d`), or `INADDR_ANY` when the `BindIP` console variable is unset. Its default is an empty string, and on current Windows `inet_addr("")` is `INADDR_NONE`: the bind goes to `255.255.255.255:42972`, fails with WSAEADDRNOTAVAIL, and hosting fails with `LT_CANTBINDTOPORT`. Setting `"BindIP" "0.0.0.0"` fixes it; kpcbot does the same in its `bind` import hook ([loader contract](../contracts/loader_contracts.md)). The message appears only at engine debug level 2 or higher.

## client.exe

- `psycho.exe` (the launcher) starts it with `CreateProcessA` and this command line (1.13 + Win10 patch, recorded 2026-12-10): `.\CLIENT.EXE -windowtitle "The Nightmare Child" -exedir "." -rez ".\psycho.rez" -rez "." -rez ".\KPCPatch.rez"`, working directory the game folder. Launcher settings live in `HKCU\Software\Third Law Interactive\Psycho Circus Launcher\1.0` (`UseCommandLine`, `CommandLine` append extra arguments).
- `client.exe` contains its own server (no `server.dll`): it loads `object.lto` itself through its `GetProcAddress` import, with the same `Get%sFunctions` scheme.
- `+runworld <world>` (read by `cshell.dll` at start-up, `0xc7ac9`) starts the world on the built-in server straight away. `+host` and `+connect` belong to the lobby launch and skip the automatic start.
- The game rewrites `autoexec.cfg` in its folder on exit, keeping `+` variables given on the command line.
