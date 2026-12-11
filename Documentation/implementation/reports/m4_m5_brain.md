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

## Open

- Pitch sign in `MID_PLAYER_UPDATE` (bots aim level; vertical hits come from the weapon's spread and splash).
- Held weapons (Twister, Draco), Galaxion, grapple, armour pieces' value by kind.
- Only PM01 tested for M4/M5; a client-side look at the bots (`run-pair.ps1`).
