# Players

How `object.lto` turns a client into a `CPlayerObj` and takes its input. Build kpc-3a03f879; all RVAs `object.lto`; all entries `candidate` until the main session confirms them. `SDE+x` is a function-pointer member of `ServerDE` (`call [g_pServerDE+x]`); `SDE->x` is a slot of its `CSBase` vtable (`mov e?x,[g_pServerDE]; call [e?x+x]`). Names of both follow Blood 2's `server_de.h`/`CSBase.h` order and the way the arguments are used here.

## Shell callbacks (vtable `0x11f1c0`)

| Slot | RVA | Callback | What it does |
|---|---|---|---|
| +0x08 | `0xfdf50` | `OnAddClient(hClient)` | Only `SDE+0xe0 GetClientID` and the log line `"OnAddClient (id %d)"`; creates nothing |
| +0x0c | `0xfdf80` | `OnRemoveClient` | Same, logs only |
| +0x10 | `0xfe2a0` | `OnClientEnterWorld(hClient, data, len)` | If `data != 0`, copies **0x110 bytes** (fixed, `len` ignored) to global `g_ClientData` `0x15ba58`; calls `0xfe0a0`; then `SDE+0xec GetClientInfoFlags`, `|0x20` when `shell+0x1d0 == 0` (single player), `SDE+0xe8 SetClientInfoFlags`; returns the player |
| +0x14 | `0xfe320` | `OnClientExitWorld` | `0xfc210` (broadcast `MID_PLAYER_REMOVED` 0x1d), `SDE+0xf4 GetClientUserData` → player, removes its object (`SDE+0x20`), `SDE+0xf0 SetClientUserData(h, 0)` |
| +0x24 | `0xfe3a0` | `OnMessage(hClient, BYTE id, HMESSAGEREAD)` | `__thiscall`, `ret 0xc`; switch on id-0x10 (index table `0xfef80`, targets `0xfef0c`) |
| +0x2c, +0x30 | `0xfd420` | `OnCommandOn/Off` | Empty (`ret`) |
| +0x34 | `0xffb70` | `Update(dt)` | Iterates the player list `[0x157724]`, calls `0xf3b00` per player (a timer only) |

## Player creation (`0xfe0a0`, called from `OnClientEnterWorld`)

1. `SDE+0xe4 GetClientName(hClient, buf, 99)`.
2. Walks `SDE+0xd0 GetNextClientRef`: a ref with `SDE+0xd4` flags `&1`, or whose `SDE+0xd8` name equals the client name, gives back its old object (`SDE+0xdc` → `0xee7d0` HandleToObject + IsKindOf `CPlayerObj`): level change keeps the player.
3. Otherwise `0x523f0` fills a default `ObjectCreateStruct` (0x280 bytes on the stack, no position set here) and `0xee8b0` = `SDE+0x18 CreateObject(GetClass("CPlayerObj"), &ocs)`.
4. `0xfdfb0(shell, player, hClient)`: `player+0x120 = hClient`, `SDE+0xf0 SetClientUserData(hClient, player)`, sends `MID_PLAYER_MULTIPLAYER_INIT` 0x17 (or `SINGLEPLAYER_INIT` 0x16 when `shell+0x1d0 == 0`) to the client with byte `player+0x264` and byte client id.
5. `0xf17e0(player, shell+0x14a, shell+0x1cc)`: game-mode setup, sends `MID_SYNC_TIME` 0x6b.

At `MID_PRECREATE` the player's `PreCreate` (`0xeeda0` → `0xef0c0`) applies `g_ClientData` in multiplayer:

| `g_ClientData` offset | Player field | Meaning |
|---|---|---|
| +0x000 dword | +0x264 | character index (default table `0x13ff48`); 0..3 set by bots: spawn inventories 0 Thornblade, 1 BeastClaws, 2 Twister, 3 Punisher (with Fists), run 2026-12-11 |
| +0x004 char[0x7f] | +0x1e8 (0x20 copied) | player name |
| +0x083 char[0x81] | +0x209 (0x40 copied) | character name (default `"The Starbearer"`); names by index in `object.lto` `0x13ff28`: 0 The Starbearer, 1 The Beast King, 2 The Celestial, 3 The Demon (order matches the spawn melee weapons, run 2026-12-11); shown in "<name>, <character name>, joined the game" |
| +0x104 float, +0x108 float | +0x258, +0x25c | two floats, also sent by `MID_PLAYER_MULTIPLAYER_INIT` (meaning open) |
| +0x10c dword | +0x24c | byte ≤ 8 in the MP-init message (team or colour; open) |

**Bot consequence:** a bot's `HCLIENT` must answer `GetClientName`, `GetClientID`, `Get/SetClientInfoFlags`, `Get/SetClientUserData`, and `OnClientEnterWorld` must get a 0x110-byte data block (with `data == 0` the previous client's block is reused).

## Client → server messages (`OnMessage` cases)

Names from the game's own table `0x142c24` (`char *[0x74]`, indexed by id, used by the `"Server OnMessage: %i %s"` debug print). `player` = `SDE+0xf4 GetClientUserData(hClient)`.

| Id | Name | Handler | Effect |
|---|---|---|---|
| 0x10 | `MID_PLAYER_POSITION` | `0xf2990(player, msg)` | Moves the player to the client's position (below) |
| 0x11 | `MID_PLAYER_UPDATE` | `0xfeff0` → `0xeef90(player, msg)` | View angles and command byte (below) |
| 0x15 | `MID_PLAYER_INITVARS` | `0xf4cf0` | Reads one byte, discards it |
| 0x16 | `MID_PLAYER_SINGLEPLAYER_INIT` | `0xf4d10` | single player |
| 0x17 | `MID_PLAYER_MULTIPLAYER_INIT` | `0xf4be0(player, hClient, msg)` | string name → +0x1e8, string → +0x209, float → +0x258, float → +0x25c, byte (>8 → 0) → +0x24c; sends info to all players |
| 0x1f | `MID_PLAYER_USE_ACTION` | `0xf2e00` | vector + rotation, ray cast, activates the hit object |
| 0x22 | `MID_PLAYER_FLAGS` | `0xf2da0` | byte: bit0 → object flag 0x2000, bit1 → 0x200000 |
| 0x2c | `MID_WEAPON_SELECT` | inline | byte id; if `player+0x198 == 1`: `[player+0x58]->vt+4(id, 0)` |
| 0x2d | `MID_WEAPON_SELECTREADY` | inline | byte id; if alive: `[player+0x54+4*id]->vt+8(0)` |
| 0x31 | `MID_WEAPON_ATTACK` | inline `0xfe60e` | Fires the current weapon (below) |
| 0x32 | `MID_WEAPON_STOP_ATTACK` | inline | `[player+0x58]->vt+0x10()` |
| 0x36 | `MID_INVENTORY_REMOVE_MULTI` | `0x1025f0([player+0x54], b, b, 0)` | |
| 0x29, 0x2a | `MID_LOAD_GAME`, `MID_SAVE_GAME` | `0xff470`, `0xff080` | |
| 0x3b | `MID_CON_COMMAND` | `0xfb910` | byte command id (≤ 0x3b), flags `[0x16d8a0+4·id]`, handler `[0x16d98c+4·id]`, both filled by `0xfba60`. Flag 1 refuses unless `SDE+0xec` GetClientInfoFlags has bit 1 (CIF_LOCAL by the SDK); flag 2 refuses while `shell+0x1d0` is 1–4 (multiplayer). The client console commands `noclip` (id 0x2c) and `spectator` (0x2d; cshell `0xc39d0` → `0xc3680` sends `0x3b` with the id and 1) are registered by `0xfba60` (called from the shell ctor `0xfd040`) with flags 3, so a deathmatch server refuses them. Accepted, the handler (`0xfa550` → `0xf96f0`) only sends `0x3e` back with the id ([spectator mode](#spectator-mode)) (static, candidate) |
| 0x3c, 0x70 | `MID_PLAYERCAM_TARGET`, `MID_DEBUG1` | `0xfc8e0`, `0xfc750` on `[player+0x98]` | |
| 0x3d, 0x3f, 0x40 | cinematic, pause, unpause | | |
| 0x5e | `MID_HUD_INV_USE` | `0xf3750` | |
| 0x6c, 0x6d, 0x6e, 0x6f, 0x71, 0x72 | grapple sounds, `UFLAG2_WP_TRIGGER`, `MULTIMSG`, `DEBUG2`, `ENDWORLD` | | |

### `MID_PLAYER_POSITION` (0x10), `0xf2990`: the client moves the player

Read order: byte `moveCode`, vector `pos` (`SDE->0x54`), 3 × signed word `vel` (`SDE->0x48`, converted to float as is), byte `flags`. Ignored unless `moveCode == player+0x1b0`.

| Step | Code |
|---|---|
| flags bit0/bit1 | `SDE+0x1f8` GetObjectFlags, set/clear 0x2000 / 0x200000, `SDE+0x1fc` SetObjectFlags |
| flags 0x10 | crouch: `SDE->0x108(hObj, 0x168660, 0x168640)` and `player+0x2a4 = 1`; cleared → dims `0x168650`, `+0x2a4 = 0` |
| flags 0x20 | `player+0x138` = on ground; landing runs falling damage from `player+0x290` |
| move | `0xef6a0`; physics (`SDE+0x2dc`) `vt+0x14 SetVelocity(hObj, &vel)`; `SDE+0x1d0 GetObjectPos(old)`; physics `vt+0x40 MoveObject(hObj, &pos, flags & 8)` |

`player+0x1b0` is the move code: `0xf3130` (server-forced position) increments it and sends `MID_PLAYER_SERVER_FORCE_POS` 0x14 (byte code, vector pos). **The server never simulates player movement: it takes the client's position.**

### `MID_PLAYER_UPDATE` (0x11), `0xeef90`: aim and commands

Read order: word `uflags` → `player+0x128`; if `uflags & 0x20`: byte (discarded); if `uflags & 1` and `player+0x198 == 1`: float pitch → `+0xf8`, float yaw → `+0xfc`, `SDE->0xd4` (Euler setup) yaw-only rotation → `SDE+0x1ec SetObjectRotation(hObj)`, full (pitch, yaw, 0) → `+0x110`, then `SDE->0x5c` (compressed position) → `+0x104`; if `uflags & 0x80`: byte → `+0x12c`, `+0x12a = 1`, else `+0x12a = 0`.

### Commands (`0xef410`, every `Update`)

`player+0x134` (command bits) is rebuilt each frame. If `+0x12a` is set it is the byte from `MID_PLAYER_UPDATE` (bits 0..7 only); otherwise it comes from `SDE+0x134 IsCommandOn(hClient, cmd)` (ids from `default.cfg` `AddAction`):

| Cmd | Action | Bit | | Cmd | Action | Bit |
|---|---|---|---|---|---|---|
| 11 | Slow | 0x1 | | 33 | (unbound) | 0x100 |
| 13 | Duck | 0x2 | | 4 | StrafeRight | 0x200 |
| 2 | Jump | 0x4 | | 3 | StrafeLeft | 0x400 |
| 0 | Forward | 0x8 | | 31 | Fire | 0x800 |
| 1 | Backward | 0x10 | | 5 | (unbound) | 0x1000 |
| 20 | Left | 0x20 | | 32 | Use | 0x2000 |
| 21 | Right | 0x40 | | | | |

Plus `0x40&0x80 → 0x200`, `0x20&0x80 → 0x400`. Users: `0xf3250` (Duck → user flag 0x80000), `0xf2840` (Fire → user flag 0x100000; pitch/yaw packed into user flags `SDE+0x1a0/0x1a4`, animation), `0xef960` (Fire|Use 0x2800 respawns a dead player, `+0x198 == 2`), `0xef190` (cmds 93, 91, 5: cheats/spectator). The bits drive animation and respawn, not movement and not firing.

### Body animation (`0xef820`, every `Update`)

Observed 2026-12-11: bots answering no movement command were seen by a client sliding in the stand pose; answering Forward while moving, they run with a full stride (captures from a spectating client.exe, `out/anim-zoom.png`, not in git).

The server picks every player's model animation; clients only play what the engine replicates (cshell has no player animation names). `0xef850`: once `GetTime() >= [+0x2a0]+0xc`, if alive `0xee1b0` chooses from `+0x134` and `+0x2a4`:

| Condition | Legs (main model, `SDE+0x270 SetModelAnimation`) |
|---|---|
| `+0x134 & 0x618` (Forward 0x8, Backward 0x10, StrafeRight 0x200, StrafeLeft 0x400) and `& 0x1` (Slow) | `Walk<Weapon>` 0x28.. (crouched `CrouchWalk<Weapon>` 0x8e..) |
| `+0x134 & 0x618`, no Slow | `Run<Weapon>` 0xd.. (crouched `CrouchRun<Weapon>` 0x73..) |
| none of 0x618 | `Stand<Weapon>` 0.. (crouched `Crouch<Weapon>` 0x58..) |

Weapon variant from `[[+0x58]+8]` (weapon id). The torso model gets the same choice, or the `...Attack<Weapon>` variant when `+0x134 & 0x800` (Fire), sent as MID 0x1e by `0xee470`. Direction is not used: forward, back and both strafes give the same run/walk animation; no velocity or position-message input is read. Jump (0x51/0x52), `CrouchJump`/`CrouchLand` are loaded but no selector returns them. Crouch comes only from `MID_PLAYER_POSITION` flags 0x10 (`+0x2a4`), not from the Duck command. Animation index table: `0xead30` (symbols.md).

Static 2026-12-11 (`0xee470`, candidate): with `+0x134 & 0x800` the torso index goes out as `index | 0x6000` and a timer from the animation's length table holds it; otherwise `& 0x7fff` (`| 0x8000`, `| 0x4000` by other conditions). Observed 2026-12-12: the bits at `+0x134` follow `IsCommandOn` every tick (Fire answered 14.6 s, bit set 14.7 s over 45 s of fighting).

**Bot consequence:** a bot whose `IsCommandOn` answers 0 for movement plays `Stand` forever; one that never answers Fire never plays an attack. Answer Forward (cmd 0) true while the bot moves (any of 0, 1, 3, 4 works), Slow (11) only for walking, and set position flag 0x10 when crouched.

### `MID_WEAPON_ATTACK` (0x31): firing

Read order: byte `b0`, vector `origin`, vector `dir`, byte `aflags`, then if `aflags&0x80` HOBJECT target (dropped if its `SDE+0x1a8` flags have 0x20000000), `&0x40` word `w`, `&0x20` two vectors → `weapon+0x58`, `+0x64`, `&0x10` word → `weapon+0x74`. Requires `player+0x198 == 1` and `player+0x58 != 0`. Sets `player+0x90 = 1 - frac(w/65535*30)` (`0x105c24`), `player+0x94 = SDE+0x24 GetTime()`, builds `FireInfo` and calls `[player+0x58]->vt+0xc(&FireInfo)`.

| `FireInfo` | Content |
|---|---|
| +0x00 | origin |
| +0x0c | rotation (quaternion) from `0x53800(dir, up 0x16de48)` |
| +0x1c, +0x28, +0x34 | forward, right, up (`SDE->0xd0` GetRotationVectors) |
| +0x40 | `b0` (meaning open) |
| +0x41 | `aflags` |
| +0x44 | target HOBJECT |

Server weapon ids (`player+0x54+4*id`, from `CreateWeapons` `0xf48f0` store offsets and each ctor's data block `weapon+8` matched to the `EXTERNAL_DATA.TXT` section registered at data+0xc4 by `0xdd530`): 2 Fists, 3 BeastClaws, 4 Punisher, 5 Thornblade, 6 Twister, 7 Scourge, 8 MagmaCannon, 9 ZeroCannon, 10 Windblade, 11 Draco, 12 Galaxion, 13 SpiritLance, 14 Stargaze. Weapon data: +0xc4 BaseAmmoCount, +0xc8 AmmoPerShot (same layout in `cshell.dll`).

The server checks ammo too: base `Fire` `0x5fcc0` returns 0 when, in multiplayer (`shell+0x1d0`), the refire timer `weapon+0x44` is still running (restarted from data+0xf4), or `0x5fe50` finds ammo (`0x60170`) < AmmoPerShot (unless global `0x156784` or the player timer `+0x158` is active); `0x60130` then takes AmmoPerShot from the inventory (`[player+0x54]->vt+4(ammoType data+4, n)`).

### Client side (`cshell.dll`, base `0x20000000`)

`g_pClientDE` = `[0x1c8dfc]`; its vtable: `+0xb0 StartMessage(id)`, `+0xb4` send to server (one argument, the message), `+8` WriteByte, `+0xc` WriteWord, `+0x18` WriteVector, `+0x38` WriteObject, `+0x9c GetRotationVectors(rot, up, right, forward)`. Client weapon classes (base vtable `0xff02c`, data block at `this+0xc`, data+0 = weapon id, `this+8` = client shell):

| Vtable | Weapon | | Vtable | Weapon |
|---|---|---|---|---|
| `0xfeb28` | Fists | | `0xfed38` | Scourge |
| `0xfea0c` | BeastClaws | | `0xfec28` | MagmaCannon |
| `0xfecbc` | Punisher | | `0xff148` | ZeroCannon |
| `0xfef3c` | Thornblade | | `0xff0a8` | Windblade |
| `0xfefa0` | Twister | | `0xfea78` | Draco |
| `0xfeb8c` | Galaxion | | `0xfee04` / `0xfee94` | SpiritLance / Stargaze |

(Class ↔ name from the `EXTERNAL_DATA` section string pushed in each ctor, or the client registration table `0xd6b30` at data+0xc4/+0xe4.)

| Slot | Base | Role |
|---|---|---|
| +0x10 | `0x94fe0` | `Deselect(newId, send)`: plays the deselect animation; if `send`, `0x96f50` sends **0x2c** = `byte newId` (the weapon to switch to) |
| +0x14 | `0x950e0` | `Select(send)`: sets the current weapon `[shell+0x17c0]`, select animation; if `send`, `0x96f90` sends **0x2d** = `byte data+0` (its own id) |
| +0x18 | `0x951d0` | `StartFire`: stamps `this+0x7c` = frame counter `[0x1d2f98]`; **client ammo check** `0x96490` (inventory `[shell+0x17bc]`, ammo type data+4) < data+0xc8 → stop and auto-switch `0x964d0` (skipped while timer `[[shell+0x17b8]+0x2c]+0xb4` runs); plays the fire animation, `this+0xdc = 1`; if timer `+0xc8` of that object runs, `this+0x30c` = its elapsed fraction × 65535 |
| +0x1c | `0x95310` | `Fire(b0, origin, rot)` → `vt+0x4c(b0, origin, rot, aflags = 0)` |
| +0x28 | `0x95b80` | `Update(dt, pos*, rot*)`: if `this+0x7c` is older than last frame → `vt+0x38` (fire button released); `vt+0x30` (`0x95d10`/`0x960c0`) computes the fire origin `this+0xc4`; then **one `vt+0x1c(0xff, this+0xc4, *rot)` per pending shot** `this+0xe0` |
| +0x38 | `0x968f0` | `StopFire`: `this+0xdc = 0`, sends nothing (Draco `0x840e0` and Twister `0x94460` override it and send **0x32**, no payload) |
| +0x4c | `0x96fd0` | `SendAttack(b0, origin, rot, aflags)` writes **0x31** |
| +0x50 | `0x97110` | extra payload writer (empty `ret 4`) |
| +0x60 | `0x96a60` | model key handler (`0x96a70`): key `"attack"` → `this+0xe0++` (unless `this+0x2f4 & 2`) |

`MID_WEAPON_ATTACK` (0x31) as written by `0x96fd0`:

| Field | Client value |
|---|---|
| byte `b0` | always `0xff` (the only originator, `Update` `0x95cbf`, pushes -1; overrides pass it through) |
| vector `origin` | `this+0xc4`: the view-model socket `"hide_muzzle"` or `"#muzzle"` world position if the model has one, else the view position `this+0x84`, plus data offsets along right/up (`0x960c0`); Galaxion subtracts 10.0 from y |
| vector `dir` | forward vector of the view rotation passed to `Update` (`GetRotationVectors`, `0x82780`) |
| byte `aflags` | per weapon (below) |
| `0x80` HOBJECT | auto-aim: set when the client setting float `[[0x1d30e4]+0x904]` is non-zero, `this+0x310 == 0`, and the crosshair object `[[0x1c8de8]+0x1388]` has state `+0x1ec == 3`; object = its `+0x1e8` |
| `0x40` word | `this+0x30c` (timer fraction × 65535 above) when timer `[[shell+0x17b8]+0x2c]+0xc8` is active |
| `0x20` (Galaxion `0x86d40`/`0x86da0`) | two vectors: client shell `+0x64` position and forward of its `+0x70` rotation (`0xcd8f0`, `0xcd8d0`) |
| `0x10` (MagmaCannon `0x894d0`/`0x895a0`) | word random seed `rand(0xffff)` (`0xc3040`), also used for the local effect `0x8a280` |
| `0x01` (Thornblade `0x93a50`) | set when `this+0x2fe0` is non-zero; no payload |

**Cadence:** `StartFire` runs every frame the fire button is held (frame stamp `+0x7c`); the fire animation's `"attack"` model keys queue shots and `Update` sends **one 0x31 per key**, so a held button sends one message per shot at the animation's rate. Releasing the button runs `StopFire` the next frame; only Draco and Twister then send **0x32**. After a weapon switch the client sends 0x2c (target id) from the old weapon, then 0x2d (own id) when the new one is selected.

Weapon objects (base vtable `0x11ab64`; `weapon+4` = owner player): `vt+4 0x5fc50 Deselect(id, bool)` (checks the inventory `[player+0x54]` has `id`, then `player+0x58 = 0`), `vt+8 0x5fc90 Select(bool)` (`player+0x58 = this`), `vt+0xc Fire(FireInfo*)` (per weapon: `0x56500`, `0x590f0`, base `0x5fcc0`), `vt+0x10 0x5fe30 StopAttack` (`weapon+0x70 = 0`), `vt+0x14 0x5fe40 Update(dt)`. The client's weapon code decides when to fire; the server only executes each attack message.

## `CPlayerObj`

| Item | Value |
|---|---|
| ClassDef | `0x1488c8`: name `0x131c74` `"CPlayerObj"`, parent `0x13fb88` (`"CBaseClass"`), flags 1, construct `0xee6d0` (→ ctor `0xee960`), destruct `0x1b60`, props `0x16869c`, size **0x2b8** (Blood 2 `ClassDef` field order) |
| vtable | `0x11efb0`; `EngineMessageFn` `0xd3870` (base) dispatches `MID_PRECREATE`→vt+0xc `0xeeda0`, `MID_INITIALUPDATE`→vt+0x10 `0xeee20`, `MID_UPDATE`→vt+0x14 `0xefbc0` |
| `Update` `0xefbc0` | `SDE+0x1c4 SetNextUpdate(0.001)`; if `+0x120 != 0`: commands `0xef410`, body animation `0xef820`, respawn `0xef960`, flags `0xf3250`, weapon `[+0x58]->vt+0x14(frameTime)`, animation `0xf2840`. No movement: position comes only from `MID_PLAYER_POSITION` |

| Offset | Field |
|---|---|
| +0x08 | `m_hObject` |
| +0x54 | inventory object (`new 0x14`, vtable `0x11efa8`) |
| +0x58 | current weapon (0 = none) |
| +0x5c..+0x8c | 13 weapon objects; weapon id `i` (2..14) at `+0x54+4*i` |
| +0x90, +0x94 | attack spread value, last attack time |
| +0xf8, +0xfc | pitch, yaw (`MID_PLAYER_UPDATE`) |
| +0x104 | view/aim position; +0x110 view rotation |
| +0x120 | `HCLIENT` |
| +0x128 | last update flags (word); +0x12a/+0x12c command byte override |
| +0x134 | command bits (table above) |
| +0x138 | on ground |
| +0x13e, +0x13f | damage-immunity bytes checked first by `OnDamage` |
| +0x198 | state: 1 alive, 2 dead, 3 dying (`SetState` `0xf0670`) |
| +0x1c8, +0x1cc | max health, health (floats; respawn copies max into health) |
| +0x24c | team (compared with the attacker's for friendly fire) |
| +0x250 | frags (int) |
| +0x260 | artifact bits 26..31 (items 0x27..0x2c) |
| +0x298 | time of entering state 2 |
| +0x2b0 | damage taken total (multiplayer) |
| +0x1b0 | move code (byte) |
| +0x1e8, +0x209 | name, character name |
| +0x264 | character index |
| +0x2a4 | crouched |

Armour: no armour field found; damage goes straight to health +0x1cc (open).

## Death, respawn and scoring

| Step | Code |
|---|---|
| Damage | `OnDamage` `0xf3bc0` (vtable `0x11efb0`+0x50, `DamageInfo*`: +0x00 amount, +0x20 attacker HOBJECT, +0x24 flags, +0x30 death type): MP → `MID_PLAYERHIT_SOUND` 0x65 to the attacker; `health -= amount` |
| Death | health < 1.0 → `SetState(3)` (dying; timer `+0xcc` = 0.7 s, `0xdd2a0`); `MID_HUD_CLUE` 0x5f path on a 50 % roll when amount > `+0x1d0` |
| Credit | MP: attacker player (`HandleToObject`) `+0x250 += 0xfc380(killer, victim)`: +1 kill; self-kill `-ftol(penalty)`; same team with `shell+0x1f0 == 2` `-ftol(penalty)`; `shell+0x1d0 == 2` mode ±3 via `0xfc2e0` |
| Announce | `0xfc270(killerClient, delta)` → `MID_MULTI_ADD_FRAG` 0x49 to all: byte killer client id, byte delta; `0xf3f80` → `MID_DEATH_MSG` 0x73 to all: byte killer id (victim id if none), byte victim id, byte obituary index (from death type +0x30, 6 = suicide) |
| Frag limit | `0xfc430(0x16da78, killer)`: if `shell+0x1f0 == 0` and FragLimit `shell+0x1d4 > 0` and frags ≥ limit → end flag `[0x16da78] = 1`, `+8` = winner HOBJECT |
| State change | `SetState(s)` `0xf0670` sends `MID_PLAYER_STATE_CHANGE` 0x13 (byte state) to the player's client; state 2 also clears `+0x58` and stamps `+0x298` |

**Respawn (`0xef960`, every `Update`).** Multiplayer (`shell+0x1d0 != 0`): if state is 2, or 3 with timer byte `+0xcc` cleared, and `+0x134 & 0x2800` (Fire 0x800 or Use 0x2000): `0x102620(inventory, 1)` removes every item, `0xf2690` clears artifacts 0x27..0x2c, then `0xf15c0` → `Respawn` `0xf12a0`. No timer, no message and no auto-respawn path: `AutoRespawn` (`shell+0x1ec`) is read only by its console command `0xf9da0`. If `shell+0x1ae8 == 1` (level end) Fire|Use instead calls `0x1007c0` (next level after 3 s). Single player: state 2, Fire|Use, 0.5 s after death → `MID_PLAYER_RESPAWN` 0x23 to the client (`0xf1770`).

`Respawn` `0xf12a0`: start point `0xf1070` by RespawnType `shell+0x1f8` (cases 0..4) (static 2026-12-11, candidate: 0 `0xf0ad0` a random start point; 1 `0xf0b20` the one farthest from the respawning player's own position; 2 `0xf0c10` random among those seen by the fewest living players; 3 `0xf0d40` scored by distance to the living players and to the player; 4 `0xf1010` not read. Each list comes from `0xf0a20`, at most 0x20 points. `0xf10c0` then deals 1000 damage to every player overlapping the spot: telefrag, solid or not). Observed in the user's in-game host games (PM02, 2026-12-11): bots respawned on 6 fixed spots, 23-35 times each, fallback to a single-player start `0xf08a0`; `0xf10c0` free spot with player dims, `0xf5b80` angles from start +0x1d8/+0x1dc, `SDE+0x1e0` position, `ForcePosition` `0xf3130` (`MID_PLAYER_SERVER_FORCE_POS` 0x14), restore flags `+0x124`, SFX 0x39 effect 0x60, health = max, `SetState(1)`, then start items by `shell+0x20c` bits (artifacts 0x27..0x2c, weapons 7..10, character weapon 0xb..0xe by `+0x264`) through `0xf3440`. Also used by `MID_PLAYER_MULTIPLAYER_INIT` (`0xfec56`) for the first spawn.

**Client side:** no client message requests respawn: `0x23` has no `OnMessage` case (default), and the client's Fire/Use reach the server only as engine command state (`IsCommandOn`).

**Bot consequence:** the `MID_PLAYER_UPDATE` command byte cannot respawn (masked to 0xff at `0xef087`; respawn needs 0x800/0x2000), and while `+0x12a` is set `IsCommandOn` is not called at all. A bot must send updates without `uflags & 0x80` and answer `IsCommandOn(hBot, 31 or 32)` true (wrap `SDE+0x134`), or call the `0xef960` sequence directly.

Game options (`shell+0x1d0` block, console handlers `0xf9da0..`): +0x1d0 game type (0 single player), +0x1d4 FragLimit, +0x1dc SuicidePenalty (float), +0x1ec AutoRespawn, +0x1f0 team mode (meaning of 0/2 from use above), +0x1f4 RespawnMode, +0x1f8 RespawnType.

## Assessment for bots

- Movement: no server-side player movement exists. A bot must compute its own position and velocity (OpenBlood2 movement) and either feed `MID_PLAYER_POSITION` or do what `0xf2990` does directly: physics `SetVelocity` + `MoveObject`, flags, `+0x138`. Direct calls are simpler and keep collision via `MoveObject`.
- Aim: write `+0xf8/+0xfc/+0x110` and `SetObjectRotation` as `0xeef90` does, or feed `MID_PLAYER_UPDATE`.
- Commands: wrap `ServerDE+0x134 IsCommandOn` (a pointer in the table `object.lto` calls through) to answer for bot `HCLIENT`s; this covers Fire/Use respawn and animation bits.
- Fire / switch: call `[player+0x58]->vt+0xc(&FireInfo)` with the layout above (and `vt+0x10` to stop), `vt+4`/`vt+8` to switch; or craft the messages.
- Crafting `HMESSAGEREAD` objects needs the engine's message internals (unknown); calling the handlers directly (`0xf2990`, `0xeef90` and the weapon vtable) needs only the struct layouts above. **Recommendation (b)**, with (a) as fallback if a handler's side effects prove hard to replicate.

Open: what the server weapons do with `b0` (always 0xff from the client) and `aflags` 0x01; which powerups the client timers `[[shell+0x17b8]+0x2c]+0xb4/+0xc8` are; the name of the auto-aim setting `[[0x1d30e4]+0x904]`; +0x258/+0x25c; armour; when state 3 becomes 2; the spawn point choice (InitialUpdate `0xeee20` → `0xe01a0`).

Addresses and their status: [symbols.md](symbols.md).

## Spectator mode

Static 2026-12-11; the grant, the flag and the server's copy confirmed by runs the same day ([report](../implementation/reports/m6_ingame_host.md#spectators-2026-12-11)). The mode is client-side; the server only grants it (`0x3b` above).

- cshell `0xc5640` handles `0x3e`: id 0x2b → `0xab150`, 0x2c → noclip `0xc3850`, 0x2d → spectator toggle `0xc3920`, 0x31 → `0xcab70`, else "ConfirmCommand: Unknown command."
- `0xc3920` toggles byte `MM+0x5c` through `0xbd1a0` (MM = `[shell+0x5c]`, the move manager; `MM+0x38` its client physics object). On: `0xbd0d0(MM, 0)`, clears object flag `0x2000` (FLAG_SOLID by the SDK), zeroes `MM+0x58` and `MM+0x61`, prints "Spectator mode ON". Off: sets flags `0x22000`, zeroes `MM+0x54`, moves the object up by `[0xfd218]`, prints "Spectator mode OFF".
- Both then call `0xcd3c0`: `MID_PLAYER_FLAGS` `0x22` with `0xdab60`'s byte (bit0 = flag 0x2000, bit1 = 0x200000, bit2 = `CDE+0x2a8` bit 1); the server (`0xf2da0`) copies bits 0/1 onto the player object's flags 0x2000/0x200000.
- So a spectator is still a player on the server: in the world, visible (FLAG_VISIBLE untouched), on the scoreboard, only not solid. Movement in fly mode: [movement.md](movement.md#groundair-step-0xbc3c0), spectator row. Observed: a spectator lost no health in 45-60 s among 4 fighting bots that ignored it; it was still killed by a bot respawning at its position (the spawn kills whoever stands there, solid or not). Whether a shot aimed at a spectator hits it is open.
