# Testing

Runtime tests run against the real game through `build/kpcbot-launch.exe` (from M1), usually by the `game-runner` agent.

## Safety

- LAN or loopback only. `Dedicated.exe` always gets `-nogamespy`; never join or host a public server.
- Nothing is written into `D:\games\Kiss - Psycho Circus`. Server settings come from the command line (`+var value`) or a config under `out/`, passed with `-exec`.
- Close the game by process id after each run; copy logs to `out/runs/<yyyymmdd-hhmmss>-<scenario>/`.

## Test beds

| Bed | How | Use |
|---|---|---|
| Dedicated server | `Dedicated.exe -nogamespy -logfile`, then `start worlds/deathmatch/PM01` | Loader, bots without a renderer, long soak runs |
| In-game host | `client.exe` (psycho.exe's launcher passes its command line), Host from the menu | Bots seen by the host player |
| Host + client | dedicated server plus one `client.exe` joining on loopback (port 42972) | What a remote player sees |
