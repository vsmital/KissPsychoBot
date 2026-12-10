# Loader

## Decisions (2026-12-10)

- **Inject a DLL; patch nothing on disk.** `kpcbot-launch.exe` starts `client.exe` or `Dedicated.exe` suspended, loads `kpcbot.dll` with `LoadLibraryW` in a remote thread, then resumes. A proxy `object.lto` in the game folder was rejected: it writes into the install.
- **One DLL for both hosts.** `client.exe` (listen server) and `Dedicated.exe` both load `server.dll`, which loads `object.lto`; the hooks sit at that boundary, so the same code serves both.
- **Hook at the object.lto boundary.** Catch object.lto's load (import hooks on `server.dll`'s `LoadLibraryA`/`GetProcAddress`, or polling for the module before the first world), then wrap `GetServerShellFunctions`: after the game's `CreateServerShell` returns, swap the callback pointers we need in the shell's table ([interface](../engine/interface.md)). Data swaps, no code patching.
- **Refuse unknown builds.** The DLL hashes `object.lto` and `server.dll` (SHA-256) and hooks only builds listed with their RVAs; any other build logs the hashes and stays inert.
- **MSVC x86 (Win32)**, C++17, static CRT, CMake with Ninja from VS 2022 Build Tools. Own hook code; any third-party code is listed in [NOTICE.md](../../NOTICE.md).
- **Our log** goes to `%LOCALAPPDATA%\kpcbot\kpcbot.log`.

## Open questions

1. Does psycho.exe (the launcher) start `client.exe` with a command line we must reproduce (rez list, `+` variables), or can we start `client.exe` directly? `KPC.reg` holds the launcher's settings.
2. Is `server.dll` loaded at process start or only when a game is hosted (in `client.exe`)? Decides whether import hooks are installed early or on a module-load notification.
3. Console command registration: the `ServerDE` table should hold a console-program registration (`RegisterConsoleProgram` in Blood 2); is it present in KPC's table, and does the dedicated server console reach it?
