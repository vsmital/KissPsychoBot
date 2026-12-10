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

## Open questions

1. Do the DM worlds carry AI `NodeLink`/`NodeVolume` objects that could seed navigation?
2. What are KPC's three extra server shell callbacks (18 vs Blood 2's 15)?
3. Which `ServerDE` entries exist for client enumeration and creation (`GetNextClient`, `GetClientName`, `SetClientUserData`, ...) in KPC's larger table?
