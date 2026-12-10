# Bots

## Decisions (2026-12-10)

- **A bot is a real player object created by the game's own code** (`CPlayerObj`), so scoring, respawn, frags and replication to other clients stay the game's. We never write object fields to fake game state.
- **How it joins is decided by the M2 spike**, in this order:
  1. a virtual client in `server.dll` (an engine client record without a connection), so the game's `OnAddClient`/`OnClientEnterWorld` run unchanged;
  2. a synthetic `HCLIENT` passed to the game's `OnClientEnterWorld`, guarding engine calls that dereference it.
- **Control goes through what a client would send.** LithTech 1.x movement is client-authoritative (`MID_PLAYER_UPDATE`), so the bot moves its object through the engine's own collision (`MoveObject`) and fires and switches weapons through the game's message or command entry points.
- **Navigation is generated per map at load**, no shipped files: world polygons from the engine (or the `.DAT` world), graph and A* ported from OpenBlood2 `src/engine/navigation.{h,cpp}`, edges proven by the engine's collision. Cached under `%LOCALAPPDATA%\kpcbot\nav\`.
- **Fair senses.** Bots see enemies only along a clear line of sight (engine ray test) and know only what a player's HUD shows.
- **Deathmatch first**, then teamplay and Conquer. Bots run on the host (listen or dedicated) only.
- **Skill 1-5**, tunable in `%LOCALAPPDATA%\kpcbot\kpcbot.ini`; brain maths ported from OpenBlood2 `src/server/bot_brain.{h,cpp}`.

## Decisions from the M2 spike (2026-12-10)

- **A bot is a virtual engine client** ([clients.md](../engine/clients.md)): `server.dll`'s own `CreateClient` with no connection, so `OnAddClient`, `OnClientEnterWorld`, scoreboard and replication are the engine's and the game's. Every engine use of the connection is null-checked. A bot carries the hello flag and, until it is in the world, the local flag (the engine's admission skips the file-list handshake for local clients); the game reads the flags only to add a single-player bit. A synthetic `HCLIENT` handed to the game alone was rejected: the engine walks its own client list.
- **Bots talk like clients.** Every action is the message a real client sends (recorded from one), read by the game's own `OnMessage` through a message reader of ours with the engine reader's layout: `MID_PLAYER_MULTIPLAYER_INIT`, `0x15`, `MID_WEAPON_SELECTREADY` after entering; `MID_PLAYER_POSITION` (the client is authoritative for its position; the game moves the object through the engine's collision) and `MID_PLAYER_UPDATE` for aim; `MID_WEAPON_ATTACK` per shot. Our movement runs client-side physics (gravity, ground from the engine's resulting position).
- **Commands through the engine's query.** The game asks `ServerDE` `IsCommandOn(hClient, cmd)` for Fire/Use (respawn, animation); we wrap that pointer and answer for bot clients only.
- **Dedicated server first.** `client.exe` has the server built in at other addresses; bots there are a later lot.

## Open questions

1. Do the DM worlds carry AI `NodeLink`/`NodeVolume` objects that could seed navigation?
2. What are KPC's three extra server shell callbacks (18 vs Blood 2's 15)?
3. The client-side physics of a bot (step height, jump, crouch, fall damage) must match the game client's (`cshell.dll`) closely enough that the server does not correct it: map it for M3.
