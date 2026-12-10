# M0 reconnaissance (2026-12-10)

Build kpc-3a03f879 (patch 1.13, Win10 patch). Static analysis only; the game was not started.

## Findings

- All modules are 32-bit MSVC 6. `object.lto` (game server) has no RTTI and no PDB; the CRT is linked in ([binary.md](../../engine/binary.md)).
- No bot code or bot strings in any module.
- The engine/game boundary matches the Blood 2 SDK closely ([interface.md](../../engine/interface.md)):
  - `ObjectDLLSetup` has Blood 2's prototype and version (1).
  - `GetServerShellFunctions` returns `CreateServerShell` and `DeleteServerShell`; the shell interface version is 2.
  - The shell object holds a vtable and a table of 18 callback pointers at `+0x04`, which the engine calls (Blood 2: 15). `Update` (`+0x34`) and `OnClientEnterWorld` (`+0x10`) are located by their `server.dll` call sites.
- `server.dll` loads `object.lto` with `LoadLibraryA`, possibly from a temp-file copy with another name, and finds every entry point with `GetProcAddress` through its own import table. That gives the M1 hook: `server.dll`'s `GetProcAddress` IAT slot, then the shell's callback table. Neither needs a code patch.
- `HCLIENT` is the engine's client record. Its client data, length and player `HOBJECT` offsets are known from the `OnClientEnterWorld` call.
- Deathmatch worlds `PM01`..`PM10` are in `KPCPatch.rez`. The `.DAT` world version is **127**, not OpenBlood2's 56, so its reader needs a real fork (or geometry comes through the engine at runtime). Object class names are not stored as plain C strings, so whether the DM maps hold AI nodes is still open.

## Tools written

`tools/pe.py` (PE32 and PE32+), `peinfo.py`, `xref.py` (exact absolute references from relocations, plus a `call`/`jmp` scan), `disasm.py` (x86, bounds from Ghidra), `rtti.py` (x86 RTTI), `rez.py` (REZ v1 list and extract), `vendor.py` (binaries, REZ indexes, DM worlds, text data), `ghidra.py` (one project, a program per module). `strings.py`, `check-docs.py` and the Ghidra scripts are taken from turok2bot.

Check: `vendor.py` ran on the install (10 binaries, both archives listed, 10 DM worlds extracted). Ghidra imported `object.lto` (5,232 functions) and `server.dll` (1,574). `peinfo`, `xref`, `disasm` and `decompile` all worked on both modules.

## Not done

- The meaning of shell entries `+0x20`, `+0x44`, `+0x48` and the order of `+0x38`..`+0x40`.
- The `ServerDE` table. Both are M2 P1.
- `cshell.dll`, `client.exe` and `Dedicated.exe` are not imported into Ghidra yet (M1 L2 needs `Dedicated.exe` and `client.exe`).
- Whether `psycho.exe` passes a command line to `client.exe` that the launcher must reproduce ([loader open questions](../../contracts/loader_contracts.md#open-questions)).
