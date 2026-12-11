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

## Containers and swimming (all `candidate`)

### Container list (server → client)

`MID_PHYSICS_UPDATE` flag 8: server `0xf0230` sends up to 32 containers of the player (codes < 0x1b) through `0xf0100`; client `0xbd660`/`0xbd570` stores entries of 0x30 bytes in the list at `MM+0x8c` (+0xc head, link +0x2c).

| Wire (order) | Client entry | Server source (volume object) |
|---|---|---|
| byte code | +0x1c | engine container code (`SDE[0xa6]`), set in each class's PreCreate as `ocs+0x260` |
| word id | +0x28 | volume +0x54 (serial) |
| codes ≠ 0x17: vector current | +0x10 | +0x78 (`CurrentDir` when `HasCurrent`) |
| byte gravity index | +0xd | +0x74 |
| byte viscosity index | +0xc | +0x70 |
| byte hidden | +0x20 (entry ignored when ≠ 0) | +0x85 (`Hidden`) |
| byte 5 | +0xe (overwritten by the depth level) | constant |
| object | +0x24 | volume hObject |

### Liquid classes (object.lto, ClassDefs `0x12dfa8`…; ctor values, PreCreate `ocs+0x260` code)

| Class | Code | Visc. idx | Grav. idx | Damage +0x64 | Tick +0x58 s | Spread +0x68/+0x6c |
|---|---|---|---|---|---|---|
| CVolume (base, ctor `0x34130`) | 1 | 2 | 3 | 0 | 0.5 | 0.5 / 1.5 |
| CWater (`0x367d0`, PreCreate `0x36870`) | 1 | 2 | 3 | 0 | 0.5 | |
| CColdWater (`0x31fa0`) | 2 | 2 | 3 | 5 | 1.0 | 0.5 / 1.5 |
| CElectrifiedWater (`0x322d0`) | 3 | 2 | 3 | 10 | 0.1 | 0.5 / 1.5 |
| CLava (`0x32bb0`) | 4 | 4 | 3 | 25 | 0.25 | 0.75 / 1.25 |
| CSlime (`0x334a0`) | 5 | 3 | 3 | 10 | 0.5 | 0.5 / 1.25 |
| CSoulSoup (`0x33810`) | 6 | 3 | 3 | 25 | 0.5 | 0.75 / 1.25 |
| CBoilingTar (`0x31680`) | 7 | 5 | 3 | 5 | 1.0 | 0.5 / 1.5 |
| CQuickSand (`0x33150`) | 8 | 6 | 1 | 0 | 0.5 | |
| CColdTar (`0x31aa0`) | 9 | 6 | 1 | 0 | 0.5 | |
| CBlood (`0x312f0`) | 10 | 4 | 3 | 0 | 0.5 | |
| CLadder | 0x17 | — | — | — | — | |

Client tables (cshell .data): viscosity `0x118ae8`[idx] = 0, .1, .2, .35, .45, .55, .75; gravity `0x118ac8`[idx] = 0, −300, −600, −1200, −2400, −3600, −4800, −6000; depth factor `0x118ab0`[level] = 0, .2, .4, .6, .8, 1.0; speed cap `0x118b04`[code] = 1.0, .8, .8, .8, .2, .65, .65, .45, .25, .25, .55, then 1.0.

### Client state (`0xbb950`, `0xbc560`, each frame)

| Field | Meaning | Evidence |
|---|---|---|
| MM+0x55 | feet in liquid: a list entry with code 1–15 whose object contains the feet point | `0xbb950` |
| MM+0x1dc | deepest level: d = (container pos.y + `PHY+0x28` max.y) − (pos.y − 46); d ≤ 0 → 0, d > 92 → 5, else min(5, int(d / 18.4) + 1) | `0xbb840`: `CDE+0x368` containers at feet point; 18.4 = 92 · 0.2 (`0xff678`) |
| MM+0x61 | camera in liquid: `shell+0x13c8` +0x180, set by `0xb9cc0` for codes 1–15 of the containers at the camera point (`0xcc990`) | `0xcde20` |
| MM+0x5d | has been under (set while MM+0x61) | `0xbc84e`… |
| MM+0x58 | surfaced: MM+0x5d and camera out again | same |
| MM+0x5a | water-jump in progress | `0xbc190` |
| MM+0x62 | code 8/9 (quicksand, cold tar) | `0xbb950` |

Leaving liquid (MM+0x55 = 0) clears 0x5d, 0x58, 0x5a.

### Movement in liquid

| Rule | Value | Evidence |
|---|---|---|
| Step choice | MM+0x55 or 0x56 → `0xbc2c0`; it falls back to the ground step `0xbc3c0` when level < 3 (d < 36.8) and not 0x61/0x58/0x62 | `0xbc800`, `0xbc2c0` |
| Wish speed | MM+0x88 = run 400 / walk 200; crouch does **not** halve it in liquid. Swim speed MM+0x6c (175) has no reader in the move code | `0xbafd0`; `0xbd870` only writes +0x6c |
| Wish direction | 3-D view forward (yaw **and** pitch, `CDE->Common+0x98` Euler(pitch, yaw, 0) at `0xe4d70`) ± right; ground step flattens it, liquid step does not | `0xbc60d`, `0xbc3c0` |
| Vertical keys | only when MM+0x55 and MM+0x5d: jump (bit 4) or bit 0x10000 → wish.y += k, crouched → wish.y −= k; surfaced (0x58): wish.y > 0 → 0; codes 8/9: wish.y = 0 | `0xbafd0` |
| Accelerate | Quake accelerate, a = 1.0 · 10 (no ground/air split), no `0xbbb00` friction | `0xbc2c0` → `0xbbbd0` |
| Gravity | engine gravity (FLAG_GRAVITY 0x20000) cleared when level > 3 (d ≥ 55.2), surfaced, or code 8/9; then v.y += grav[idx] · dt (water −1200) unless jump/0x10000 held or surfaced | `0xbb440`; `0xbc590` re-sets the flag each frame |
| Drag (every frame, not dt-scaled) | s = min(\|v\|, cap[code] · MM+0x88) (water 0.8 · 400 = 320); v = dir · s · (1 − visc · depthF[level]) (water full depth: ×0.8 per frame). Level < 3 and not surfaced: horizontal only, v.y kept | `0xbb440` (first liquid entry only, from `0xbba20`) |
| Surface | surfaced and v.y > 0: v.y = 0 if ≤ s · dt · 10, so a surfaced player floats | `0xbb440`, 10 = `0xfd248` |
| Current | v += current · dt for every entry | `0xbba20` |
| Water jump | liquid step, camera out, forward held: trace 64 ahead (flat) from origin blocked and a trace 48 higher goes further → v = flat forward · 240, v.y = 423.75, gravity on, MM+0x5a = 1 (drag skipped while v.y > 0) | `0xbbdf0`, `0xbc190`; 64 `0xfd890`, 48 `0xff67c`, 240 `0xff698`, 423.75 double `0xff690` |

### Reports and damage

| Item | Behaviour | Evidence |
|---|---|---|
| `MID_PLAYER_POSITION` 0x20 while swimming | `GetStandingOn` only: 0 while floating, 1 standing on the bottom; nothing water-specific | `0xbad10` |
| Fall damage into water | server ignores containers: take-off on 0x20 1→0, damage on the next 0→1 (e.g. touching the pool floor) if > 510 below | `0xf2990` (no container test between `0xf2ad3` and `0xf2cda`) |
| Physics on players | server volume hook skips viscosity/current for players (client does it) and only damages | `0x34f40`: `0xee7d0` player → `0x35078` |
| Liquid damage | volume slot 28 (`0x34cf0`; Lava `0x32d30`, BoilingTar/Electrified `0x32430` override) each tick of +0x58 s: amount `0xd6aa0`(+0x64, +0x68, +0x6c) ≈ base ± spread, via object vt+0x50, damage struct +0x24 = 0x10 (fall uses 0x1000) | `0x34e6c`–`0x34f1d` |
| Drowning / air | none found on the server: no air/drown strings in object.lto; cshell has `MID_HUD_SETDROWNDMGSTATE` 0x5c / `CLEAR` 0x5d and `hud/state/drowning.pcx`, but no object.lto code writes those MIDs | strings; `push 0x5c/0x5d` hits in object.lto are a command table (`0xecdfd`) and an anim picker (`0xee080`) |

Open: engine containment test (point or box) for the server hook; Lava/Tar/Electrified slot-28 extras; camera height that sets MM+0x61.

Addresses and their status: [symbols.md](symbols.md).
