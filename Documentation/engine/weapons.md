# Weapons (server side)

What a bot needs to choose, switch and fire KPC weapons on the server (`object.lto`, build `kpc-3a03f879`). Status of every fact: **candidate** (static analysis, 2026-12-10). Message layouts and the player fields come from [players.md](players.md).

## Data blocks

Each weapon has a static data block (size 0x108, `weapon+8`), filled by a static initialiser, then overwritten at map load by `0xdd530` (and `0xff8b0`, weapon ctors) from `MAPDATA/EXTERNAL_DATA.TXT`. The ini reader `0xdafd0` writes only when the key exists, so a misspelt key keeps the default.

| Offset | Field | Evidence |
|---|---|---|
| +0x00 | weapon id | initialisers, e.g. `0x561b0` writes 2 to Fists `0x155de0` |
| +0x04 | ammo item id (0 = none) | `0x60170` reads it for the inventory lookup |
| +0x08 | character index that may pick it up (-1 = any) | `0xf3440` compares with `player+0x264` |
| +0x0c | byte: any character may pick it up | `0xf3440` |
| +0xc4 | `BaseAmmoCount` (ammo given with the weapon) | `0xdd530`; `0xf3440` adds it on pickup |
| +0xc8 | `AmmoPerShot` | `0xdd530`; `0x5fe50`, `0x60130` |
| +0xcc | pellets (Magma) / swing steps (melee) | `0x590f0` loop; `0x542f0` |
| +0xd0 | swing step time (s) | `0x542f0`, `0x5e480` |
| +0xd4, +0xd8 | spread yaw/pitch (degrees) | `0x590f0` |
| +0xe0 | hitscan range (Magma) | `0x59580` |
| +0xe4 | `MeleeRange` | `0xdd530`; `0x56500` |
| +0xe8, +0xec | `MinDamage`, `MaxDamage` | `0xdd530`; roll `0x53ad0` → `0x53af0` |
| +0xf4 | refire time (s), enforced only in multiplayer | `0x5fcc0` restarts timer `weapon+0x44` from it |

## Per weapon (values in effect in deathmatch)

Ammo items: 0x11 `MagmaAmmo` (fire), 0x12 `WaterAmmo`, 0x13 `AirAmmo`, 0x14 `EarthAmmo` (item name table `0x141e40`, 0x20 per id). "Char" = character index at data+8.

| Id | Weapon | Block | Ammo | Per shot | Given | Refire s | Damage | Kind, range | Fire `vt+0xc` |
|---|---|---|---|---|---|---|---|---|---|
| 2 | Fists | `0x155de0` | none | 0 | 0 | 0.157 | 2-8 | instant trace, 96 | `0x56500` |
| 3 | BeastClaws (char 1) | `0x155ba0` | none | 0 | 0 | 0.2 | 24-36 | melee swing over 10×0.01 s, 100; alternates sides | `0x542f0` |
| 4 | Punisher (char 3) | `0x156128` | none | 0 | 0 | 0.657 | 140-180 | melee swing, 128 | `0x5a1d0` |
| 5 | Thornblade (char 0) | `0x156578` | none | 0 | 0 | 0.6 | 80-120 | melee swing, 112; aflags 0x01 = mirrored swing | `0x5e3c0` |
| 6 | Twister (char 2) | `0x156680` | none | 0 | 0 | 0.1 | 30-90 /s | held: per-frame damage to ≤5 (`MaxDamageList`) targets within `DamageRange` 104 (×4 in containers 1, 2) in a ~45° cone (dot ≥ 0.707) of the view | `0x5f1b0` |
| 7 | Scourge | `0x156230` | 0x14 | 3 (`0x1328bc`) | 40 | 0.657 | 50-100 | whip trace to 4000; with ≥3 ammo hits at any range and spends 3; without, hits only within 256 at ×0.1 | `0x5ae70` |
| 8 | MagmaCannon | `0x156020` | 0x11 | 4 | 40 | 1.524 | 12-16 per pellet | hitscan shotgun: 20 pellets, ±3° spread, range 2000, pellets pass through | `0x590f0` |
| 9 | ZeroCannon | `0x1568c0` | 0x12 | 1 | 40 | 0.09 | 10-20 | hitscan 2000, ricochets off world | `0x5cc80` → `0x625c0` |
| 10 | Windblade | `0x1567b8` | 0x13 | 5 | 40 | 0.69 | direct 200-300; splash 2-192 r 200; push r 320 | projectile 1024 u/s (constant) | `0x60a80` → `0x60e90` |
| 11 | Draco (char 3) | `0x155cd8` | 0x11 | 12 /s | 200 | 0.1 | 600-1200 /s | held beam (object made on Select) | `0x55120` |
| 12 | Galaxion (char 2) | `0x155f18` | 0x13 | 80 | 200 | 1.023 | 140-280 | vortex on the first world surface along the aim (passes through objects), axis = surface normal: 0.2 s delay, 1.0 s vacuum, r 192 (+ target width), length ≤ 1000; hurts the shooter at ×0.5 ([below](#galaxion-vortex)) | `0x5cc80` → `0x57020` |
| 13 | SpiritLance (char 1) | `0x156338` | 0x14 | 80 (`DeathmatchAmmoPerShot`) | 200 | 0.1 | 100-250 (DM) | hitscan line ≤4000, hits every object within 32 of it; reflects | `0x5b990` → `0x5b9d0` |
| 14 | Stargaze (char 0) | `0x156470` | 0x12 | 80 | 200 | 1.557 | 800 near → 100 at 2000 | cone effect object from origin/dir | `0x5cc80` → `0x5cf40` |

Notes:
- Keys the code does not read: Galaxion `VacuumMaxDist` (code reads `MaxVacuumDist`, default 1000 at `0x131b50`), Windblade `TimeToMaxSpeed` (code reads `TimeToMaxVelocity`, irrelevant as start = max = 1024), Stargaze `ConeAngle`/`EffectTime`/`PlaneHeight`, Draco `StartRadius`/`EndRadius`/`OuterMult`, Scourge `MaxGrappleDist` (no xref in `object.lto`).
- Single player uses `AmmoPerShot` 50 and `MinDamage`/`MaxDamage` 300-500 for SpiritLance; `0xff8b0` picks the DM key when `shell+0x1d0` (multiplayer).
- Melee damage is ×2 with shoulderplates (`[Weapons] ShoulderplateMultiplier`, not traced).

## Firing rules (`0x31`)

- The server fires whatever `player+0x58` holds; the message carries no weapon id. `player+0x58 == 0` or `player+0x198 != 1` drops it.
- Base `Fire` `0x5fcc0` (called first by every weapon): in multiplayer returns 0 while the refire timer `weapon+0x44` runs (timer ticks only in the current weapon's `Update` `0x5fe40`); then `0x5fe50` rejects when ammo `< AmmoPerShot` (bypassed by free-ammo flag `0x156784` or player timer `+0x158`); `0x60130` removes `AmmoPerShot` (skipped while `+0x158` runs). Rejected shots cost nothing.
- Sending faster than the refire time is harmless: extra messages are dropped.
- Damage roll `0x53af0(min, max)` = `min + 0xd6af0((max-min)*0.5, 1.0)`; distribution open.

## Shot direction

| Weapon | Origin | Direction | Evidence |
|---|---|---|---|
| ZeroCannon 9, Windblade 10, Stargaze 14 | `0x31` origin (FireInfo +0) | `0x31` dir → FireInfo +0xc rotation → forward +0x1c | `0x5cc80` → `0x5fe90(player, info, 1)`; `0x625c0` traces origin + forward·2000 (`0x11aa98`); `0x60e90` copies FireInfo +0..+0x3c into the projectile; `0x5cf40` `lea [reg+0x1c]` |
| Galaxion 12 | aflags 0x20 position (weapon +0x58) | aflags 0x20 dir (weapon +0x64) | `0x57082` |
| MagmaCannon 8 | FireInfo origin | FireInfo rotation/vectors ± spread | `0x590f0`: `ebx` = FireInfo, uses +0, +0xc, +0x1c, +0x28, +0x34 |
| SpiritLance 13, Scourge 7, Fists 2 | FireInfo origin | FireInfo forward | `0x5b9d0` reads info[0..2], [7..9]; `0x5aea0` `lea esi,[edi+0x1c]`; `0x56500` `lea ebx,[esi+0x1c]` |
| aflags 0x80 | unchanged | rotation re-aimed at the target (base `0x5fcc0`) | `0x53800` AlignRotation → `SDE+0xd0` |
| BeastClaws 3, Punisher 4, Thornblade 5 swings | player +0x104 | player +0x110 (from `0x11`) | `0x543f8`/`0x543fe`, `0x5a2a8`, `0x5e4c8` |
| Twister 6 | player +0x104 | forward of player +0x110 | `0x5f354`, `0x5f377` → `0x53850` |
| Draco 11 | player +0x104 | forward of player +0x110 | beam source `0x55240` (weapon+0x78 interface, vtable `0x11a8dc`) |

Ranged shots ignore the player's pitch/yaw; held and melee weapons ignore the `0x31` vectors (`0x55120`, `0x5f1b0` only run base `Fire`). A bot aiming Draco, Twister or melee must send `0x11` with the aim (pitch, yaw) and the eye position. Sources of +0x104/+0x110: [movement.md](movement.md#view-angles-mid_player_update-0x11).

## Galaxion vortex

All candidate (static, 2026-12-11). Observed in runs the same day ([report](../implementation/reports/m4_m5_brain.md#galaxion-2026-12-11)): the vortex takes a full-health player to 0, and it kills its own shooter, counted as a suicide (frag -1), when a shallow shot opens it on a wall facing the shooter; shots landing on a floor near the target, at least 500 away from the shooter, never did. `0x57020(player, FireInfo, 1)` from `0x5fe90`; vortex class `galaxionProjectile_t` (ClassDef `0x131c00`, size 0xbd0, vtable `0x11a9b4`, `Update` = slot 5 `0x57c80`).

| Step | What happens | Evidence |
|---|---|---|
| Create | `0x56ec0` creates the object before any trace (default create struct, no position set) | `0x57057`, `0x57070`; `SDE+0x18` |
| Aim trace | from current weapon (`player+0x58`) `+0x58` along `+0x64`, segment 4000 (`0x11aa28`); `IntersectSegment` flags 7 (objects, ignore non-solid, hpoly), filter `0x102730` = `hObj != userData`, userData = shooter `player+8`: **shooter excluded** | `0x57082`..`0x571a9` |
| Pierce | a hit on any object but `GetWorldObject` (`SDE+0x84`) restarts a fresh 4000 segment from the hit point: players, crates and doors never stop the ray | `0x572c3`..`0x57308` |
| Abort | miss (fraction 1.0) or hit poly texture flags `& 0x8000` (`SDE+0x124`): object removed, no vortex, ammo already spent | `0x57329`..`0x57348`, `0x57816` |
| Base and axis | `+0x54` = world hit point exactly (no pull-back), `+0x60` = hit plane normal | `0x5734e`..`0x57388` |
| Length | trace from the hit point along the normal × `MaxVacuumDist` (`0x131b50`, 1000; not in the data file), filter `0x102770`, same pierce loop; `+0x6c` = distance to the world, capped at 1000 | `0x5738b`..`0x57641` |
| Owner | `+0xd0` = weapon, `+0xd4` = shooter HOBJECT (`0x53a80`); SFX 0x40/5 with FireInfo origin, base, normal, length | `0x57644`..`0x577f5` |
| Timers | `+0x94` delay and `+0xa8` first gather = `StartDelayTime` (0.2), `+0xbc` = `VacuumTime` (1.0, ticks only after the delay); update every 0.1 s (`SDE+0x1c4`); removed when `+0xbc` completes (≈1.2 s after the shot) | `0x57674`..`0x576a4`, `0x57c80` |
| Gather `0x57840` | at 0.2 s, then every 0.75 s: `FindObjectsTouchingSphere(base, length)` (`SDE+0xac`); keeps objects of a class in table `0x131b58` with t = (pos−base)·normal / length in [0, 1], distance to the axis ≤ `VacuumRadius` (192) + w (w = mean x/z box width from `SDE+0x104`), and no wall between base and object (`0x53b20`); max 100. **No owner check** | `0x57864`..`0x57b8c` |
| Pull | each update toward the axis plus along the normal and a swirl (tangents `+0x7c`, `+0x88`); players via `0xeef50`, others via physics `SetVelocity`; × class pull factor; dropped when off the axis segment or farther than cos(t·67.5°)·w + 192 | `0x57d81`..`0x58722` |
| Damage | each update (0.1 s): roll `0x53ad0` (140–280) × class damage factor; **×0.5 (`0x117214`) when the victim is the shooter**; `0x5ff50` with attacker = shooter at DamageInfo +0x1c/+0x20, flags 0x20: a self-kill is a suicide | `0x5874a`..`0x5888b` |

Class table `0x131b58` (name, damage factor, pull factor): CLeveleffectBatwing 1/0, CPlayerObj 1/1, CBaseMonster 1/1, CCrate 1/1, CBarrel 1/1, CWindow 1/0, jackInTheBox_t 0/1, CSpawner 1/0, CStargrave 1/0, CBossCharacter 1/0, CRechargeStation 1/0, CEyeTurret 1/0, CNightmareFetus 0.25/0, CNightmareSpider 0.5/0.

The vortex is a cylinder standing on the hit surface along its normal. On a floor the axis is vertical and catches only players within ~192 + w horizontally. On a wall (a ray that passes over or through the target and reaches a wall, a step riser or a ledge) the axis is horizontal, points back along the wall normal and reaches up to 1000: a shooter in front of that wall within 1000 units and ~200 of the axis is caught and takes 70–140 per 0.1 s. Open: exact pull magnitudes; `0x5ff50` element/artifact multipliers on self-damage.

## Held weapons (Draco, Twister)

| | Draco | Twister |
|---|---|---|
| Select (`0x2d`) | `0x550c0`: creates the beam object `0x553d0` | `0x5f160`: clears state |
| `0x31` | `0x55120`: starts the beam `0x554e0` if idle, `+0x7c = 1` | `0x5f1b0`: `+0x78 = 1` |
| While active | `Update` `0x55180` drains 12 ammo/s (accumulator `+0x88`) | `Update` `0x5f200` damages each frame via `0x5f2a0` |
| Geometry | beam object `dracoFlameFx_t` (vtable `0x11a8fc`, update `0x555a0` every 0.1 s): `0x55710` rebuilds 25 segments from player +0x104 along forward of +0x110, each (sin(phase)·100+1000)/48 ≈ 18.8–22.9 long (≈ 520 total), segment k dropping 0.4167·k (≈ 125 total droop); phase += 1080°/s | sphere `FindObjectsTouchingSphere(player+0x104, 104)` (`0x5f3be`; ×4 when player +0x19c is container 1 or 2); target kept if no wall between (`0x53b20`) and dir·forward ≥ 0.707 (`0x11ab60`) |
| Damage | `0x55a90`: traces merged segments (dot > 0.9848), damages the hit object with roll × elapsed s, direction = segment | roll × dt each, nearest 5 (`0x1333ec`), via `0x5ff50` |
| `0x32` | `StopAttack` `0x55160`: stops the beam, `+0x7c = 0` | `0x5f1f0`: `+0x78 = 0` |
| Deselect (`0x2c`) | `0x55090` → base, then `vt+0` cleanup | same |

One `0x31` starts and `0x32` stops; repeated `0x31` while active change nothing. Without `0x32` the attack continues. Whether the Draco beam stops by itself at 0 ammo is open (`0x55180` only stops draining).

## Switching (`0x2c`, `0x2d`)

| Message | Handler | Effect |
|---|---|---|
| `0x2c` byte newId | `0xfe526` | needs `player+0x198 == 1` and a current weapon; `[+0x58]->vt+4(newId, 0)`: base `0x5fc50` returns 0 (no change) unless the inventory holds `newId`, else `player+0x58 = 0` |
| `0x2d` byte id | `0xfe582` | needs `player+0x198 == 1`; `[player+0x54+4*id]->vt+8(0)` → `player+0x58 = that weapon`. **No range or ownership check**: id 0 or 1 calls the inventory or current-weapon pointer as a weapon |

No delay or animation wait on the server. A bot sends `0x2c newId` then `0x2d newId` in the same tick; `0x2c` matters for Draco/Twister (tears down the beam/twister). The next `0x31` fires the new weapon. With `send = 1` (not used by these handlers) `0x60190` sends `0x2c` to the client.

## Attack flags a bot sends

| aflags | Payload | Use |
|---|---|---|
| 0x80 | HOBJECT target | base `Fire` re-aims `dir` from origin to the target's position (dims-adjusted): server-side aim at a known target |
| 0x40 | word | `player+0x90` spread value |
| 0x20 | vector pos, vector dir → `weapon+0x58`, `+0x64` | **required for Galaxion**: `0x57020` traces from these, not from the message origin |
| 0x10 | word → `weapon+0x74` | MagmaCannon pellet seed (`srand` in `0x590f0`, also broadcast to clients) |
| 0x01 | none | Thornblade mirrored swing (`0x5e3c0` → `+0x84`) |

## Inventory (`player+0x54`)

Object of 0x14 bytes, vtable `0x11efa8`: `vt+0 0x102500 Add(id, n)` (sends `0x35` byte id, word n to the owner), `vt+4 0x102580 Remove(id, n)` (sends `0x36`). `+4` = list head, node `{+4 id, +8 count, +0xc next}`, `+0x10` = owner player. `0xdd170 Find(id)` returns the node, `0xdd190 Count(id)`.

- Owned weapon `i`: `Find(i) != 0`. Ammo: `Count(0x11..0x14)`.
- Pickup `0xf3440(player, id, n, notify)`: weapons need id 2 or artifact 0x27 (`player+0x260` bit 26, `0xf25f0`) and data+8 == `player+0x264` or data+0xc; adds the weapon then `BaseAmmoCount` of its ammo; sends `0x62` byte id when `notify`. Ammo needs artifact 0x27; cap = 100 + 100 per artifact 0x27..0x2c owned.
- Starting weapons per character (`0xffda0` registers): 0 Thornblade+Stargaze, 1 BeastClaws+SpiritLance, 2 Twister+Galaxion, 3 Punisher+Draco; all in multiplayer.

Open: Zero bounce count; Stargaze cone angle and duration defaults; Scourge grapple behaviour; Draco at 0 ammo; ammo pickup sizes; damage roll distribution; `b0` byte.

Addresses and their status: [symbols.md](symbols.md).
