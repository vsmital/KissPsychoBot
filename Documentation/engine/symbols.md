# Symbols

Build kpc-3a03f879 ([binary.md](binary.md)). RVAs per module; add the module's load base at run time. Code uses `confirmed` entries only.

## Functions

| Name | Module | RVA | Evidence | Status |
|---|---|---|---|---|
| `ObjectDLLSetup(int *nDefs, ServerDE *, int *version)` | `object.lto` | `0xfdab0` | Export; stores arg 2 in `0x16de80`, `*arg3 = 1`, returns array from class list `0x16de84`, count to `*arg1` | candidate |
| `GetServerShellFunctions(create *, destroy *)` | `object.lto` | `0xfda20` | Export; writes `0x100fcc10` and `0x100fcef0` to its two arguments | candidate |
| `GetServerShellVersion` | `object.lto` | `0xfda40` | Export; returns 2 | candidate |
| `SetInstanceHandle(void *)` | `object.lto` | `0xfda50` | Export; stores to `0x16de78` | candidate |
| `CreateServerShell(ServerDE *)` | `object.lto` | `0xfcc10` | Returned by `GetServerShellFunctions`; `new(0x1b0c)`, ctor `0xfd040`, returns `[0x16de60]` | candidate |
| `DeleteServerShell(shell)` | `object.lto` | `0xfcef0` | Returned by `GetServerShellFunctions`; frees the index-file objects | candidate |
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
| shell size | `object.lto` | `0x1b0c` | `push 0x1b0c; call new` in `CreateServerShell` | candidate |

## server.dll

| Name | Module | RVA | Evidence | Status |
|---|---|---|---|---|
| `LoadObjectDLL(server)` | `server.dll` | `0xbfcc` | References `"object.lto"`; temp-path copy, then `0x1e62` and `0x2be32` | candidate |
| `LoadObjectDLLSetup(path, ServerDE *, out, version *)` | `server.dll` | `0x1e62` | `LoadLibraryA`, `GetProcAddress("ObjectDLLSetup")`, version must be 1 | candidate |
| `LoadShellDLL(path, "ServerShell", out, 2, version *)` | `server.dll` | `0x2be32` | Builds `Get%sFunctions` / `Get%sVersion`, version must equal arg 4 | candidate |
| `ClientEnterWorld(server, client)` | `server.dll` | `0x1dd92` | Calls `[shell+0x10]`, error string `0x473f0` | candidate |
| shell `Update` call | `server.dll` | `0x2a2e5` | `push float [server+0x1f0]; push shell; call [shell+0x34]` | candidate |
| IAT `LoadLibraryA` / `FreeLibrary` / `GetProcAddress` | `server.dll` | `0x42018` / `0x4201c` / `0x42020` | Import table | confirmed (import directory) |
| `server->shell` | `server.dll` | `+0x328` | Loaded before every `call [shell+N]` | candidate |
| `server->frameTime` (float) | `server.dll` | `+0x1f0` | Pushed as `Update`'s argument | candidate |
| `client->clientData`, `->clientDataLen` | `server.dll` | `+0x0c`, `+0x10` | `OnClientEnterWorld` arguments | candidate |
| `client->hObject` | `server.dll` | `+0x2a4` | Stored from the returned object's `+0x8` | candidate |
