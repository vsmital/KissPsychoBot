# M2 puppet bot: results (2026-12-10)

Build `kpc-3a03f879`, dedicated server (`server.dll`), PM01. Runs in `out/runs/` (gitignored), named below. Console: `bot add <name>`, `bot list`, `bot kick` (all bots), `bot status`.

| Lot | Result |
|---|---|
| P1 | Engine client records, the `ServerDE` table and the game's player side mapped ([clients.md](../../engine/clients.md), [serverde.md](../../engine/serverde.md), [players.md](../../engine/players.md)); everything the bot code uses is confirmed by runs in [symbols.md](../../engine/symbols.md). Pass. |
| P2 | Virtual client (`CreateClient` with no connection) chosen over a synthetic `HCLIENT` ([bot contract](../../contracts/bot_contracts.md)). The bot is admitted, the game creates its `CPlayerObj`, and after our `MID_PLAYER_MULTIPLAYER_INIT` it spawns at a start point exactly as a human (runs `bot-admit`, `bot-init`). A client joining the server shows "Gene, No Title, joined the game." and "Paul, No Title, joined the game." (run `p2-scoreboard`, screenshot kept). Pass on the dedicated server. |
| P3 | Movement through `MID_PLAYER_POSITION` with client-side gravity: the bot drops to the floor and walks, walls stop it (run `bot-move`); a joining client sees it walk and turn (run `p3-near2`, screenshots kept). Aim through `MID_PLAYER_UPDATE`. Firing through `MID_WEAPON_ATTACK` (Thornblade): the bot killed the joining human player; the control run with the bot equally close but not attacking left the human at 100 health (runs `p3-attack2`, `p3-control`). Weapon switching (`MID_WEAPON_SELECT`) not yet sent. Pass. |
| P4 | Dead bots respawn by answering Fire through the wrapped `IsCommandOn` (`p4-respawn`). Frags are the game's own: telefrag and weapon kills +1, suicide −1 (`p4-duel3`, `p4-duel5`). `bot kick` removes bots from a running world through the engine (`OnRemoveClient` logged) and new bots join afterwards (`p4-kick`). A human fragging a bot was not played (needs someone at the client); the reverse is shown in P3. Pass, with that gap. |

## Findings

- A bot's file-list handshake: the engine holds new clients until they acknowledge the server's file list (one file pending on PM01). Local clients skip it; a bot is local only until it is in the world.
- The game takes every player position from its client (`MID_PLAYER_POSITION`): no server-side player movement exists, so all bot movement (gravity, steps, jumps) is ours. The game corrects a client only when the moved position differs a lot from the requested one.
- Two bots added in the same tick spawn on the same start point and telefrag; the respawn search finds a free spot.
- One spot on PM01 near (-2673 222 1090) kills a player about 3 s after arrival (suicide, −1 frag): a hazard volume, to be avoided by navigation.
- Test switches added: `KPCBOT_DUMP`, `KPCBOT_MSGTRACE`, `KPCBOT_TESTSPOT`, `KPCBOT_TESTTURN`, `KPCBOT_TESTATTACK`, and `wait` in `KPCBOT_EXEC` ([testing.md](../../testing.md)).

## Open

- Bots on the in-game host (`client.exe` has the server code at other addresses; bots are disabled there for now).
- Weapon switching and ranged weapons; picking up items (M4).
- Bot movement is a straight-line walker; navigation is M3.
