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
- **Bots talk like clients.** Every action is the message a real client sends (recorded from one), read by the game's own `OnMessage` through a message reader of ours with the engine reader's layout: `MID_PLAYER_MULTIPLAYER_INIT`, `0x15`, `MID_WEAPON_SELECTREADY` after entering; `MID_PLAYER_POSITION` (the client is authoritative for its position; the game moves the object through the engine's collision) and `MID_PLAYER_UPDATE` for aim, both 30 times a second; `MID_WEAPON_ATTACK` per shot. Our movement runs client-side physics (gravity, ground from the engine's resulting position).
- **Commands through the engine's query.** The game asks `ServerDE` `IsCommandOn(hClient, cmd)` for Fire/Use (respawn, animation) and the movement commands (body animation, [players.md](../engine/players.md#body-animation-0xef820-every-update)); we wrap that pointer and answer for bot clients only: Fire while dead (respawn), for 0.3 s from each shot and all through a held weapon's attack (the torso's Attack animation); while it moves faster than 40 units/s horizontally, Forward, Backward, StrafeLeft and StrafeRight by its movement relative to its yaw (forward (sin, cos), right (cos, −sin); a diagonal holds two). Every one gives Run (there are no strafe or backpedal animations), so the direction is for correctness, not looks; checked 2026-12-11: the server's command bits followed the bots' strafe side with no swap. Nothing else (bots never walk; crouch comes from the position message).
- **Dedicated server first.** `client.exe` has the server built in at other addresses; bots there are a later lot (done 2026-12-11, below).

## Decisions from M3 (2026-12-10)

- **The world comes from its file.** The navigation reads the world `.DAT` (v127, [world.md](../engine/world.md)) from the game's own resource sources in `-rez` order (later ones win, as in the game), not the server's in-memory BSP: same data, no ABI. The main BSP's solid polygons whose clip mask blocks a default mover are the collision; world models (doors, lifts, brushes) are not in it yet.
- **One graph per world, built on a worker thread** when the dedicated console prints `Loaded world:` (the only world-name source mapped so far); bots roam only once it is ready. Graph build is the OpenBlood2 generator unchanged (`src/nav/`), agent = the player body plus half a unit, step 23, jump from `MID_PHYSICS_UPDATE` values (run 400, jump 380, gravity 1200; [movement.md](../engine/movement.md)). No cache yet: the slowest map (PM08) takes 8.5 s in the background.
- **Bots move with the client's physics against the same collision** (slide, step up, stick to ground, ground/air acceleration 10/2.5), and send the result in `MID_PLAYER_POSITION` with flag 0x20 only when standing and flag 8 after a forced position; when the server's position differs, the bot takes the server's.
- **Stuck is time since the last route node reached**: jump after 1.5 s without a new best distance, replan from 3.5 s, reported at 10 s.

## Decisions from M4 and M5 (2026-12-11)

- **Brain from OpenBlood2's maths, rebound to KPC data** (`brain.cpp`): skill table and ini, weapon scores by range band and ammo from the inventory list ([weapons.md](../engine/weapons.md)). A weapon is never fired beyond its reach. Held weapons (Draco, Twister): one `0x31` starts, `0x32` stops once the target has left the weapon's cone or reach for 0.3 s (Twister bots close in); Galaxion sends its aflags 0x20 vectors, aimed at the floor just under the enemy's feet, and fires only when a sweep of the shot (our world collision, 4000) lands on a floor (normal y > 0.7) within 150 of the enemy and over 500 from the bot: its vortex stands on the hit surface along the normal and hurts the shooter too ([weapons.md](../engine/weapons.md)). Splash and vortex weapons (Windblade, Galaxion) are never fired inside their near distance (Galaxion 500). Stargaze: 1.2 s after its shot the bot sends `MID_UFLAG2_WP_TRIGGER` (0x6e) for every living player within 2100, as the game's client does when its star effect ends (without it the server never deals the damage); used 250-1100.
- **Spectators (opt-in).** With `spectators = 1` (or `+bot_spectators 1`) kpcbot clears the `spectator` console command's flags when the server shell is created (only if they read the expected 3), so any client may use the game's own spectator mode; bots never pick, and forget, a player whose object is not solid. Off by default: on a public server it lets anyone fly through walls.
- **Aim error makes misses.** The bot aims at the target plus its skill's aim error and fires once its view is within the fire cone of that intended aim (the cone is not measured to the true target, which would keep only shots with a small error). Held weapons start within their own wider cone of the true target.
- **Rapid fire is sprayed.** A weapon with refire under 0.2 s and one ammo per shot (the Zero Cannon) fires a 0.5-1 s burst from its first aimed shot, with the fire cone 0.2 rad wider while the burst lasts, as a player holding the trigger.
- **Sight is a clear line from eye to eye** in our own collision, within the skill's range and a 1.4 rad field (any direction once fighting). `MID_PLAYER_UPDATE` carries the bot's view pitch (negative = up) and its eye as the camera position, which aim melee, Twister and Draco ([movement.md](../engine/movement.md)).
- **An enemy out of reach is chased along the graph**, the same route following as roaming; in reach the bot keeps the weapon's distance band and strafes by agility.
- **No step into a fall**: a standing bot does not move where no floor lies within 500 units below (fall damage starts at 510), unless it follows a graph drop or jump link.
- **Teams**: the bot picks the emptiest of the first `teams` teams in the init message (the game assigns none); teammates are not enemies; with teamplay 2 (penalised team kills) a teammate within 60 units of the line of fire holds fire. Conquer has no objectives: bots prefer the frag leader (worth 3).

## Decisions from the open points (2026-12-11)

- **Characters by bot slot** (client data +0: 0, 1, 2, 3 in turn), so bots cover all four characters, their melee weapons and their character weapons; character weapon pickups are valued only for their character. Not configurable yet.
- **Graph cache** in `%LOCALAPPDATA%\kpcbot\nav\<key>.nav`, the key being OpenBlood2's hash of every generator input (world triangles, agent, limits, generator version): a changed world or agent never reuses a stale file. A load takes 0.02-0.03 s instead of 1-8 s.
- **Solid models block the graph**: `CModel`/`CModelDeco` with `solid` are not in the collision; links into nodes within 28 x scale + 20 units of one are blocked for routing, items on or beside one are skipped. The model's real size is not mapped.
- **No route is reported** (`IDLE` in the log after 3 s, every 10 s) and resolved: a bot off the graph's cells takes the closest node in sight within 600 units, a bot in a small component roams inside it.

## Decisions on grapples and water (2026-12-11)

- **Grapple links** are runtime graph links (kind `Lift`; the DM maps have no lifts) from a node whose eye sees a grapple point within 4000 units to the node under the spot where the pull ends (75 short of the point, or within 100 when blocked), when the drop from there is under 450 units below the take-off (no fall damage). Between components a link is kept only if its target leads to the largest component (escapes, never pits); inside a component only if the walking route costs over twice the link (shortcuts). Per point: at most 6 links into each other component (of the 6 nearest candidates) and 4 shortcuts inside a component (of the 40 nearest); 1024 links per map (`nav.cpp`).
- **A bot grapples like the client** ([items.md](../engine/items.md#grapple)): Scourge in hand with 3 ammo, pull straight at the point from 800 to 1600 units/s with gravity off, let go at 75 units (it never holds fire to hang), fall to the link's end with air control. A bot without the Scourge never routes over a grapple link. Now and then (15 % of roaming goals, `KPCBOT_GRAPPLEGOAL`) a bot with a Scourge heads across a grapple link of its component. No grapple while an enemy is in view; a chase out of sight follows routes, grapple links included. **No hanging at grapple points** (decided 2026-12-11): a hang needs the Scourge in hand with fire held and ends on a weapon switch ([items.md](../engine/items.md#grapple)), so a hanging bot could not use its other weapons and would be a still target.
- **No swimming**: the client swims only from depth level 3 (37 units of water); the only DM water (PM07, 36 deep) is waded on foot, and no DM map has hazard liquids ([movement.md](../engine/movement.md#containers-and-swimming-all-candidate)).

## Open questions

1. Do the DM worlds carry AI `NodeLink`/`NodeVolume` objects that could seed navigation?
2. What are KPC's three extra server shell callbacks (18 vs Blood 2's 15)?
3. The engine's step height and terminal velocity (in `client.exe`, not `cshell.dll`); bots assume step 23 (half the body height) and fall at most 2000.
4. Characters differ in strength through their melee weapons (game data): Celestial (Twister) and Beast King (BeastClaws) bots score below Starbearer (Thornblade) and Demon (Punisher) bots. Settled 2026-12-11 as a setting, not a play change: `characters=` / `+bot_characters` / `bot add … [character]` choose them; the default stays all four in turn ([report](../implementation/reports/m4_m5_brain.md#characters-2026-12-11)).

## Decisions for the in-game host (2026-12-11)

- **One bot code, two server copies.** The bot code keys the server code by module hash: `server.dll` (Dedicated.exe) or `client.exe` itself, each with its own `g_pServerMgr`, `CreateClient` and `RemoveClient`; record, packet and shell layouts are the same ([clients.md](../engine/clients.md)).
- **The world name comes from the server manager** (`[[g_pServerMgr+0x1a4]]+0x16`), read at the shell's `PostStartWorld` in both hosts; the dedicated console line is no longer used.
- **Bots are added by count when a multiplayer world starts**: `+bots N` and `+bot_skill N` on the game's command line, or `bots=N` in the ini; bots already in stay across worlds, missing ones are added up to N. Single player (game type 0) gets none.
- **A new world resets the bots** (at `PostStartWorld`): each keeps its client, name, skill and character and drops its player, enemy, route and item state; it sends nothing until `OnClientEnterWorld` gives it the new player ([clients.md](../engine/clients.md), world change).
- **Hosting from the menu is the player's**; tests host through a test switch (`KPCBOT_HOST`) that makes the Host Game screen's own `StartGame` call.
