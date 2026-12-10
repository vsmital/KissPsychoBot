# CLAUDE.md

Guidance for Claude Code working in this repository.

## What this project is

kpcbot adds multiplayer bots to **KISS Psycho Circus: The Nightmare Child** (Third Law, 2000; LithTech 1.x, patch 1.13 with the Felizpe Win10 patch) by injecting our own DLL into the stock, closed-source game: no game source, no SDK, no patched files on disk. Everything known about the game comes from disassembly, the Blood 2 LithTech SDK headers as a reference, and recorded runtime observation. [Documentation/readme.md](Documentation/readme.md) indexes the rest.

Sister projects with the same working method: `D:\turok2bot` (DLL injection into Turok 2) and `D:\Blood2-src` (OpenBlood2, bots in a source port; its navigation and brain maths are the porting source).

## Approach (decided 2026-12-10)

- `kpcbot-launch.exe` starts `client.exe` (in-game host) or `Dedicated.exe` suspended and injects `kpcbot.dll`. Nothing is written into `D:\games`.
- The hook point is the LithTech engine/game boundary: `server.dll` loads `object.lto` and calls `ObjectDLLSetup` and `GetServerShellFunctions`. The server shell keeps a table of callback pointers that the engine calls (`Update`, `OnClientEnterWorld`, ...); we wrap entries of that table ([interface](Documentation/engine/interface.md)).
- A bot is a real `CPlayerObj` created through the game's own client path; navigation is generated per map; deathmatch first, then teamplay and Conquer. Contracts: [loader](Documentation/contracts/loader_contracts.md), [bots](Documentation/contracts/bot_contracts.md). Plan: [roadmap](Documentation/roadmap.md).

## Layout

| Path | What |
|---|---|
| `tools/` | Python analysis tools for 32-bit images: `vendor.py`, `peinfo.py`, `strings.py`, `xref.py`, `disasm.py` (capstone), `rtti.py`, `rez.py` (REZ archives), `ghidra.py` (headless Ghidra; Jython scripts in `tools/ghidra/`), `check-docs.py`; `pe.py` is their shared PE reader |
| `vendor/` | Per-build snapshot from `tools/vendor.py` (gitignored): `bin/` binaries, `rez/` extracted data and DM worlds, `analysis/*.tsv`, `ghidra/` project |
| `out/` | Run outputs (gitignored): `out/runs/<time>-<scenario>/` |
| `Documentation/` | Index in `readme.md`; `engine/` holds every reverse-engineered fact, `contracts/` the decisions, `implementation/reports/` dated results |
| `src/` | `launcher/` (`kpcbot-launch.exe`), `dll/` (`kpcbot.dll`), `common/` (injection) |
| `.claude/agents/` | `re-analyst` (one engine question, with evidence), `game-runner` (one in-game scenario) |

## Commands

```sh
python tools/vendor.py                                  # snapshot the install into vendor/<build>/
B=vendor/$(cat vendor/current)
python tools/peinfo.py $B/bin/object.lto                # identity, sections, exports, imports
python tools/xref.py $B/bin/object.lto -s 'CPlayerObj'  # references to matching strings
python tools/xref.py $B/bin/object.lto 0xfda20          # references to an RVA
python tools/disasm.py $B/bin/object.lto 0xfda20        # capstone, targets annotated
python tools/rez.py list "D:/games/Kiss - Psycho Circus/PSYCHO.REZ" -g deathmatch
python tools/ghidra.py import object.lto server.dll     # once per build (minutes); writes <module>.functions.tsv
python tools/ghidra.py decompile object.lto 0xfcc10 0xfd040 -o out/dec.c
python tools/check-docs.py
```

```powershell
tools\build.cmd                                                    # build/kpcbot.dll, build/kpcbot-launch.exe
$env:KPCBOT_EXEC='start worlds/deathmatch/PM01'; powershell -File tools\run-dedicated.ps1 -Name x -Seconds 30
powershell -File tools\run-client.ps1 -Name x -Seconds 45         # client.exe windowed, +runworld PM01
```

Builds use MSVC 14.44 x86 from VS 2022 Build Tools with CMake and Ninja. Test switches: [testing.md](Documentation/testing.md). Ghidra 10.2.2 is in `D:/Programs/`. Python tools are our own code and run without `-I` (they import `pe.py` from their folder).

## Rules

### Engine facts

- **Never guess the ABI.** Every offset, prototype and struct layout comes from disassembly or a recorded runtime observation, and goes into [Documentation/engine/symbols.md](Documentation/engine/symbols.md) with its evidence and status (`confirmed` or `candidate`). Code uses only confirmed entries.
- The Blood 2 SDK (`D:\Downloads\Blood2_downloads\2ndcut\AppHeaders\`) is a reference for names and shapes, not proof: KPC's interface versions differ (server shell version 2, 18 callbacks vs Blood 2's 15).
- Addresses are RVAs of one build (`vendor/current`, [binary.md](Documentation/engine/binary.md)), per module. The DLL refuses to hook a build whose SHA-256 it does not know.
- `xref.py` absolute hits come from relocations (exact); `call`/`jmp` hits are a byte scan: confirm with `disasm.py` or Ghidra.
- object.lto has no RTTI and no PDB; names come from strings, the SDK shapes and call sites.

### Running the game

- Never test bots on public servers or against other people's games. A dedicated server runs with `-nogamespy`, LAN or loopback only.
- Never write into `D:\games\Kiss - Psycho Circus` without asking (configs, rez files, proxies).
- Close the game after each run, by process id.
- Our log is `%LOCALAPPDATA%\kpcbot\kpcbot.log`; runs are copied to `out/runs/`.

### Repository

- Game files (binaries, REZ contents, worlds) never enter git; they live in the gitignored `vendor/`.
- One maintained description per topic. Facts go in `engine/`, decisions in `contracts/`, plans in `roadmap.md` only, dated results in `implementation/reports/`.
- Keep comments and docs minimal; prefer editing over rewriting.

## Working with subagents

The main session owns the plan, the contracts and every commit. `re-analyst` answers one engine question per call and records `candidate` entries; the main session promotes them to `confirmed`. `game-runner` runs one scenario and never changes code. Parallel `re-analyst` calls are fine; never two agents editing the same doc file at once.
