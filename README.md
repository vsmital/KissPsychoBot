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
- `+bot_spectators 1`: players may watch as spectators (below).

**Watch the bots as a spectator:** with `spectators = 1` in the settings (or `+bot_spectators 1` on the server's command line), type `spectator` in the game console: you fly through walls and the bots leave you alone. Type it again to play. Only the server needs the setting; players join with the plain game. A spectator is still a player in the game: visible to others, on the scoreboard, and killed by anyone spawning where they float, so move away from spawn points. Without the setting the game refuses the command in multiplayer.

## Console

In the game console or the dedicated server console:

| Command | Effect |
|---|---|
| `bot add <name> [skill 1-5] [character]` | add a bot (skill 0 = default) |
| `bot kick` | remove all bots |
| `bot list` | list the bots |
| `bot status` | kpcbot's state |

## Settings

Optional: `%LOCALAPPDATA%\kpcbot\kpcbot.ini` (start from `kpcbot.ini.example`). One `key = value` per line; `#` starts a comment. If any line is not understood or a value is out of its range, the **whole file is ignored** and `kpcbot.log` names the line.

| Key | Values | Meaning |
|---|---|---|
| `bots` | 0..15 | bots kept in a multiplayer game (`+bots` overrides) |
| `skill` | 1..5 | skill level of bots added without one (`+bot_skill` overrides) |
| `characters` | list of `starbearer`, `beastking`, `celestial`, `demon` or 0..3 | characters bots take in turn (`+bot_characters` overrides) |
| `teams` | 2..4 | team games: bots join the emptiest of the first N teams |
| `spectators` | 0 or 1 | 1: players may use the console command `spectator`, and bots ignore spectators (`+bot_spectators` overrides); default 0 |
| `<level>.<value>` | see below | changes one value of one skill level, e.g. `3.reaction = 0.4` |

### Skill levels

Each level 1..5 is a set of seven values. Angles are in radians (1 radian = 57 degrees).

| Value | Range | What it does | 1 | 2 | 3 | 4 | 5 |
|---|---|---|---|---|---|---|---|
| `reaction` | 0.05..5 s | time an enemy must be in sight before the first shot; starts again when the bot loses sight of it | 1.8 | 1.15 | 0.5 | 0.3 | 0.2 |
| `aim_error` | 0..0.6 rad | largest random aim offset, drawn anew 4 times a second (sideways the full value, up/down half of it); the bot shoots where it aims, so this is how much it misses by | 0.3 (17°) | 0.17 (10°) | 0.065 (4°) | 0.032 (2°) | 0.018 (1°) |
| `turn_rate` | 0.5..30 rad/s | how fast the bot can turn its view, in fights and while running around | 2 (115°/s) | 3.2 | 6 | 9 | 12 (690°/s) |
| `fire_cone` | 0..0.5 rad | how far the view may still be from where the bot means to aim when it fires, on top of the target's width (the Zero Cannon's bursts allow 0.2 more once started) | 0.015 | 0.025 | 0.035 | 0.05 | 0.06 |
| `vision` | 200..10000 units | farthest distance at which the bot notices an enemy (it also needs a clear line and the enemy within 160° of where it looks, unless already fighting it) | 1200 | 1800 | 3000 | 4000 | 5000 |
| `awareness` | 0..1 | how much the bot wants items (health, armour, weapons, ammo); low values ignore all but the nearest and most needed | 0.15 | 0.3 | 0.65 | 0.85 | 1 |
| `agility` | 0..1 | in a fight, the chance of strafing each time it changes step (every 0.6..1.6 s), and 15 % of it the chance of a jump | 0.1 | 0.3 | 0.65 | 0.85 | 1 |

Tips: `aim_error` decides how often bots hit (measured with the Scourge, first shots: 38% at level 1, about 60% at 2 and 3, 82% at 4, 93% at 5); a shorter `reaction` makes them shoot sooner; a larger `fire_cone` makes them fire more often while still turning, and miss more; `vision` mostly matters on large open levels.

Bots build a navigation graph per level the first time it is played (a second or a few); it is kept in `%LOCALAPPDATA%\kpcbot\nav\`.

## Notes

- Bots are best on a LAN or for practice; use `-nogamespy` so the dedicated server is not listed publicly.
- Uninstall: delete the folder and `%LOCALAPPDATA%\kpcbot`.
- Problems: `%LOCALAPPDATA%\kpcbot\kpcbot.log`.
- Weapons on the mouse wheel (the game's menu cannot bind it): with the game closed, add this line to your profile, `profiles\<name>.cfg` in the game folder, next to its other `"##mouse"` lines. Wheel down selects the next weapon, wheel up the previous one; swap the two names to reverse.
  ```
  rangebind "##mouse" "##z-axis" -1000.000000 -0.010000 "NextWeapon" 0.010000 1000.000000 "PrevWeapon"
  ```
- Distorted menus with the Win10 patch: play fullscreen. Set `"Windowed" "0"` in `autoexec.cfg` and in your profile (`profiles\<name>.cfg`) with the game closed. Windowed mode through the patch's DDrawCompat 0.3.2 garbles the menu; fullscreen does not (seen by a user, 2026-12-12).
- Smoother picture on a 60 Hz screen: type `MaxFPS 62` in the game console (the game keeps it). With the usual `MaxFPS 60` the game runs at about 57 fps, so a frame repeats about 3 times a second. Do not use 0 (no limit): the Win10 patch warns that very high frame rates break the game.

Documentation for developers: [Documentation/readme.md](Documentation/readme.md), [roadmap](Documentation/roadmap.md). Licence: MIT ([LICENSE](LICENSE)), third-party parts in [NOTICE.md](NOTICE.md).
