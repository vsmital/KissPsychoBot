# M1 loader: results (2026-12-10)

Build `kpc-3a03f879` ([binary.md](../../engine/binary.md)). Runs in `out/runs/` (gitignored), named below.

| Lot | Result |
|---|---|
| L1 | `tools\build.cmd` builds `build/kpcbot.dll` and `build/kpcbot-launch.exe` (MSVC 14.44 x86, `/W4 /WX`). Pass. |
| L2 | Injection works into `Dedicated.exe`, `client.exe` started directly, and `CLIENT.EXE` started by psycho.exe after Play (followed through its `CreateProcessA`). Pass. |
| L3 | Known `object.lto` accepted (`build 0`) in both hosts. Refusal tested 2026-12-11 from a copy of the server files in `out/sandbox` (`kpcbot-launch --game`, `-rez` to the game's REZ files): one byte changed at the end of `object.lto` → "unknown build … stays inert", shell not hooked, `bot add` refused ("game code not hooked"); the same for `server.dll` → "bots disabled", `bot add` refused ("server code build unknown"); the unchanged copy is accepted and a bot joins. Pass. |
| L4 | Shell table wrapped, `Update` logged. Dedicated: `PostStartWorld`, then about 623 ticks per 5 s (run `bindfix`). `client.exe` with `+runworld worlds/deathmatch/PM01`: `PostStartWorld`, `OnClientEnterWorld` for the local player, then 150-288 ticks per 5 s (run `client-runworld`). Pass. |
| L5 | `bot status` in the Dedicated.exe console prints our shell state there and in our log (run `badbuild`, which in fact loaded the stock `object.lto`). Pass for the dedicated server. In-game console (2026-12-11): `bot` registered in cshell's console (`[0x1c8de0]` vt+0x40), lines printed through `ClientDE+0x220`; on a hosted PM01 `bot list`, `bot add Zed 5`, `bot kick` (3 removed through client.exe's `RemoveClient`, the game shows "… left the game"), `bot add Kim` all work (run through `KPCBOT_CEXEC`). Pass. |

## Findings

- **Hosting failed on Windows 10 with stock settings** ("Failed to host game."): the empty `BindIP` makes the engine bind to `255.255.255.255`. Our `bind` hook now uses `0.0.0.0`; the dedicated server hosts with no config ([dedicated.md](../../engine/dedicated.md#binding-both-hosts)).
- `Dedicated.exe` accepts no console functions on its command line or in `-exec` files; `start` must be typed, so tests use `KPCBOT_EXEC`.
- psycho.exe's command line for `client.exe` is recorded; `+runworld` starts a world in the client without the menu.
- The `dt` passed to `Update` on the dedicated server sums to about 1.24× real time (6.2 s per 5 s). Not explained yet; to look at before bot movement uses `dt` (M2 P3).
- The game rewrites `autoexec.cfg` on exit; `run-client.ps1` restores it, and the file was checked identical after the runs.
