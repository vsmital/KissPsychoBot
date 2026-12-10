# Engine/game interface

The engine (`server.dll`) drives the game server code (`object.lto`) through the LithTech 1.x ObjectDLL interface. Shapes follow the Blood 2 SDK; KPC is a later revision. Addresses: [symbols.md](symbols.md).

## ObjectDLL setup

`ClassDef **ObjectDLLSetup(int *nDefs, ServerDE *server, int *version)`: stores `server` in the game's global `g_pServerDE` (`object.lto` `.data` `0x16de80`), sets `*version = 1` (`SERVEROBJ_VERSION`, same as Blood 2), and returns an array built from the game's linked list of class definitions (`0x16de84`), with the count in `*nDefs`.

## Server shell

`GetServerShellFunctions(CreateServerShellFn *create, DeleteServerShellFn *destroy)` hands back `CreateServerShell` (`0xfcc10`) and `DeleteServerShell` (`0xfcef0`). `GetServerShellVersion` returns 2 (Blood 2: 3).

`CreateServerShell(ServerDE *)` stores the `ServerDE` again, loads `SRes.dll` and the index files (`Models/NodeIndices.txt`, `Models/ModelIndices.txt`, `Skins/SkinIndices.txt`, `Music/MusicIndices.txt`, ..., `MapData/MapMessages.txt`), then `new`s the game's server shell (`0x1b0c` bytes, constructor `0xfd040`), keeps it in `g_pServerShell` (`0x16de60`) and returns it.

### Layout of the shell object

| Offset | Content |
|---|---|
| `+0x00` | C++ vtable: base `CServerShellDE` `0x11f20c` (19 slots), then the game's class `0x11f1c0` |
| `+0x04`..`+0x48` | `ServerShellDE` callback table: 18 function pointers, the static thunks `0xfd480`..`0xfd650`, each forwarding to a vtable slot |
| `+0x4c` | string buffer, initialised to `"DEFAULT"` (0x7e bytes) |
| `+0x1d0` | member constructed by `0xfd390` |

As in Blood 2's `cpp_servershell_de.h`, the engine calls through the pointer table with the shell as first argument (cdecl, caller pops), and table entry `+4+4i` forwards to vtable slot `i+1` (slot 0 is the destructor). `server.dll` keeps the shell pointer at `server+0x328`.

| Entry | Args after shell | Null check | Blood 2 name (candidate) | `server.dll` call site |
|---|---|---|---|---|
| `+0x04` | 1 | no | `ServerAppMessageFn(char *)` | |
| `+0x08` | 1 | yes | `OnAddClient(HCLIENT)` | `0x1e62f` |
| `+0x0c` | 1 | yes | `OnRemoveClient(HCLIENT)` | `0x1e9d1` |
| `+0x10` | 3 | yes | `OnClientEnterWorld(HCLIENT, data, len)` → `BaseClass *` | `0x1deb8`, next to "Error: ServerShell::OnClientEnterWorld returned NULL!"; args `client`, `client+0xc`, `client+0x10` |
| `+0x14` | 1 | yes | `OnClientExitWorld(HCLIENT)` | `0x1eddd` |
| `+0x18` | 1 | yes | `PreStartWorld(bool switching)` | `0x2ad3f` |
| `+0x1c` | 0 | yes | `PostStartWorld()` | `0x2af74` |
| `+0x20` | 2 | yes | new in KPC; called with `(0, 0)` during world start (`0x2ae24`) | `0x2ae24` |
| `+0x24` | 3 | yes | `OnMessage(HCLIENT, id, HMESSAGEREAD)` | `0x215c9` |
| `+0x28` | 3 | yes | `OnObjectMessage(sender, id, HMESSAGEREAD)` | |
| `+0x2c` | 2 | yes | `OnCommandOn(HCLIENT, int)` | `0x2b0ea` |
| `+0x30` | 2 | yes | `OnCommandOff(HCLIENT, int)` | |
| `+0x34` | 1 | yes | `Update(float dt)` | `0x2a2e5`, pushes `float [server+0x1f0]` |
| `+0x38` | 0 | yes | `OnPlaybackFinish()` | |
| `+0x3c` | 0 | no | `CacheFiles()` or new | `0x2aaf8` |
| `+0x40` | 0 | yes | `SRand()` or new | `0x2aca5` |
| `+0x44` | 2 | no | new in KPC | |
| `+0x48` | 2 | no | new in KPC; return value tested | `0x29bef` |

Entries `+0x04`..`+0x1c` and `+0x24`..`+0x34` match Blood 2 by order and arity; `+0x20`, `+0x44`, `+0x48` (and the order of `+0x38`..`+0x40`) are open.

## Engine client record (`HCLIENT`)

From the `OnClientEnterWorld` call (`server.dll` `0x1dd92`): `HCLIENT` is a pointer to the engine's client record. `+0x0c` client data, `+0x10` its length, `+0x2a4` the player `HOBJECT` (stored from the returned object's `+0x8`), `+0x2b4` state (2, 3), `+0x2b8` flags. Mapping it is M2 P1.

## Loading object.lto

`server.dll` `0xbfcc`: copies `object.lto` out of the file tree into the working directory, or to a `GetTempFileNameA` name in the temp folder, so **the module's file name is not always `object.lto`**. Then `0x1e62`: `LoadLibraryA`, `GetProcAddress("ObjectDLLSetup")`, call, require version 1. Then `0x2be32` loads the same file again and builds `"Get%sFunctions"` and `"Get%sVersion"` with `"ServerShell"`, requires version 2, and calls `GetServerShellFunctions` for the create and delete pointers. `server.dll` imports `LoadLibraryA` (IAT `0x42018`), `FreeLibrary` (`0x4201c`) and `GetProcAddress` (`0x42020`) from KERNEL32: hooking that `GetProcAddress` slot catches both lookups by name.

**Hook consequence:** after `CreateServerShell` returns, swapping entries of the table at `shell+0x04` intercepts the engine's calls into the game (update tick, clients entering and leaving, messages) without touching code.

## ServerDE

The engine's function table handed to the game. The shell constructor reads `ServerDE+0x2d8` and `+0x2dc` (interface pointers; `+0x2dc` is called through its own vtable at `+0x50` with a vector `(0, -1200, 0)`, which looks like a physics interface setting gravity). The table is larger than Blood 2's; mapping it is M2 P1.
