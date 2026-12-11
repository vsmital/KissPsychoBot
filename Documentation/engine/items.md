# Items

Pickup items (`pickupItem_t` and subclasses), grapple points and how a player collects them, from `object.lto` (status of every address: table at the end, all `candidate`).

## Item records and classes

Each pickup points at a 0x20-byte item record (`item+0x54`): `+0x00` id, `+0x08` name, `+0x0c` model, `+0x10` skin, `+0x14` pickup sound, `+0x18` category, `+0x1c` flags (bit 2 = instant use on touch, bits 12..15 element). Table `0x141e38`, ids 0..0x2e. Class → record from each class's `PreCreate` (vt+0xc) `mov [this+0x54], record`.

| Class | Id | Record name | Gives (on touch) | MP respawn |
|---|---|---|---|---|
| `healthItem_t` | 0x17 | Health | instant; `GiveItem(0x17, n)`: n = Small 10 / Medium 30 / Large 60 / `Custom Amount` (default 10); refused when health ≥ max `+0x1c8`, capped at max | map `Respawn Time` |
| `bloodRoseItem_t` | 0x1a | BloodRose | instant; +100 health, cap 250; refused when health ≥ 250 | map |
| `fireAmmoItem_t` / `waterAmmoItem_t` / `airAmmoItem_t` / `earthAmmoItem_t` | 0x11 / 0x12 / 0x13 / 0x14 | MagmaAmmo / WaterAmmo / AirAmmo / EarthAmmo | n = Small 10 / Medium 40 / Large 100 / `Custom Amount` (default 10); needs Gauntlets; cap 100 + 100 × armour pieces owned (Gauntlets included); refused at cap, clipped to it | `AmmoRespawn` 15 s |
| `*ArmorItem_t` | 0x27 gauntlets, 0x28 boots, 0x29 belt, 0x2a breastplate, 0x2b shoulderplates, 0x2c mask | | instant; sets bit 26..31 of `player+0x260` (MP forces `ReallyGiveArmor`); **always taken**, even when already owned | `ArmorRespawn` 15 s |
| weapon items (`scourge` 7, `magmaCannon` 8, `zeroCannon` 9, `windblade` 10, `draco` 11, `galaxion` 12, `spiritlance` 13, `stargaze` 14) | 7..14 | | `GiveItem(id, 1)`: needs Gauntlets and a weapon usable by the player's character (`data+8 == player+0x264` or generic `data+0xc`); adds the weapon if missing, then `GiveItem(data+4 ammo id, data+0xc4 BaseAmmoCount)`; already owned → taken only if the ammo is accepted | `WeaponRespawn` 10 s |
| `invulnerabilityItem_t` | 0x18 | AngelCharm | instant; invulnerable 30 s (`+0x13e` = 1, timer `+0x144`, MID 0x5a type 0) | map (artifact key, below) |
| `chaosHeartItem_t` | 0x20 | ChaosHeart | instant; 30 s effect (timer `+0x16c`, MID 0x5a type 2; MP special effect 0x44); effect open | map (artifact key) |
| `rageOrbItem_t` | 0x1d | RageOrb | inventory count; use → rage 60 s (`0xf4540`, timer `+0x158`, `rage.wav`) | map (artifact key) |
| `powerShardItem_t` | 0x1e | BlackDiamond | inventory count; use `0xcd320` consumes all shards and calls the rage effect `0xf4540` (duration argument open) | map |
| `hawkEyesItem_t` | 0x21 | HawkEyes | inventory count, capped at 30; effect open | map |
| `jackInBoxItem_t` | 0x1b | JackInTheBox | inventory count; use (`UseJackInTheBox`, use fn `0xc9000`) creates a `jackInTheBox_t` trap (`EXTERNAL_DATA [JackInTheBox]`: activates when a player is within 200, damage 2..120 within 384) | map |
| `purifierItem_t`, `crystalBallItem_t`, `pamphletItem_t`, `ultimateWeaponItem_t` | 0x1f, 0x22, 0x19, 0x23 | | single-player items | map |
| `CPickupTrigger` | 0x1c | PickupTrigger | instant; custom `model`/`skin`/`spin`; runs its script (`+0xec`) on touch | map |

Non-instant items call `vt+0x70` `0xcc530` → `CPlayerObj::GiveItem(id, item+0xbc count, notify 1)`; the result decides whether the item is taken. Instant items call the use table `0x13e818[id]`.

## Respawn

| Rule | Evidence |
|---|---|
| Base defaults (`0xcb740`): `Respawn` `+0xb4` = 0, `Respawn Time` `+0xb8` = 10.0, `Count` `+0xbc` = 1, `respawn_on_timer` `+0x81` = 1, `spawn_immediately` `+0x80` = 1, `do_respawn_sequence` `+0x82` = 1 | ctor stores |
| Map properties read in `PreCreate` `0xcb850`: `Respawn` (bool), `Respawn Time`, `Count`, `spawn_immediately`, `respawn_on_timer`, `do_respawn_sequence`, `respawn_same_spot`, `DisableGravity` | prop names pushed |
| MP override in `InitialUpdate` `0xcba40` when `shell+0x1d0 != 0` and the global is not -1: ids 2..14 `WeaponRespawn`, 0x11..0x14 `AmmoRespawn`, 0x27..0x2c `ArmorRespawn`, 0x18/0x1d/0x20 `ArtifactsRespawn`, other 0x17..0x2d `ItemsRespawn` | float globals `0x13e5c0..0x13e5d0`, default -1.0 |
| Globals read from `EXTERNAL_DATA.TXT [Deathmatch]` by `0xff8b0` (exact key compare `0xdb100`). The file has `WeaponRespawn = 10`, `AmmoRespawn = 15`, `ArmorRespawn = 15`, but `ItemRespawn = 60` and `Artifacts = 300` do not match the keys `ItemsRespawn` / `ArtifactsRespawn`: health, powerups and artifacts keep the map's `Respawn Time` | strings `0x14b58c`, `0x14b578` |
| After pickup `0xcc570`: if `Respawn` is set → `+0x79` = 1 (waiting), `+0x7c` = respawn time; else the object is removed (`SDE+0x20`) | |
| `Update` `0xcbf10` (every 0.05 s): while `+0x79` and `respawn_on_timer`, `+0x7c -= dt`; at ≤ 0 → `0xcc080` restores it | |

`MiscFlags` (`PreCreate`, `0xf9000(skill [0x15b678], flags)`): the item is not created (create struct `+0x250 |= 2`) when, in MP, `flags & 0x10`; in single player `flags & 8`; otherwise it needs the skill bit: skill 0/1 → `flags & 1`, 2 → `& 2`, 3/4 → `& 4`. Skill `[0x15b678]` (console `Skill`) is 0 unless set, so a DM item exists iff `MiscFlags & 0x11 == 0x01`.

## Touch and runtime state

| Item | Value |
|---|---|
| Create flags | `0x34001` = `FLAG_VISIBLE | FLAG_BOXPHYSICS | FLAG_TOUCH_NOTIFY | FLAG_GRAVITY`; object type 1 (model) |
| Box | `InitialUpdate` calls PhysicsLT `+0x2c(h, (-16,-28,-16), (16,28,16), 0)` then a stuck test (`"Pickup item %s is stuck in the world."`); read as a 32×56×32 box (dims call open) |
| Touch | `MID_TOUCHNOTIFY` (3) → `vt+0x1c` `0xcc120(hToucher)`: toucher `HandleToObject`; its `vt+0x60` `IsDead` (`CPlayerObj` `0xf5d30`: state 2 or 3) must return 0 → `0xcc180` give; non-players return 1 (`0xb9e50`) |
| Taken | `0xcc570`: user flags `&= ~1`, object flags `&= ~(FLAG_VISIBLE | FLAG_TOUCH_NOTIFY)`, `&= ~FLAG_GRAVITY`; MID 0x64 to all: byte item id, byte client id (`0xcc700`) |
| Back | `0xcc080`: user flags `|= 1`, object flags `|= FLAG_VISIBLE | FLAG_TOUCH_NOTIFY`, `+0x79 = 0` |
| Present test | `SDE+0x1f8 GetObjectFlags(h) & 0x10000` (or `pickup+0x79 == 0`) |
| Enumerate | every pickup registers in `InitialUpdate` (`0xcb660`): array `{max [0x15b090] = 1000, count [0x15b094], items [0x15b098]}` of `pickupItem_t *`; or `SDE+0x1b8 GetNextObject` with `GetClass("pickupItem_t")` / `IsKindOf` as in `0xcb5a0`. Record id = `[[obj+0x54]]`; position `SDE+0x1d0` |

## Player fields

| Offset | Field |
|---|---|
| +0x1c8 | max health, set by `UpdateSpeeds` `0xf22e0` from armour: 25 none, 100 any piece, 200 breastplate, 250 mask (order of checks; exact rule open) |
| +0x260 | armour bits: 26 gauntlets, 27 boots, 28 belt, 29 breastplate, 30 shoulderplates, 31 mask (`0xf2510` set, `0xf25f0` test); no damage reduction found in `OnDamage` |
| +0x13e | invulnerable byte (AngelCharm), timer +0x144 |
| +0x158, +0x16c | rage timer, chaos-heart timer |
| +0x54 | inventory: `0xdd170(id)` node, `0xdd190(id)` count |

Gauntlets gate weapons (except Fists) and ammo pickup; start items come from `shell+0x20c` (default 3 = gauntlets + belt, see [teams.md](teams.md)).

## Grapple

`grapple_t` (`hookGrapple_t`, `ringGrapple_t`, `rootGrapple_t` differ only in model) sets user flags2 `0x90000000` (`SDE+0x1ac`) in `InitialUpdate` `0xdc020`. The pull is pure client movement (cshell.dll, analysed in a scratch Ghidra project); the server only relays sounds. All rows `candidate`; `W` = Scourge client weapon (vtable `0xfed38`), `MM` = client move manager.

| Step | Rule | Evidence |
|---|---|---|
| Start gate | Scourge `StartFire` (vt+0x18 `0x8bc80`) in state 0 calls base `0x951d0`: client ammo ≥ `AmmoPerShot` (3, EXTERNAL_DATA `[Scourge]`) else no fire; the shot key then calls `Fire` (vt+0x1c `0x8bcb0`) | `0x8bc99`; `0x951d0` ammo test via `0x96490` |
| Trace | `0x8d2e0(pos)`: from the weapon fire origin (`W+0xc4`, passed by `Update` `0x95c93`) along `W+0xa0` (forward) × `MaxGrappleDist`; `CDE+0x118` IntersectSegment, flags 5 (OBJECTS\|HPOLY, not IGNORE_NONSOLID), filter `0xe2020` with user data 0 (skips nothing) | `0x8d3c1`..`0x8d413` |
| Distance | `MaxGrappleDist` default 512 (`0x111d24`), read from `[Scourge] MaxGrappleDist` (4096.0 in EXTERNAL_DATA) by the ctor `0x8baa0` → 4096 | `0x8bb1b` `0xd2630("Scourge","MaxGrappleDist",&0x111d24)` |
| Line of sight | the first thing hit must have client flags (`CDE+0x2a0`) & `0x10000000`; world, players or a miss (object 0) → normal shot | `0x8d56b`..`0x8d57a` |
| Target | trace **hit point** → `W+0x470..+0x478` (not the object's origin); `W+0x464 = 1` | `0x8d580`..`0x8d593` |
| Engage (next `W` update `0x8c5c0`, state 1→2) | `0x8d660`: `MM+0x10 = 1`, `MM+0x14..0x1c` = target (`0xbe630`); speed `MM+0x20 = 800`, max `MM+0x24 = 1600` (`0xbe6f0`); sends 0x6c | `0x8c796`..`0x8c7d3` |
| Pull, each frame in `0xbc560` | gravity flag `0x20000` cleared while `MM+0x10`; v = normalize(target − object pos `CDE+0x268`) · `MM+0x20`; if distance ≤ 75 (`0xfd2ec`) v = 0 (zero vector `0x1c8d80`); `MM+0x20` += 300 (`0xfe8e8`) · frame time, capped at `MM+0x24` (800 → 1600 in 2.67 s) | `0xbc589`..`0xbc774` |
| After the pull | the normal ground/air step (`0xbc3c0`: friction, Quake accel from input) and container currents still add to v; then `PHY+0x14` SetVelocity and the usual `UpdateMovement`/`MoveObject` (collision as normal) | `0xbc777`..`0xbc892` |
| Release test (states 2, 3) | only when \|v\| (`PHY+0x10`) is outside [0.7, 1.3] · `MM+0x20` (`0xbe670`; 1.3 `0xff6a0`, 0.3 `0xfde80`): if within 100 of the target (`0xbe720`) **and** fire held (`W+0x78`) → state 3 (hang, gravity stays off, v = 0); else release | `0x8c6bf`..`0x8c71c` |
| Release | `MM+0x10 = 0` (`0xbe650`), state 0, sends 0x6d; velocity is left as it is (≈ 0 at the point), gravity returns next frame | `0x8c721`..`0x8c78f` |
| Fire held | `W+0x78` is set every frame by `StartFire` while held (`0x8bc8f`), cleared by `Update` when not refreshed (`0x95bb4`). Releasing fire on the way does nothing until arrival or blockage | — |
| Other ends | weapon switch refused in states 1/2 (`0x8bbf0` returns 0), stops the grapple in state 3 (`0x8d6b0`); `0xbdc10` (world/respawn reset) and `0xcd383` clear `MM+0x10`. No timeout, jump or other key release found (`MM+0x10` is read only in `0xbc560`) | callers of `0xbe650` |
| Network | nothing grapple-specific in `MID_PLAYER_POSITION` (`0xbcb80`): normal pos/vel, 0x20 clear while airborne, no flag 8. Fall damage uses the take-off height, so a grapple only hurts if the landing is > 510 below where the player left the ground | movement.md "Fall damage" |
| 0x6c / 0x6d | client (`0x8d5e0`/`0x8d620`): `CDE+0xb0`(id), byte `[0x1c8734]` (local client id), `CDE+0xb4` send. Server (`OnMessage` cases `0xfe90b`/`0xfe995`) ignores the payload and broadcasts `SDE+0xa0` (instant SFX message) bytes `0x40`, `0x0d` start / `0x0e` stop, `GetClientID(player+0x120)`: grapple sound on the other clients only | jump table `0xfef80`/`0xfef0c` |

A bot imitates it by: aiming at a grapple point it can see within 4096 with the Scourge and ≥ 3 ammo, then each frame clearing gravity and setting v = dir(target − pos) · speed (800 + 300·t, max 1600), stopping at 75; release when it wants to drop (or when blocked short of 100). Sending 0x6c/0x6d is optional (sound only).

## Open

Weapon ammo id per weapon (`data+4`); ChaosHeart, HawkEyes and BlackDiamond effects; exact pickup box; per-map `Respawn`/`Respawn Time`/`MiscFlags` values (read them from the `.DAT`).

Addresses and their status: [symbols.md](symbols.md).
