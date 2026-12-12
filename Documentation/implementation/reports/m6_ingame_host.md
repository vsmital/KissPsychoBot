# Bots on the in-game host (2026-12-11)

## What changed

- `client.exe` carries its own copy of the server code. Its `g_pServerMgr` (`0xacc6c`), `CreateClient` (`0x546e0`) and `RemoveClient` (`0x550b0`) sit beside `server.dll`'s in a table keyed by module hash; the record, packet and shell layouts are the same ([clients.md](../../engine/clients.md)).
- The world name for navigation comes from the server manager at `PostStartWorld`, in both hosts.
- `+bots N` / `+bot_skill N` (command line) and `bots=N` (ini) add bots when a multiplayer world starts.
- Test switch `KPCBOT_HOST`: `client.exe` hosts without the menu, through the Host Game screen's own sequence (cshell.dll, [dedicated.md](../../engine/dedicated.md#scripted-host-without-the-screen-candidate-static-analysis-2026-12-11)); `+c_DisableMovies 1` skips the intro movies (shell state 3) so the menu (state 2) comes up.

## Runs

| Run | Result |
|---|---|
| Dedicated, PM01, `+bots 3 +bot_skill 4` | 3 bots join at skill 4 on world start, score |
| Dedicated, PM03, `+bots 2` | world name from the server manager (`worlds/deathmatch/PM03`), cached graph loaded, bots score |
| client.exe `+runworld PM01 +bots 3` (also with `+gametype 1`) | single player (game type 0): world name and graph found, no bots added, as designed |
| client.exe `KPCBOT_HOST`, first try | access violation in `WriteToMessageFloat` called from kpcbot: `ClientDE+4` is the table's own slot, not a vtable slot (fixed) |
| client.exe `KPCBOT_HOST`, `+bots 2`, `KPCBOT_CEXEC` (in-game console) | `bot add Zed 5`, `bot list`, `bot kick` (3 removed via client.exe `RemoveClient`; "Gene, No Title, left the game" on screen), `bot add Kim`; no crash |
| client.exe `KPCBOT_HOST`, `KPCBOT_SPECTATE=1`, `+bots 6`, 75 s | 57 frags, no crash; the host player stays up (bots ignore it, it respawns at once when killed by splash). Bot models seen: running, aiming, gibbed, with shot trails (crop kept outside git, `out/view-0-zoom.png`) |
| client.exe `KPCBOT_HOST=worlds/deathmatch/PM01`, `+bots 3`, 75 s | `StartGame` returns 0, shell state 2 → 5 → 1; 3 bots join (characters 0-2), 20 frags, 0 STUCK, no crash; screenshot: kill feed "Gene killed Paul", bots on the scoreboard |

## World change

No world change with bots had been run on either host. On the in-game host (`KPCBOT_HOST` with PM01;PM02, `+c_FragLimit 5`) the level ended, PM02 loaded, the bots rejoined and the game crashed on the first one's `MID_PLAYER_MULTIPLAYER_INIT` (access violation in the weapon cleanup `object.lto` `0xf4ba0`/`0x5fc10`, later runs in the heap). The dedicated server survived the same change by luck. Cause: between `PostStartWorld` and `OnClientEnterWorld` the bots kept sending movement messages for their old, freed players. Two guesses were tried and dropped (a 0.5 s delay before the join replies; waiting for other clients still loading: every client was already in the world). Fix: bots are reset at `PostStartWorld` and silent until re-entered.

| Run | Result |
|---|---|
| client.exe PM01;PM02, frag limit 5, `+bots 3`, 180 s | PM01 → PM02 → PM01 → PM02, bots rejoin each time, 35 frags, no crash |
| Dedicated, `start` PM01, PM02, PM03 at 15-20 s | bots rejoin each world and score (4, 2, 12 frags) |
| Dedicated, `"fraglimit" "3"` in the `-exec` file, 4 bots, 90 s | "hit the frag limit" five times: PM01, PM01, PM02, PM03, PM04 (the map list after the first start), bots rejoin each |

`+fraglimit 3` on the dedicated command line did nothing: `Dedicated.exe` drops `+` variables other than `+gamespy_port` ([dedicated.md](../../engine/dedicated.md)). The console (`fraglimit 3` before `start`) works as well as the file; the README says so.

## Character options on the in-game host (2026-12-11)

`KPCBOT_HOST` PM01, `+bots 3 +bot_characters demon,celestial`, then in the game console `bot add Kim 3 the beast king` and `bot add Zed 2 wizard`, 60 s: characters 3, 2, 3 with Punisher and Twister at spawn; Kim joined as character 1 with BeastClaws; `wizard` refused with the list of names; 21 frags, no crash. The ini key `characters` goes through the same settings code (checked on the dedicated server).

## Feedback from the first release (2026-12-11)

Bots seen from a client slid over the floor without leg movement. Every earlier check used logs and single screenshots, which cannot show it. The server picks body animation from the movement command bits, and kpcbot answered no movement command for bots (players.md, body animation). Fix: a moving bot answers the movement keys of its direction (Forward, Backward, StrafeLeft, StrafeRight; diagonals two). Checked with `run-pair.ps1`, `KPCBOT_SPECTATE`, `KPCBOT_TESTSPOT=near:400`, `KPCBOT_NOFIGHT` and a burst of 20 `capture-client.ps1 -Every 0` captures: bots run with a full stride and change pose frame to frame. A 90 s match logging the server's stored command bits (`player+0x134`) against each bot's intent: strafe right gave `0x200`, strafe left `0x400`, backing off `0x10`, never the opposite side.


## Spectators (2026-12-11)

`run-pair.ps1` with `KPCBOT_ARGS='+bot_spectators 1'`, the user's ini (4 bots) and `KPCBOT_CEXEC` typing `spectator` in the client; a temporary log sampled the human player every 2 s (object flags, health, bots targeting it).

- The server logged "console command `spectator` allowed"; after the client's `spectator` the player's flags went from `0x010d2c8f` to `0x010d0c8f` (solid bit off), and back when typed again.
- Spectator from 0.5 s to 60 s: health 100 throughout, no bot targeting it after the first 2 s; as a normal player afterwards: targeted in 11 of 27 samples, killed twice. The 2 s were a bot remembering its enemy; fixed (a spectating enemy is forgotten), rerun: 0 of 28 samples.
- In the rerun a bot respawned at the spawn point where the idle spectator floated and killed it (telefrag). The spectator respawned and stayed a spectator. README warns to move away from spawn points.
- In one run the spectator's position moved without scripted input, probably someone using the open game window; not explained by the log.
- Flying itself was not driven or watched in these runs.

## Attack animation (2026-12-12)

The user reported, with release v0.1.2, that bots run but never play an attack. The server picks the torso's Attack animation from the Fire command bit (players.md, body animation), and bots answered Fire only while dead. Fix: Fire is held 0.3 s from each shot and all through a held weapon's attack. 45 s match, 4 bots, PM01, temporary log: Fire answered 14.6 s, the server's bit set 14.7 s. Not yet watched on screen: captures from a spectating client showed the bots too rarely and too small to judge.

## Choppy bot matches (2026-12-12)

The user found bot matches choppy. `KPCBOT_PROFILE` on an in-game host, PM02, 4 bots (skill 1): about 57 server updates a second with and without bots; kpcbot 8 ms per second (worst tick 2 ms), the game's server Update 0.2 ms per second. Dedicated, PM02, 4 bots: kpcbot 14 ms per second (physics 7, fight 1.6, roam 1.2, position messages 1.7, A* 0.3; worst tick 1.5 ms). So kpcbot does not cost frame rate.

What did look choppy by the numbers: bots sent their view angles (`MID_PLAYER_UPDATE`, which turns the body) every 0.08 s, a client every frame. Now with every position message (30 Hz). Same match, temporary log: yaw per message 0.04 rad on average, at most 0.08-0.18, where the old rate gave 0.07-0.12 on average and up to 0.26. Not yet judged on screen.

## Frame pacing (2026-12-12)

The user found the whole game choppy (and the menu distorted). `KPCBOT_FRAMES` on an in-game host, PM02, the user's settings (windowed 1920, DDrawCompat 0.3.2 from the Win10 patch), display 60 Hz: 57 fps with and without bots, frame gaps 17-19 ms, at most 2 over 50 ms a minute. Cause: the engine's `MaxFPS 60` limiter overshoots ([dedicated.md](../../engine/dedicated.md#clientexe)), so on a 60 Hz display a frame repeats about 3 times a second. `MaxFPS 62` gave 60.0 fps with the same steady gaps. Menu distortion not examined.
## Release

- The launcher finds the game by `--game`, `KPCBOT_GAME`, its own folder, then the uninstall entry `Kiss - Psycho Circus` (`InstallLocation`, else the folder of `UninstallString`); no built-in path. Starting psycho.exe it passes its arguments to the DLL as `KPCBOT_ARGS`, so `+bots` reaches client.exe.
- `tools\package.ps1` zips `kpcbot-launch.exe`, `kpcbot.dll` (imports only system DLLs), README, LICENSE, NOTICE and `kpcbot.ini.example`.

| Run | Result |
|---|---|
| Dedicated without `--game` | game found through the uninstall entry (`D:\Games\Kiss - Psycho Circus`), `+bots 2 +bot_skill 5` |
| client.exe hosted PM02, `KPCBOT_ARGS='+bots 3 +bot_skill 2'` (no `+bots` on its command line) | 3 bots at skill 2 |
| Zip unpacked to `out\fresh`, example ini copied in place, `--dedicated -nogamespy +bot_skill 4`, PM04 | 4 bots (ini) at skill 4 (command line), 16 frags in 35 s |
| `out\fresh\kpcbot-launch.exe +bots 4`, psycho.exe Play, then in the game Game → Multiplayer → Host Game → Start (keyboard; the game holds the mouse) | client.exe states 3 → 2 → 5 → 1, PM01, 4 bots joined (characters 0-3), 19 frags, no crash: the README's first case works |

## Open

