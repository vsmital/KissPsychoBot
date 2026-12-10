# Binary

## Build kpc-3a03f879 (`vendor/current`)

Patch 1.13 (Build 113, `changes.txt`) with the Felizpe Win10 patch. All modules are PE32 (x86), MSVC 6 (linker 6.00), image base `0x10000000` for the DLLs; RVAs below are per module.

| Module | Role | SHA-256 | PE timestamp |
|---|---|---|---|
| `object.lto` | Game server code (ObjectDLL) | `3a03f8796c482b1a7ad72755df33ee8f1f8056bb10957f6f700e64bd006b3e5b` | `0x3a8483ec` (2001-02-09) |
| `server.dll` | Engine server; loads `object.lto` | `93178237bf15f09b5f9316232309d30df623a9c62cc296874dd83c51aa5e40bf` | `0x3a943089` (2001-02-21) |
| `cshell.dll` | Game client code | `703813a4dff8da967f5cc81bd587ad63b3c20b2b3b15dbbdb04459cf9f0db5e9` | `0x3a8486d3` |
| `client.exe` | Engine client (with listen server through `server.dll`) | `16131ccf2f80a7569a347f8311158b38bab816e6d08a0c1d9a6e861df472f156` | `0x3a831a25` |
| `Dedicated.exe` | Console dedicated server; loads `server.dll` | `19d7766c949b2278ec1e99c9e559312d35fd26456bb2539d9e525abad8a829a8` | `0x3a942fb8` |
| `psycho.exe` | Launcher (options, then starts `client.exe`) | `24ec6bf857facd7fcc1bb7885b81a085459b3f7517f64a0eedc607531ceb6b20` | `0x39ae1202` |

`ddraw.dll` next to the exe is DDrawCompat 0.3.2 from the Win10 patch. `python tools/peinfo.py vendor/kpc-3a03f879/bin/<module>` prints all of it.

## object.lto

| Field | Value |
|---|---|
| Sections | `.text` `0x1000` (`0x11553f`), `.rdata` `0x117000`, `.data` `0x129000`, `.reloc` `0x175000` (53,520 relocations) |
| Exports | `GetServerBuild` (`"0.1"`), `GetServerShellFunctions`, `GetServerShellVersion` (2), `GetServerTimeStamp` (`"Fri Feb  9 16:53:26 2001"`), `ObjectDLLSetup`, `SetInstanceHandle` |
| Imports | `KERNEL32` (70), `USER32` (1): the CRT is linked in statically |
| RTTI, PDB | none |

## server.dll

| Field | Value |
|---|---|
| Exports | `CreateServer`, `DeleteServer` |
| Imports | `WSOCK32` (19), `DPLAYX` (3), `KERNEL32` (89), `USER32`, `ole32`, `WINMM` |
| Strings | `object.lto` at `0x45cac` |

## Not in the binaries

No bot code or bot strings in any module. Single-player AI has its own navigation objects (`NodeLink`, `NodeVolume`, `CPathTarget`, jump/land nodes; "Building path table.").
