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

## Open

- Graph cache under `%LOCALAPPDATA%\kpcbot\nav\` (the build is fast enough not to block: it runs beside the game).
- Doors, lifts, other world models and grapple points as links; water.
- The engine's step height (23 assumed) and the world name from somewhere other than the dedicated console line.
