# Formats and configuration

## REZ archives

`PSYCHO.REZ` (6,027 files) and `KPCPatch.rez` (46 files) are LithTech REZ v1, the same as Blood 2's ([`tools/rez.py`](../../tools/rez.py)). The launcher adds `KPCPatch.rez` (`KPC.reg`: `PatchRez=KPCPatch.rez`) after the main archive, so its files win.

| Path | Content |
|---|---|
| `WORLDS/DEATHMATCH/PM01`..`PM10.DAT` | Deathmatch worlds; PM01-03 and PM06 also in `PSYCHO.REZ` (older versions), PM04-05 and PM07-10 only in the patch |
| `MAPDATA/EXTERNAL_DATA.TXT` | Attribute file: `[Weapons]` and one section per weapon (damage, range, ammo), `[Player]`, `[BaseMonster]`, `[Deathmatch]`, ... (patch version) |
| `MODELS/NODEINDICES.TXT`, `MODELINDICES.TXT`, `GIBINDICES.TXT`, `SKINS/SKININDICES.TXT`, `MUSIC/MUSICINDICES.TXT` | Index files loaded by `CreateServerShell` |
| `WORLDS/WORLDORDER.TXT` | Single-player world order |

`.DAT` world version is not yet read; OpenBlood2's reader accepts v56 only.

## Server configuration

From `dedicated.txt` (1.13):

- `Dedicated.exe -exec server.cfg`, then `start [map]`. Switches: `-rez <path>` (order matters), `-nogamespy`, `-logfile`, `-debuginfo`; a function on the command line takes `-` (`-exec server.cfg`); `+variable value` on the command line is dropped except `+gamespy_port` ([dedicated.md](dedicated.md)), so variables go in the `-exec` file or the console.
- Functions: `start`, `stop`/`end`, `quit`, `exec`, `kick`, `kick_id`, `list_ids`, `nextlevel`, `say`, `msg`.
- Variables: `hostname`, `maxclients` (max 16), `fraglimit`, `timelimit`, `gametype` (1 deathmatch, 2 Conquer), `teamplay` (0 off, 1 on, 2 on with friendly damage), `spawntype` (0-4), `friendlykill`, `suicide`, `maplist`, `keepitems`, `fovchange`, `start*` equipment flags, `mapname`. LithTech engine variables (e.g. `UpdateRate`) can be set from the console since 1.13.
- Ports: `port` (default 42972), `gamespy_port` (default 42973).
- Map list: `MapLists/default_map_list.txt` lists `worlds\deathmatch\PM01`..`PM10`.
