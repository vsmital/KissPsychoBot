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

- A world change on the in-game host with bots in (the dedicated server keeps them across worlds).
