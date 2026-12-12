# M4 deathmatch brain and M5 teamplay and Conquer (2026-12-11)

Build `kpc-3a03f879`, dedicated server, PM01, 5-minute matches, skill 3 unless noted. Tool: `tools/run-match.ps1` ([testing.md](../../testing.md)); runs in `out/runs/` (gitignored). Kills and self-kills are counted from the frag changes in our log.

| Match | Result |
|---|---|
| Deathmatch, 4 bots | frags 49 / 37 / 31 / 28, deaths 28..44; 147 kills, 2 self-kills; 20..35 weapon switches and 9..20 item pickups per bot; no STUCK report |
| Skill 5 vs skill 1 | 46 : -1 (deaths 4 : 51) |
| Teamplay 1 (no team damage), 2 v 2 | teams 0 and 1 balanced by the bots; 82 kills, no self-kill, no STUCK report; team 1 52 frags, team 0 31 |
| Teamplay 2 (team kills cost 2), 2 v 2 | 115 kills, 1 team kill (-2), 4 self-kills |
| Conquer (gametype 2), 4 bots | frag changes +3 x52 (leader killed), -3 x44 (lowest killed), +1 x54, -1 x3: the game's Conquer scoring, see [teams.md](../../engine/teams.md) |

Weapons fired: Thornblade, Scourge, ZeroCannon, MagmaCannon (from the inventory list; ammo read per shot).

| Lot | Result |
|---|---|
| D1 sight | Clear line eye to eye in our collision, skill range and field. Pass (fights happen only in sight; no fire through walls seen in the logs). |
| D2 aim and fire | Reaction, turn rate, noise, lead for projectiles. Pass (147 kills in 5 minutes). |
| D3 fight, chase, respawn | Pass: no idle bot after the pursuit fix (below). |
| D4 weapon choice | Pass: 20..35 switches per bot, four weapons used. |
| D5 items | Pass: 9..34 pickups per bot. Powerups are valued like health; no timing of respawns beyond the bot's own memory. |
| D6 skill and ini | Pass: 46 : -1. |
| D7 combat movement | Strafe and jump by agility, keep the weapon's band, no step off a ledge. Pass by logs (no observation in a client yet). |
| M5 | Teams, teammates spared, Conquer leader preference. Pass; one team kill in teamplay 2 (splash or a teammate stepping in late). |

## Fixes found by the matches

1. Bots fired at enemies far beyond the weapon's reach (Paul: 1500 ZeroCannon shots, 1 kill): a weapon now scores 0 beyond its far distance.
2. PM01 has bottomless pits: 12 self-kills in 150 s from strafing and backing off; a standing bot no longer steps where no floor lies within 500 units (drop and jump links exempt). The first probe started at foot level and found no floor on flat ground, freezing bots (Ace stood 2 minutes): it now starts 4 units up and only applies when the probe finds floor under the bot itself.
3. Bots stood still facing an enemy out of reach or on another level: they now chase along the graph (replanning once a second) and fire when the enemy comes into reach. Kills in 5 minutes: 3 before, 147 after.

## Open points worked (2026-12-11)

| Point | Result |
|---|---|
| Pitch | Mapped ([movement.md](../../engine/movement.md)): radians, negative = up; the bot sends its view pitch and eye position. Ranged shots never used it (they take the `0x31` vector); melee, Twister and Draco do. |
| All ten maps | 3-minute 4-bot matches: 39..102 kills per map, no self-kill, no STUCK report. PM08 had 5 kills: all four bots stood with no route (no report existed for that); after the no-route fallbacks 32 kills, no IDLE report. |
| Characters | Bots take characters 0..3 by slot; inventories confirm each character's melee weapon. |
| Held weapons, Galaxion | 8 bots, PM07 (the only map with Draco, Galaxion, SpiritLance, Stargaze pickups), 5 minutes: Twister started 146 times, Draco 31, Galaxion fired, Stargaze and SpiritLance fired; every weapon id 3..14 used. Twister characters score lowest (10, 18 frags against 34..55). |
| Solid models | PM07 bots were stuck 10..30 s against a solid trash can (`CModel`) holding a Rage Orb: links into solid models are now blocked (PM07: 3 models, 32 links); no STUCK report after. |
| Graph cache | PM08 loads in 0.03 s instead of 7.5 s. |
| Client view | `run-pair.ps1` with 4 bots and `capture-client.ps1`: the joining client's kill feed shows bot names and bot-on-bot kills, and a bot killed the human. The bots' models were not seen (the human lay dead: nothing pressed fire to respawn). |

## Twister (2026-12-11)

The Twister is the weakest melee weapon by the game's data (`EXTERNAL_DATA.TXT`: 30-90 damage per second, against about 150 for BeastClaws, 167 for Thornblade, 243 for Punisher); its update (`0x5f200`) needs only the attack flag set by `0x31`, and a held Twister measured 46 damage per second. The bots wasted it: in a 4-bot PM04 match, 46 holds totalling 4.2 s in 3 minutes, 41 of them under 0.3 s, because the hold stopped whenever the strafing target left the aim tolerance or stepped past 95 units. Fix: once holding, the bot keeps on while the target stays in the 45-degree cone and reach (0.3 s grace), uses the real reach (sphere 104 from the eye touching the body: 110 to the center), and closes in instead of keeping a distance.

| 8 bots, PM01, 5 minutes (characters 0..3 twice) | Thornblade | BeastClaws | Twister | Punisher |
|---|---|---|---|---|
| Before (frags) | 69, 62 | 32, 31 | 18, 15 | 89, 78 |
| After (frags) | 47, 65 | 29, 36 | 32, 25 | 64, 87 |

After: 82 Twister holds totalling 52.7 s, 4 under 0.3 s. Twister bots now score like BeastClaws bots; the rest of the gap is the weapon.

## Characters (2026-12-11)

8 bots (two per character), PM01, 5 minutes, skill 3: frags by character Starbearer 121, Beast King 81, Celestial 46, Demon 135. Every respawn starts with only the character's melee weapon; the Celestial bots fight at once with the Twister and die most (116 deaths for 46 frags).

Tried and dropped: "arm first" (a bot holding only melee left enemies further than 300 units to fetch gauntlets and a weapon): 1110 such decisions, frags 95 / 57 / 44 / 131, fewer in total (327 against 409) and no narrower gap. The gap is the melee weapons' game data.

Done instead: characters are a setting. `characters = demon, starbearer` in the ini (names or 0..3, comma-separated, taken in turn by slot), `+bot_characters beastking,3` on the command line, `bot add <name> [skill] [character]`; default all four in turn. Bots now send their character's name (they sent "No Title"). Checked: ini demon,starbearer → characters 3,0,3,0 with spawn weapons Punisher and Thornblade; `bot add Kim 3 the celestial` → Twister; `wizard` refused; `+bot_characters beastking,3` → 1,3,1.

## Galaxion (2026-12-11)

A hit probe was added to the log: for each single shot (not held weapons) the target's health just before the shot, its lowest in the next 1.5 s (0 once dead) and the shooter's own lowest, one probe per bot at a time (`bots: '<bot>' probe <weapon> at <d> units: ...`). With more than two players other attackers count too; a 1v1 isolates the shooter. The game applies instant hits inside the attack message, so health read after `fire()` is already the result.

| Run (`startultimate 1`: character weapon at spawn) | Celestial | Galaxion probes | Celestial suicides |
|---|---|---|---|
| 1v1 PM01, Celestial vs Demon, as before | 11 frags, 35 deaths | 25, 15 kills | 9 (7 with Galaxion in hand) |
| Galaxion and Windblade not fired inside near; Galaxion near 300 → 500 | 17 / 30 | 18, 9 kills | 3 (Galaxion) |
| same, second run (distances logged) | 7 / 40 | | 6, every one at 800-1200 units |
| + shot swept first, fired only onto a floor near the enemy | 20 / 30 | 17, 15 kills | 0 Galaxion (1 with Twister in hand) |
| 8 bots PM07 (4 Celestials), last version | 30-41 frags each | 41 | 0 |

The Galaxion hits and kills (its vortex takes a full-health player to 0). Self-kills came from the vortex's shape ([weapons.md](../../engine/weapons.md), Galaxion vortex): the ray passes through players, so a shallow shot past the enemy's feet opened the vortex on a far wall, with its 1000-long cylinder pointing back at the shooter. A guess that bots were shooting at dead players was wrong (instant hits) and dropped.

Seen in passing: with `startultimate 1`, Starbearer bots hit with the Stargaze in under half their probed shots (24/53, 18/46) and scored 10 and 2 frags against 30-99 for the others.

## Stargaze (2026-12-11)

The server's star picks up to 5 targets in a 45-degree cone, re-checks them 1.0 s later from the shooter's view and deals 800·(1 − d/2000)² to each only once a client confirms it with message 0x6e; the game's client sends that when its star effect ends ([weapons.md](../../engine/weapons.md#stargaze)). Bots run no client, so in a bots-only game the Stargaze never hurt anyone. Fix: the shooting bot sends 0x6e for every living player within 2100 at 1.2 s; band 0-700 → 250-1100 (160 damage at 1100).

| Run (`startultimate 1`) | Starbearer | Stargaze probes |
|---|---|---|
| 1v1 PM01 vs Demon, before | 3 frags, 49 deaths | 14 shots, 0 hit |
| bot sends 0x6e | 9 / 44 | 18, 8 hit (all kills); most misses: the shooter died within the 1 s |
| + band 250-1100 | 20 / 30 (Demon 29) | 41, 18 hit, 17 kills |
| 8 bots PM07, last version | 44 and 37 frags (before: 10 and 2) | |

With a human in the game (`run-pair.ps1 -Setup 'startultimate 1'`, a `client.exe` joined on loopback as a watcher with `KPCBOT_SPECTATE`, `KPCBOT_MSGTRACE`, 2 Starbearer and 2 Demon bots, 180 s): the human's client sent 0x6e 56 times, naming the bots' star targets, so a real client confirms stars it sees from any shooter. With both confirmations no crash and no doubled damage: Stargaze 43 and 40 probed shots, 30 and 25 hits (28 and 24 kills); Starbearers 26 frags each, Demons 35.


## Zero Cannon bursts (2026-12-11)

A player reported that bots fire the Zero Cannon (refire 0.09 s) one shot at a time. Measured with a temporary log over 90 s, 4 bots, skill 1 (the user's ini), `startzero 1`, PM01: with an enemy in view the shot was mostly refused by the fire cone (aim error 0.07-0.26 against a limit of about 0.05; aim noise is redrawn every 0.25 s), giving 3.3 shots per 3 s. Fix: a rapid-fire weapon (refire under 0.2 s, one ammo per shot, not held or melee: only the Zero Cannon) starts a 0.5-1 s burst at its first aimed shot, with the cone widened by 0.2 rad while it lasts. Same setup: 8.8 shots per 3 s; first-shot probes hit 57 of 87 (70 of 100 before).


## Aim error and accuracy (2026-12-12)

The user saw easy bots hit with the Scourge every time. The fire gate compared the view with the true target, so aim error only delayed shots: first-shot probes from earlier runs hit as often at skill 1 as at 3 (Scourge 79% vs 71%, Zero Cannon 78% vs 79%, melee about 99%). OpenBlood2 gates the same way. Fix: the gate measures the view against the intended aim (target plus error). 120 s matches on PM01, `startscourge 1`, `+bots 0`, Scourge first-shot hits by skill: 1: 5/13 (38%), 2: 11/18 (61%), 3: 49/77 (64%), 4: 31/38 (82%), 5: 77/83 (93%); frags skill 1: 1-2 against skill 5: 29.

## Open

- The real size of solid models.
