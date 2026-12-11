# Roadmap

Only the user accepts a milestone. A lot is done when its check has run, not when it compiles.

| Milestone | Scope | State |
|---|---|---|
| M0 | Reconnaissance, repository, tools, docs | Done ([report](implementation/reports/m0_recon.md)), awaiting acceptance |
| M1 | Loader: launcher, injection into `client.exe` and `Dedicated.exe`, build check, shell table hook, our log and console command | Done, awaiting acceptance ([report](implementation/reports/m1_loader.md)) |
| M2 | Puppet bot: a real `CPlayerObj` driven by our code, seen by other clients | Done, awaiting acceptance ([report](implementation/reports/m2_puppet.md); in-game host: [report](implementation/reports/m6_ingame_host.md)) |
| M3 | Navigation: graph generated per map, routes followed by the bot | Done, awaiting acceptance ([report](implementation/reports/m3_navigation.md)); graph cache done; the DM maps have no movers (PM02's doors are skybox scenery); grapples used; no DM water deep enough to swim |
| M4 | Deathmatch brain: sight, aim, fire, weapon choice, items, respawn, skill | Done, awaiting acceptance ([report](implementation/reports/m4_m5_brain.md)) |
| M5 | Teamplay and Conquer | Done, awaiting acceptance ([report](implementation/reports/m4_m5_brain.md)) |
| M6 | Release: README, host options, packaging | Done except the psycho.exe launch by hand, awaiting acceptance ([report](implementation/reports/m6_ingame_host.md#release)) |

## M1 loader

| Lot | Scope | Check |
|---|---|---|
| L1 | CMake/MSVC x86 project: `kpcbot.dll`, `kpcbot-launch.exe` | Both build with `tools\build.cmd` |
| L2 | Launch `Dedicated.exe` and `client.exe` suspended, inject, resume ([open questions](contracts/loader_contracts.md#open-questions) 1-2) | Our log shows attach in both processes; the game runs unchanged |
| L3 | Build check: SHA-256 of `object.lto` and `server.dll`; unknown builds stay inert | Known build accepted; a renamed copy with one byte changed refused |
| L4 | Catch `object.lto` loading, wrap `CreateServerShell`, swap the shell's `Update` entry | A log line per server update on a dedicated server and on an in-game host |
| L5 | A `bot` console command through the engine | Typed in the dedicated console and the in-game console, output shown there |

## M2 puppet bot

| Lot | Scope | Check |
|---|---|---|
| P1 | Map KPC's 18 shell callbacks and the `ServerDE` table (client enumeration, object creation, messages, console) | Confirmed entries in `engine/symbols.md`, a new `engine/clients.md` |
| P2 | Spike: virtual client in `server.dll` vs synthetic `HCLIENT` ([bot contract](contracts/bot_contracts.md)); a bot joins | Bot listed on the scoreboard of a client joining the dedicated server |
| P3 | Move (engine collision), turn, fire, switch weapons from code | Bot walks a circle and fires; a joining client sees it |
| P4 | Die, respawn, score | A human frags the bot and the bot frags back; both counted |

## M3 navigation

| Lot | Scope | Check |
|---|---|---|
| N1 | World geometry: polygons through the engine at runtime, or the `.DAT` reader (version-aware fork of OpenBlood2's) | Walkable polygon count and bounds per DM map |
| N2 | Port OpenBlood2's navigation graph and A* with an engine-collision sweep; seed at start points, pickups, teleporters | Graph built for PM01-PM10, deterministic, cached |
| N3 | Steering and unstuck along a route | Bot reaches a given point across PM01 |
| N4 | Roaming | 4 bots, each map 5 minutes, no bot stuck more than 10 s |
| N5 | Jumps, drops, lifts, teleporters | Stuck time per map recorded; every map's main areas reached |

## M4 deathmatch brain

| Lot | Scope | Check |
|---|---|---|
| D1 | Sight: enemies through an engine ray test | Log lists visible enemies; walls hide them |
| D2 | Aim and fire with reaction, turn rate, spread and projectile lead | Two bots damage each other |
| D3 | Fight or roam, chase the last seen enemy, respawn | 5-minute match: frags on both sides, no idle bot |
| D4 | Weapon choice by range and ammo (`EXTERNAL_DATA.TXT`) | Bots use more than their starting weapon |
| D5 | Items and power-ups by need | Bots pick up health, armour and weapons |
| D6 | Skill 1-5 and `kpcbot.ini` | Skill 1 and 5 measurably differ in accuracy |
| D7 | Combat movement: strafe, jump, keep range | Observed in a match |

## M5 teamplay and Conquer

Teams from the game's own assignment, friendly-fire avoidance, regrouping; Conquer scoring goals. Check: a team match with bots on both sides on a dedicated server.

## M6 release

README, `+bots N` / `+bot_skill` on the command line (done for both hosts 2026-12-11, with bots on the in-game host: [report](implementation/reports/m6_ingame_host.md)), packaging of launcher and DLL (`tools\package.ps1`). Check: a fresh install played from the README alone.
