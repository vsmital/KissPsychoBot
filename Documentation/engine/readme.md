# Engine

Reverse-engineered facts about KISS Psycho Circus (LithTech 1.x, patch 1.13), one topic per file. Addresses and their evidence live only in [symbols.md](symbols.md); topic files link to its entries by name.

| File | Topic |
|---|---|
| [binary.md](binary.md) | Build identity of every module, sections, exports, imports |
| [symbols.md](symbols.md) | Every address, offset and prototype, with evidence and status |
| [interface.md](interface.md) | Engine/game boundary: `ObjectDLLSetup`, the server shell and its callback table, `ServerDE` |
| [dedicated.md](dedicated.md) | Dedicated.exe console, command line and host; `client.exe` launch; the BindIP bind failure |
| [clients.md](clients.md) | Engine client records (`HCLIENT`): creation, states, admission, sending, removal |
| [serverde.md](serverde.md) | The `ServerDE` table handed to the game: function pointers, vtable, CommonLT/PhysicsLT |
| [players.md](players.md) | `CPlayerObj`: joining, client messages (movement, aim, weapons), death, respawn, frags |
| [world.md](world.md) | World files (`.DAT` v127) and the server's BSPs: polygons, solidity, clip masks, world models, objects |
| [movement.md](movement.md) | Player movement as the game client runs it: body, speeds, physics, `MID_PLAYER_POSITION` flags, fall damage |
| [weapons.md](weapons.md) | Weapons: data blocks, per-weapon values, firing, held weapons, switching, attack flags, inventory |
| [items.md](items.md) | Pickup items: classes, what they give, respawn, touch and present state, armour fields, grapples |
| [teams.md](teams.md) | Game settings (game type, teamplay, limits), a player's team, damage and kill rules, Conquer scoring |
| [formats.md](formats.md) | REZ archives, worlds, `EXTERNAL_DATA.TXT`, map lists, server configuration |


## Status

- `confirmed`: proven by disassembly read end to end, or by our code using it in a run.
- `candidate`: found by a scan, a partial read or the Blood 2 SDK shape; never used by code until confirmed.

## Reference sources (read-only)

- Blood 2 SDK headers, LithTech 1.0: `D:\Downloads\Blood2_downloads\2ndcut\AppHeaders\` (`servershell_de.h`, `cpp_servershell_de.h`, `server_de.h`, `serverobj_de.h`, `basedefs_de.h`). KPC's interfaces are a later revision: shapes match, sizes and versions do not.
- OpenBlood2 (`D:\Blood2-src`): REZ and DAT v56 readers, collision, navigation.
