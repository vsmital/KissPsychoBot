# kpcbot

Multiplayer bots for **KISS Psycho Circus: The Nightmare Child** (patch 1.13 with the Windows 10 patch). A launcher starts the unmodified game or its dedicated server and injects `kpcbot.dll`, which adds bots that play deathmatch, team deathmatch and Conquer by the game's own rules. Nothing in the game folder is changed.

You need your own copy of the game. No game files are distributed here.

## Install

Unzip `kpcbot-launch.exe`, `kpcbot.dll` and this README into any folder (or into the game folder). The launcher finds the game by, in order: `--game <folder>`, the `KPCBOT_GAME` environment variable, its own folder, the game's uninstall entry in the registry.

kpcbot works only with the game build it was made for; it checks `server.dll`, `object.lto` and `cshell.dll` by SHA-256 and stays inert on any other build (see `%LOCALAPPDATA%\kpcbot\kpcbot.log`).

## Play with bots

**Host a game yourself:**

```
kpcbot-launch.exe +bots 4 +bot_skill 3
```

The game's launcher opens as usual: Play, then in the game Game → Multiplayer → Host Game → Start. The bots join when the level starts; single player gets none.

**Dedicated server:**

```
kpcbot-launch.exe --dedicated -nogamespy +bots 6
```

then type `start worlds/deathmatch/PM01` (or another level) in the server console, as usual.

The dedicated server ignores game settings on its command line (`+fraglimit 20` has no effect; this is the game's own behaviour). Type them in the server console before `start` (`fraglimit 20`, `maplist maplists\default_map_list.txt`), or put them in a file loaded with `-exec server.cfg`, one `"fraglimit" "20"` per line. With a frag limit the server changes level by itself and the bots follow.

- `+bots N`: bots to keep in a multiplayer game (0..15).
- `+bot_skill N`: their skill, 1 (weak) to 5 (strong); default 3.
- `+bot_characters demon,starbearer`: the characters bots take in turn (`starbearer`, `beastking`, `celestial`, `demon`, or 0-3); default all four. The Demon and the Starbearer fight best: the characters differ through their melee weapons.

## Console

In the game console or the dedicated server console:

| Command | Effect |
|---|---|
| `bot add <name> [skill 1-5] [character]` | add a bot (skill 0 = default) |
| `bot kick` | remove all bots |
| `bot list` | list the bots |
| `bot status` | kpcbot's state |

## Settings

Optional: `%LOCALAPPDATA%\kpcbot\kpcbot.ini` (see `kpcbot.ini.example`): `bots`, `skill`, `characters`, `teams` (how many teams bots fill in team games), and the details of each skill level. The command line overrides `bots`, `skill` and `characters`.

Bots build a navigation graph per level the first time it is played (a second or a few); it is kept in `%LOCALAPPDATA%\kpcbot\nav\`.

## Notes

- Bots are best on a LAN or for practice; use `-nogamespy` so the dedicated server is not listed publicly.
- Uninstall: delete the folder and `%LOCALAPPDATA%\kpcbot`.
- Problems: `%LOCALAPPDATA%\kpcbot\kpcbot.log`.

Documentation for developers: [Documentation/readme.md](Documentation/readme.md), [roadmap](Documentation/roadmap.md). Licence: MIT ([LICENSE](LICENSE)), third-party parts in [NOTICE.md](NOTICE.md).
