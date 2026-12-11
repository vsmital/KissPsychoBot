# Player movement

How the KPC client (`cshell.dll`) moves its player, which a bot must reproduce because the server takes every position from `MID_PLAYER_POSITION` ([players.md](players.md)). Build kpc-3a03f879; everything here is `candidate`. `CDE+x` = `g_pClientDE` (`cshell 0x1c8dfc`) member, `PHY+x` = client PhysicsLT (`cshell 0x1c8de4`) vtable slot, `MM+x` = field of the client move manager (`this` of the functions below). cshell.dll is not in the vendor Ghidra project; it was analysed in a scratch project.

## Body

| Item | Value | Evidence |
|---|---|---|
| Box min (both stances) | (-20, -46, -20) | object.lto `0x168660` (init `0xee750`); cshell `0x1c5d88` (init `0xba5d0`) |
| Box max standing | (20, 46, 20): 40 × 92 × 40 | object.lto `0x168650` (init `0xee780`); cshell `0x1c5d78` (init `0xba600`) |
| Box max crouched | (20, 14, 20): feet stay, top drops to +14 (height 60) | object.lto `0x168640` (init `0xee7b0`); cshell `0x1c5d68` (init `0xba630`) |
| Head point (server) | origin + (0, 34, 0) standing, (0, 8, 0) crouched | object.lto `0xf5440`: max.y − 12 / − 6 |
| Stand-up test | `PHY+0x58(pos, min, maxStanding)` == 0x40 → stay crouched | cshell `0xbe540` |

Dims are set as (min, max) pairs: server `SDE->0x108(hObj, min, max)` in `0xf2990`, client `PHY+0x2c(hObj, &min, &max, 0)` in `0xbc8b0`/`0xbe4f0`.

## Speeds (server → client, `MID_PHYSICS_UPDATE` 0x26 flag 0x10)

Server `0xf0030` writes 7 floats of the player (+0xa0..+0xb8) and the object's friction (`g_pPhysicsLT` vt+0); client `0xbd870` reads them.

| Server field | Client field | Default (.data) | EXTERNAL_DATA `[Player]` | Meaning |
|---|---|---|---|---|
| +0xa0 | MM+0x74 | 240 (`0x148900`) | AvatarWalkVel 200 (Elder 200) | walk speed |
| +0xa4 | MM+0x70 | 480 (`0x1488fc`) | AvatarRunVel 400 (Elder 520) | run speed |
| +0xa8 | MM+0x6c | 175 (`0x148904`) | — | swim speed |
| +0xac | MM+0x64 | 339 (`0x1488f8`) | AvatarJumpVel 380 (Elder 479.5) | jump velocity |
| +0xb0 | MM+0x7c, MM+0x84 | 1.0 (`0x14890c`) | — | move multiplier |
| +0xb4 | MM+0x80 | 10.0 (`0x148908`) | — | acceleration |
| +0xb8 | MM+0x68 | 1.0 (`0x148910`) | — | jump multiplier |
| friction | `PHY+4` SetFriction | object's coefficient | — | engine friction (value open) |

`0xf58c0` (from the shell ctor `0xfd040`) loads the `[Player]` keys over the defaults. `0xf22e0` picks Elder jump with item 0x28 and Elder run/walk with item 0x29 (bits 27/28 of player +0x260, `0xf25f0`), else Avatar. A plain bot: run 400, walk 200, jump 380. Flag 4 of the same message sends the global force (gravity, `SetGlobalForce(0,-1200,0)`).

## Client move loop (`0xbcf40`, once per frame)

1. `dt = CDE+0x214` frame time, capped at 0.1 → MM+0xa8; MM+0xac = time.
2. `0xbaa80` control bits MM+0x44 (previous frame → MM+0x48): 1 walk (uses walk speed; key/AlwaysRun mapping open), 2 crouch, 4 jump, 8 forward, 0x10 back, 0x200 strafe right, 0x400 strafe left.
3. `0xbe590` crouch state MM+0x1d0, dims `0xbc8b0`.
4. `0xbc560` velocity update on `PHY+0x10` GetVelocity, ends with `PHY+0x14` SetVelocity: containers `0xbb950`, then ladder `0xbc230`, liquid `0xbc2c0` or ground/air `0xbc3c0`; container currents `0xbba20`.
5. `0xbcde0` stop: on ground, no move/jump bits → horizontal speed −= 2·run·dt (800/s²), to 0.
6. `0xbca10` `PHY+0x5c` UpdateMovement(hObj, dt) → offset; if |offset|² > 0.01: `PHY+0x40` MoveObject(hObj, pos+offset, 0). The engine applies gravity, friction and stair-stepping (object created in `0xbd230` with flags `0xe208a` = SOLID|GRAVITY|STAIRSTEP|MODELKEYS|…, by SDK values).
7. `0xbad10` on-ground, then `0xbcb80` sends `MID_PLAYER_POSITION`.

### Ground/air step (`0xbc3c0`)

| Rule | Value | Evidence |
|---|---|---|
| Wish speed MM+0x88 | run; walk if bit 1; crouched: run·0.5 / walk·0.75; ladder: ·0.75 | `0xbafd0`; 0.5 `0xfd204`, 0.75 `0xfdc3c` |
| Friction | 3-D speed −= \|g.y\|·0.25·dt (300/s² with g −1200), every frame, also in air | `0xbbb00(vel, 0.5)`: g.y·0.5·dt·0.5, g from `PHY+0x4c` |
| Accelerate (Quake style) | add = min(wish − v·dir, wish·dt·a); a = 1.0·10 = 10 on ground, ·0.25 in air | `0xbbbd0`; 0.25 `0xfd4a0` |
| Jump | on ground, bit 4 set and not set last frame, player state 1: v.y += 1.0·jumpVel | `0xbc4b8`–`0xbc502`; plays `playerjump*.wav` |
| On ground (MM+0x54) | `PHY+0x44` GetStandingOn has an object and normal.y ≥ 0.76 | `0xbad10`; 0.76 double `0xff660` |
| Steep slope | normal.y < 0.76: v += dt·(−1200)·(slope tangent), not on ground | `0xbad10`; −1200 `0xff65c` |
| Spectator/fly (MM+0x60) | run·1.5, accel 50; with bit 1: ·4, accel 400 | `0xbafd0`; `0xfd244`, `0xfd800`, `0xff670`, `0xff140` |
| Terminal velocity | none in cshell; engine side open | — |
| Step height | engine (`FLAG_STAIRSTEP` in MoveObject, client.exe); value open | — |

## `MID_PLAYER_POSITION` as the client sends it (`0xbcb80`)

| Field | Source |
|---|---|
| Rate | each frame adds dt; sends when sum ≥ 1/rate. rate = console `UpdateRate` (default.cfg 30) unless game mode 4/5 (then 100) (`0xcab80`); `CDE+0xb8` SendToServer(msg, 0) |
| byte moveCode | MM+0x28 (from `MID_PLAYER_SERVER_FORCE_POS`) |
| vector pos | `CDE+0x268` GetObjectPos after this frame's MoveObject |
| 3 × word vel | `PHY+0x10` GetVelocity, truncated to short (`_ftol` `0xe5558`); the engine's velocity after the move (gravity included) |
| flags 1 / 2 | client object flags 0x2000 (SOLID) / 0x200000 (GOTHRUWORLD) (`0xdab60`) |
| flags 4 | `CDE+0x2a8` client flags & 1; the server ignores it |
| flags 8 | one-shot after a client-side teleport (`0xbcb50`, `0xbcad0` set MM+0x1c4) |
| flags 0x10 | crouched (MM+0x1d0) |
| flags 0x20 | on ground (MM+0x54, from step 7) |

## View angles (`MID_PLAYER_UPDATE` 0x11)

Client `0xc8650` (once per frame) sends float 1 = pitch, float 2 = yaw, then the compressed camera position (`0xcd8f0`, shell +0x64). Server `0xeef90` stores them as player +0xf8 (pitch), +0xfc (yaw), +0x104 (position), builds +0x110 = Euler(pitch, yaw, 0) and sets the object rotation to Euler(0, yaw, 0).

| Rule | Value | Evidence |
|---|---|---|
| Order | pitch first, yaw second | `0xc876f` writes `[0x1d8a08]`, `0xc8780` `[0x1d8a04]`; `0xe4d50` copies those; `0xc86a8` `CDE+0x98` Euler(0, `[0x1d8a04]`, 0) = yaw-only rotation |
| Units | radians | yaw wrapped with 2π (`0xe4c97`·`0xfde10` = 1/2π, `0xfde08` = 2π); pitch clamp 1.5508 (`0x1007b0`, write `0x3fc6807f` at `0xe4ce2`); server `0xf27b0` packs yaw (yaw+π) mod 2π ·255/2π, `0xf2770` pitch ·127/(π/2) (`0x11f03c` = 80.85) |
| Sign | **negative = look up, positive = look down** | `0xbaa80`: LookUp (cmd 22) → bit 0x4000, LookDown (23) → 0x8000; `0xe4c19`: 0x4000 subtracts 1.5708·dt from the pitch delta, `0xe4c30`: 0x8000 adds it |
| Range | ±1.5508 (≈ ±88.9°) on the client when byte `0x1247d4` == 1 (set by `0xe4810`), else wrapped mod 2π | `0xe4ce2` writes `0x3fc6807f`, `0xe4d03` `0xbfc6807f`; `0xe4d11` wrap; the server does not clamp |
| Yaw | LithTech: 0 = +Z; Left (cmd 20, bit 0x20) decreases yaw | `0xe4aac` `fchs` for 0x20 |

Server readers: +0xf8/+0xfc only by `UpdateAnimFlags` `0xf2840` (model user flags) and the save writer near `0xf5e7b`; +0x104/+0x110 by the melee swings (`0x543b0` BeastClaws, `0x5a260` Punisher, `0x5e480` Thornblade), Twister `0x5f2a0`, the Draco beam `0x55240`, and the single-player crosshair trace `0xf5590`. Ranged shots do not read them ([weapons.md](weapons.md)).

## Fall damage (server `0xf2990`)

| Transition of 0x20 (old = player +0x138) | Server action |
|---|---|
| 1 → 0 | stores the reported position in +0x28c..+0x294 (take-off point) |
| 0 → 1, flag 8 clear | d = (+0x290 − y_now − 510)·0.16276 (`0x11f044`, `0x11f040`); if d > 0: damage d (halved with item 0x28), log `"Fall did %f.2 points of damage"` |
| 0 → 1 with flag 8 | no damage, state updated |

So damage counts drop from the take-off height, not the apex: more than 510 units down. +0x290 starts at 0 (ctor `0xee960`), so a first landing report far below y = −510 without flag 8 hurts. Bots must send 0x20 only when truly standing, and flag 8 on the first report after a spawn, respawn or forced position.

After the move the server compares the requested and reached position: a gap ≥ 256 (`0x117888`) on a non-flagged object logs `"Client/Server disparity"` and forces the position (`0xf3130`).

## Containers (entry points only)

`0xbb950` sets MM+0x55 (liquid, codes 1–15), MM+0x56 (codes 1–15, 21–23), MM+0x57 (code 0x17, ladder handling in `0xbafd0`), MM+0x62 (codes 8, 9: no vertical wish); depth level MM+0x1dc from `0xbb840` (0–5). Liquid moves in `0xbc2c0` (shallow, level < 3, falls back to ground move), ladder in `0xbc230`. Server sends the container list with `MID_PHYSICS_UPDATE` flag 8 (`0xf0230`).

Addresses and their status: [symbols.md](symbols.md).
