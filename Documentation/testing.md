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
| In-game host | `tools\run-client.ps1` (`client.exe` windowed with `+runworld`), or `kpcbot-launch.exe` then Play in psycho.exe | Bots seen by the host player |
| Host + client | dedicated server plus one `client.exe` joining on loopback (port 42972) | What a remote player sees |

## Scripts

- `powershell -File tools\run-dedicated.ps1 -Name <scenario> -Seconds 30 [-GameArgs '-exec <cfg>']`: starts `Dedicated.exe -nogamespy` through the launcher, waits, stops it by pid and copies our log to `out/runs/`.
- `powershell -File tools\run-client.ps1 -Name <scenario> -Seconds 45 [-World worlds/deathmatch/PM01]`: the same for `client.exe` in a window. The game rewrites `autoexec.cfg` in its folder on exit; the script backs it up to `out/backup/` and restores it.

## Test switches (environment variables of the game process)

| Variable | Effect |
|---|---|
| `KPCBOT_EXEC` | Dedicated.exe: `;`-separated console lines run after `KPCBOT_EXEC_DELAY` ms (default 2000), e.g. `start worlds/deathmatch/PM01;bot status` |
| `KPCBOT_DEBUGLEVEL` | Dedicated.exe: engine debug level used while hosting instead of 0 |
| `KPCBOT_NETTRACE` | Log the engine's Winsock `WSAStartup`/`socket`/`bind`/`ioctlsocket` calls |
| `KPCBOT_NOSHELL` | Do not hook `server.dll` (checks the game without our shell hooks) |
| `KPCBOT_GAME`, `KPCBOT_DLL` | Launcher: game folder and DLL path |

Hosting needs no `BindIP` setting: kpcbot turns the engine's bind to `255.255.255.255` into `0.0.0.0` ([dedicated.md](engine/dedicated.md#binding-both-hosts)).
