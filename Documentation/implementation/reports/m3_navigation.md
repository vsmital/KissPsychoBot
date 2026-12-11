# M3 navigation: results (2026-12-10)

Build `kpc-3a03f879`, dedicated server, PM01..PM10. Runs in `out/runs/` (gitignored). Check tool: `tools/run-roam.ps1` (4 bots per map, `KPCBOT_NOFIGHT`), offline graph tool `kpcbot-nav.exe` ([testing.md](../../testing.md)).

| Lot | Result |
|---|---|
| N1 | World geometry from the world file: `.DAT` v127 reader (`src/nav/kpcworld.cpp`, [world.md](../../engine/world.md)) reads all ten DM worlds byte-exact, from the game's resource sources in `-rez` order (all ten come from `KPCPatch.rez`). Main BSP 1204..11924 polygons. Pass. |
| N2 | OpenBlood2's generator and A* (`src/nav/`, unchanged) with the player body (40x92x40, [movement.md](../../engine/movement.md)), step 23, jump 380, gravity 1200. Graphs per map: 1525..8299 nodes, 1.2..7.7 s on a worker thread when the world loads; 98 of 105 start points in the largest component with jumps on. No cache yet. Pass (cache open). |
| N3 | Bots run the client's physics against the same collision (slide, step, ground stick, air control) and follow A* routes; jump on jump edges; stuck = time since the last route node: jump at 1.5 s without progress, replan from 3.5 s avoiding the failed node, give way to players ahead (keep right; back off when stuck beside one). Pass. |
| N4 | Final check: 4 bots x 10 maps x 5 minutes, no STUCK report (no bot without a new route node for 10 s). Pass. |
| N5 | Jumps and drops: generated and used (bots jump on jump edges throughout). Lifts and teleporters: none of the DM maps has teleporters; `jackInBoxItem_t` is an inventory powerup, not a jump pad ([items.md](../../engine/items.md)). Moving world models (doors, lifts) and grapple points are not linked. Partial. |

## Roaming check history (4 bots, 5 minutes per map)

| Pass | Change | STUCK reports (>10 s) |
|---|---|---|
| 2 | stuck = no new best distance (oscillation counted as progress) | 3 (PM05, PM09, PM10) |
| 3 | stuck = time since the last node; replan avoiding the failed node | 4 (PM05, PM09 x2, PM10); PM03 not run (port still held) |
| 5 | give way to other players (the PM10 case: four bots head-on in a corridor, logged with the server correction and the nearest player at 40 units) | 0 on PM03, PM05, PM09, PM10 |
| final | the same code on all ten maps | 0 on every map; 34..97 goals per bot (PM06: one bot looped 5 minutes on a failing jump without a report, see below) |
| 6 | progress = a node not among the last 24 reached; a failed edge is blocked for that bot for 30 s, an unreachable item skipped for 20 s | 0 on PM06 (46..185 goals per bot) and PM01 |

## Findings

- A bot can fail the same graph link over and over while still reaching nodes (PM06, a jump at (1457 81 492)): only reaching new nodes counts as progress now, and the failed link is avoided.
- PM01 has bottomless pits: fighting bots that strafe or back off fell in (M4 diagnostics, 12 self-kills in 150 s). A bot on the ground no longer moves where no floor lies within 500 units below, nor jumps off the route without a landing; following a graph drop or jump link is exempt.
- The server accepts the client physics' positions; corrections appear only against other players (16 units, the body overlap).
- PM01 has a spot near (-2673 222 1090) that kills a player within 3 s (from M2); roaming bots died 0..7 times per map in 5 minutes before the pit guard (PM01 most, from its pits).

## Grapples and water (2026-12-11)

| Check | Result |
|---|---|
| Links (`nav:` log line) | PM01 1 point, 0 links; PM03 3 points, 4 shortcuts; PM06 4 points, 20 escapes and 3 shortcuts; PM08 11 points, 76 escapes; built in 0.05..0.92 s at each world load (not cached) |
| Use (`KPCBOT_GRAPPLEGOAL=60`, 3 minutes, 4 bots) | PM06: 8 grapples, 7 landed during the run, none blocked; e.g. from (-1043 46 -1022) pulled to (-1091 680 -1203) in 0.6 s, landed on the ledge at y 430. PM03: 2 of 2 (from y -82 to 358). No STUCK or IDLE report, no fall damage. PM08's links are escapes from small components where bots never were |
| Water | The only DM water (PM07 `CWater0`, (-32 -110 -560)..(1376 -74 368)) is 36 deep: below the client's swimming depth (level 3, 36.8), waded on foot. No hazard liquids on the DM maps |

A first rule (only links between components that can come back) left no link at all: every grapple link between components is one-way, a pit or an escape.

## Open

- Graph cache under `%LOCALAPPDATA%\kpcbot\nav\` (the build is fast enough not to block: it runs beside the game).
- Grapple points as a hang spot in fights; links within a component are limited to 4 per point.
- The engine's step height (23 assumed) and the world name from somewhere other than the dedicated console line.
