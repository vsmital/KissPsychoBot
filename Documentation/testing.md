# Testing

Runtime tests run against the real game through `build/kpcbot-launch.exe` (from M1), usually by the `game-runner` agent.

## Safety

- LAN or loopback only. `Dedicated.exe` always gets `-nogamespy`; never join or host a public server.
- Nothing is written into `D:\games\Kiss - Psycho Circus`. Server settings come from the command line (`+var value`) or a config under `out/`, passed with `-exec`.
- Close the game by process id after each run; copy logs to `out/runs/<yyyymmdd-hhmmss>-<scenario>/`.

## Test beds

| Bed | How | Use |
|---|---|---|
| Dedicated server | `tools\run-dedicated.ps1` with `KPCBOT_EXEC=start worlds/deathmatch/PM01` | Loader, bots without a renderer, long soak runs |
| In-game host | `tools\run-client.ps1 -Menu` with `KPCBOT_HOST`, or `kpcbot-launch.exe` then Host Game in psycho.exe, with `+bots N` | Bots seen by the host player |
| Host + client | dedicated server plus one `client.exe` joining on loopback (port 42972) | What a remote player sees |

## Scripts

- `powershell -File tools\run-dedicated.ps1 -Name <scenario> -Seconds 30 [-GameArgs '-exec <cfg>']`: starts `Dedicated.exe -nogamespy` through the launcher, waits, stops it by pid and copies our log to `out/runs/`.
- `build\kpcbot-nav.exe "D:\games\Kiss - Psycho Circus" worlds/deathmatch/PM01.dat`: reads a world from the game's resources and builds its navigation graph offline (nodes, edges, components, start points on the graph, grapple points with the components that see them, water volumes).
- `powershell -File tools\run-roam.ps1 -Seconds 300 [-Maps 01,02]`: 4 roaming bots per deathmatch map on the dedicated server; one summary line per map (graph, STUCK reports, deaths, goals and replans per bot).
- Log line `bots: '<bot>' probe <weapon> at <d> units: target health <h> -> lowest <l>, own lowest <o>`: per single shot, the target's health just before and its lowest within 1.5 s (0 if it died), and the shooter's own; a 1v1 (`-Spec 'Gene 3 celestial,Paul 3 demon' -Settings 'startultimate 1'`) isolates one weapon's hits.
- `powershell -File tools\run-match.ps1 -Map 01 -Seconds 300 [-Bots 4] [-Spec 'Gene 5,Paul 1'] [-Settings 'gametype 1;teamplay 1;fraglimit 200'] [-Name m]`: a fighting match on the dedicated server with a generated server cfg (`out/cfg/<Name>.cfg`); one summary line per bot (frags, deaths, shots, weapon switches, items, STUCK reports, game type and team from the join line).
- `powershell -File tools\run-pair.ps1 -Name <scenario> -Seconds 40 [-Setup 'startultimate 1'] [-Exec 'bot add Gene']`: dedicated server plus one `client.exe` joining on loopback; `-Setup` lines run on the server before `start` (game variables take effect when a world starts), `-Exec` lines after it.
- `powershell -File tools\capture-client.ps1 -Wait 30 -Count 3 -Every 4 -Prefix <name>`: screenshots of the running client window to `out/<name>-<i>.png` (run it alongside `run-pair.ps1`).
- `powershell -File tools\package.ps1 [-Version v1.0.0]`: builds and zips the release (launcher, DLL, README, LICENSE, NOTICE, `kpcbot.ini.example`) into `out\release\kpcbot-<version>.zip` (default: the date).
- CI (`.github/workflows/build.yml`, GitHub Actions on `windows-2022`): on pushes to `main`, pull requests and manual runs, `check-docs.py` then `package.ps1`; the zip and the PDBs stay as artifacts for 14 days. A `v*` tag also publishes a GitHub release with `kpcbot-<tag>.zip` (`v0.*` and suffixed tags as pre-releases; a release drafted by hand for the tag keeps its text). No game files, no in-game test.
- `powershell -File tools\run-client.ps1 -Name <scenario> -Seconds 45 [-World worlds/deathmatch/PM01 | -Menu] [-Extra '+bots 3']`: the same for `client.exe` in a window (`+runworld` is single player; `-Menu` with `KPCBOT_HOST` hosts multiplayer). It backs up `autoexec.cfg` and the `profiles` folder, keeps the files the game wrote on exit as `game-*.cfg` in the run directory (the game writes them only when it quits by itself, e.g. `KPCBOT_CEXEC=...;quit`), and restores the originals. The game rewrites `autoexec.cfg` in its folder on exit; the script backs it up to `out/backup/` and restores it.

## Bot settings

`%LOCALAPPDATA%\kpcbot\kpcbot.ini`, optional: `skill=1..5` (default 3), `bots=0..15` (bots added when a multiplayer world starts), `characters=demon, starbearer` (characters taken in turn: names or 0..3; default all four), `teams=2..4` (teams bots fill), `N.field=value` overrides a skill level's field (`reaction`, `aim_error`, `turn_rate`, `fire_cone`, `vision`, `awareness`, `agility`). A line that does not parse makes the whole file ignored (logged). `+bots N`, `+bot_skill N` and `+bot_characters a,b` on the game's command line (either host) override `bots`, `skill` and `characters`.

Navigation graphs are cached in `%LOCALAPPDATA%\kpcbot\nav\` (delete the folder to force a rebuild). Log words to search: `STUCK` (no new route node for 10 s), `IDLE` (no route at all).

## Test switches (environment variables of the game process)

| Variable | Effect |
|---|---|
| `KPCBOT_EXEC` | Dedicated.exe: `;`-separated console lines run after `KPCBOT_EXEC_DELAY` ms (default 2000), e.g. `start worlds/deathmatch/PM01;bot add Gene;wait 5000;bot kick`; `wait <ms>` pauses; `bot add <name> [skill 1-5]` |
| `KPCBOT_HOST` | client.exe: hosts a multiplayer game on this world (e.g. `worlds/deathmatch/PM01`; several separated by `;` make the map list, with `+c_FragLimit N` for a rotation) once the menu is up, as the Host Game screen does; settings from `+c_Var` (`+c_MaxPlayers 8`, `+c_FragLimit 0`); start with `run-client.ps1 -Menu -Extra '+c_DisableMovies 1 ...'`. Also logs access violations with a stack of module offsets |
| `KPCBOT_GRAPPLEGOAL` | Percent of roaming goals a bot with a Scourge takes across a grapple link (default 15) |
| `KPCBOT_CEXEC` | client.exe: `;`-separated in-game console lines run once the game is in play, `wait <ms>` pauses (e.g. `wait 8000;bot add Zed 5;bot kick`) |
| `KPCBOT_FRAMES` | client.exe: logs every 5 s the frame rate, frame gaps (median, 95%, 99%, max, counts over 33/50/100 ms) and the time inside the client shell's `Update` (`frames:` lines) |
| `KPCBOT_PROFILE` | Logs every 5 s the time per section (`profile:` lines: the game's server Update, kpcbot total, sense, fight, roam, A*, physics, position and view messages) as ms per second, worst call and worst tick |
| `KPCBOT_SPECTATE` | Human players are watchers: bots do not target them, and a dead one respawns at once (to see the bots from a client) |
| `KPCBOT_NOFIGHT` | Bots neither look for nor fight enemies (roaming checks) |
| `KPCBOT_DEBUGLEVEL` | Dedicated.exe: engine debug level used while hosting instead of 0 |
| `KPCBOT_NETTRACE` | Log the engine's Winsock `WSAStartup`/`socket`/`bind`/`ioctlsocket` calls |
| `KPCBOT_DUMP` | Log a joining client's data block and engine client record (hex) |
| `KPCBOT_MSGTRACE` | Log every client message and the values the game reads from it (`KPCBOT_MSGTRACE_ALL` adds the frequent `MID_PLAYER_UPDATE`) |
| `KPCBOT_TESTSPOT` | Teleport each bot once per life to `x y z` (bots 90 units apart along z) or `near[:d]`, d (default 200) units in front of the first human, else of the nearest player |
| `KPCBOT_TESTTURN` | Bot turn rate in rad/s while walking circles (default 1.2) |
| `KPCBOT_TESTATTACK` | Bots chase the nearest living player and attack within 150 units |
| `KPCBOT_NOSHELL` | Do not hook `server.dll` (checks the game without our shell hooks) |
| `KPCBOT_GAME`, `KPCBOT_DLL` | Launcher: game folder and DLL path |

Hosting needs no `BindIP` setting: kpcbot turns the engine's bind to `255.255.255.255` into `0.0.0.0` ([dedicated.md](engine/dedicated.md#binding-both-hosts)).
