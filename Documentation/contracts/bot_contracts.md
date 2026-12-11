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

## Decisions from M3 (2026-12-10)

- **The world comes from its file.** The navigation reads the world `.DAT` (v127, [world.md](../engine/world.md)) from the game's own resource sources in `-rez` order (later ones win, as in the game), not the server's in-memory BSP: same data, no ABI. The main BSP's solid polygons whose clip mask blocks a default mover are the collision; world models (doors, lifts, brushes) are not in it yet.
- **One graph per world, built on a worker thread** when the dedicated console prints `Loaded world:` (the only world-name source mapped so far); bots roam only once it is ready. Graph build is the OpenBlood2 generator unchanged (`src/nav/`), agent = the player body plus half a unit, step 23, jump from `MID_PHYSICS_UPDATE` values (run 400, jump 380, gravity 1200; [movement.md](../engine/movement.md)). No cache yet: the slowest map (PM08) takes 8.5 s in the background.
- **Bots move with the client's physics against the same collision** (slide, step up, stick to ground, ground/air acceleration 10/2.5), and send the result in `MID_PLAYER_POSITION` with flag 0x20 only when standing and flag 8 after a forced position; when the server's position differs, the bot takes the server's.
- **Stuck is time since the last route node reached**: jump after 1.5 s without a new best distance, replan from 3.5 s, reported at 10 s.

## Decisions from M4 and M5 (2026-12-11)

- **Brain from OpenBlood2's maths, rebound to KPC data** (`brain.cpp`): skill table and ini, weapon scores by range band and ammo from the inventory list ([weapons.md](../engine/weapons.md)). Held weapons (Twister, Draco) and Galaxion are not used yet. A weapon is never fired beyond its reach.
- **Sight is a clear line from eye to eye** in our own collision, within the skill's range and a 1.4 rad field (any direction once fighting). Pitch is sent as 0: its sign in `MID_PLAYER_UPDATE` is not mapped.
- **An enemy out of reach is chased along the graph**, the same route following as roaming; in reach the bot keeps the weapon's distance band and strafes by agility.
- **No step into a fall**: a standing bot does not move where no floor lies within 500 units below (fall damage starts at 510), unless it follows a graph drop or jump link.
- **Teams**: the bot picks the emptiest of the first `teams` teams in the init message (the game assigns none); teammates are not enemies; with teamplay 2 (penalised team kills) a teammate within 60 units of the line of fire holds fire. Conquer has no objectives: bots prefer the frag leader (worth 3).

## Open questions

1. Do the DM worlds carry AI `NodeLink`/`NodeVolume` objects that could seed navigation?
2. What are KPC's three extra server shell callbacks (18 vs Blood 2's 15)?
3. The engine's step height and terminal velocity (in `client.exe`, not `cshell.dll`); bots assume step 23 (half the body height) and fall at most 2000.
4. Links the graph does not generate: `jackInBoxItem_t` (likely jump pads), `ringGrapple_t`/`hookGrapple_t`, water (`CWater`), and moving world models (doors, lifts).
