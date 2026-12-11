# Loader

## Decisions (2026-12-10)

- **Inject a DLL; patch nothing on disk.** `kpcbot-launch.exe` starts `client.exe` or `Dedicated.exe` suspended, loads `kpcbot.dll` with `LoadLibraryW` in a remote thread, then resumes. A proxy `object.lto` in the game folder was rejected: it writes into the install.
- **One DLL for both hosts.** `client.exe` (listen server) and `Dedicated.exe` both load `server.dll`, which loads `object.lto`; the hooks sit at that boundary, so the same code serves both.
- **Hook at the object.lto boundary.** Catch object.lto's load (import hooks on `server.dll`'s `LoadLibraryA`/`GetProcAddress`, or polling for the module before the first world), then wrap `GetServerShellFunctions`: after the game's `CreateServerShell` returns, swap the callback pointers we need in the shell's table ([interface](../engine/interface.md)). Data swaps, no code patching.
- **Refuse unknown builds.** The DLL hashes `object.lto` and `server.dll` (SHA-256) and hooks only builds listed with their RVAs; any other build logs the hashes and stays inert.
- **MSVC x86 (Win32)**, C++17, static CRT, CMake with Ninja from VS 2022 Build Tools. Own hook code; any third-party code is listed in [NOTICE.md](../../NOTICE.md).
- **Our log** goes to `%LOCALAPPDATA%\kpcbot\kpcbot.log`.

- **Hook points (M1, as built).** Import-table hooks only. `Dedicated.exe`: `LoadLibraryA` (catches `server.dll`, then hooks its `GetProcAddress`), `timeGetTime` (main-loop tick for our console work), `WriteFile` (console mirrored into our log). `client.exe` has the server built in: its own `GetProcAddress`. `psycho.exe`: `CreateProcessA`, to inject into the `client.exe` it starts, so the default launch is the game's own launcher.
- **Compat fix for binding.** The engine binds to `255.255.255.255` when `BindIP` is empty on current Windows ([dedicated.md](../engine/dedicated.md#binding-both-hosts)); our `bind` import hook replaces that address with `INADDR_ANY`, which is what the engine meant. Hosting works with no config change.
- **Console command.** `Dedicated.exe`: `bot` added to its own command list (`AddCommand`), since the engine console knows variables only. The in-game console is left to M2, where `ServerDE`'s console functions are mapped (P1).

## Answered questions

1. psycho.exe starts `client.exe` with a fixed command line (rez list, window title, `-exedir`); `client.exe` can be started directly with it ([dedicated.md](../engine/dedicated.md#clientexe)). Both paths are supported.
2. `client.exe` does not load `server.dll`: the server is built in and loads `object.lto` itself when a world starts; `Dedicated.exe` loads `server.dll` at start-up. Import hooks are installed at attach.

## Open questions

None. The in-game console command was settled 2026-12-11: `bot` is registered in cshell's own console (the client shell, not `ServerDE`), since in-game the client and the server share one process; it calls the same `kp_bot_command` as the dedicated console.
