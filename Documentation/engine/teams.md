# Teams and game types

Teamplay, Conquer and scoring on the KPC server. Build kpc-3a03f879; RVAs per module (`object.lto` unless named); all entries `candidate`. `shell` = `g_pServerShell` `[0x16de60]`; player fields as in [players.md](players.md).

## Summary

- **Conquer is not an objective mode.** It is deathmatch with different kill values (leader +3, last place -3, others +1). No Conquer-only object class, no Conquer worlds (the REZ archives hold only `WORLDS/DEATHMATCH/PM01..PM10` for multiplayer), no client message; the only two game-type tests against a constant in `object.lto` are `== 2` at `0xf3e8a` and `0xfc3c3`.
- **Teamplay is a separate setting** (`teamplay`), independent of `gametype`: team DM = `gametype 1` + `teamplay 1|2`; team Conquer = `gametype 2` + `teamplay`.
- A player's team is `CPlayerObj+0x24c`, chosen by the client (no auto-assign or balancing found). Team score = sum of the members' frags `+0x250`.

## Game settings: Dedicated.exe → `shell+0x1d0`

`Dedicated.exe` Host (`0x3740`) reads console variables into a 0x1914-byte game-info block at `0x417248` and passes it with the start request (`+0x137c` pointer, `+0x1380` size 0x1914, `0x3b6c..0x3b7d`). `object.lto` copies it into `shell+0x1d0` at world start (`0xfdd10`: `SDE+4` returns pointer and size, `rep movsd` 0x645 dwords), after setting defaults.

| Block off | `shell` off | cfg variable (Dedicated.exe read) | Clamp / default | Meaning |
|---|---|---|---|---|
| +0x00 | +0x1d0 | `gametype` (`0x3867`) | none; names `0x13fed4`: 0 SinglePlayer, 1 Deathmatch, 2 Conquer, 3 Surgeon, 4 DeathTag | 0 = single player; only 2 has special code |
| +0x04 | +0x1d4 | `fraglimit` (`0x388e`) | < 0 → 0 | per player (teamplay 0) or per team total |
| +0x08 | +0x1d8 | `timelimit` (`0x38cb`) | minimum `[0x40f14c]` | minutes (`× [0x118750]` vs `GetTime`, `0xfc5be`) |
| +0x0c | +0x1dc | `suicide` | default 1.0 (`0xfdd16`) | SuicidePenalty (float) |
| +0x10 | +0x1e0 | `friendlykill` | default 2.0 (`0xfdd20`) | FriendlyKillPenalty (float) |
| +0x14 | +0x1e4 | `fovchange` (byte) | | |
| +0x18 | +0x1e8 | `maxclients` | | |
| +0x1c | +0x1ec | `autorespawn` | | |
| +0x20 | +0x1f0 | `teamplay` (`0x38aa`) | outside 0..3 → 0 | 0 off; 1 teammates (and self) take no damage from each other; 2 damage on, team kill penalised; 3 accepted, no special code |
| +0x24 | +0x1f4 | (none; default 0) | console 0..2 | RespawnMode |
| +0x28 | +0x1f8 | `spawntype` (`0x391b`) | outside 0..5 → 0 | RespawnType |
| +0x34 | +0x204 | `hand2hand` | | |
| +0x38 | +0x208 | `keepitems` | | |
| +0x3c | +0x20c | `start*` flags (`0x34e0`): gauntlets 1, belt 2, boots 4, shoulderplates 8, breastplate 0x10, mask 0x20, scourge 0x40, zero 0x80, magma 0x100, windblade 0x200, ultimate 0x400 | default 3 | start items |
| +0x40 | +0x210 | `maplist` entries, 50 × 0x7f chars; count at +0x1910 | | |

Server console commands in `object.lto` (sent from a client as `MID_CON_COMMAND`): `Teamplay` (`0xf9eb0`, sets +0x1f0, clamp 0..3), `GameType` (`0xf9f00`, **prints only, stores nothing**: "takes effect when the next level starts"), `FriendlyKillPenalty` (`0xfa040`), `SuicidePenalty` (`0xf9fe0`), `PlayerTeam` (`0xfa430`).

**Starting games on the dedicated server** (server.cfg lines; `fraglimit` > 0 required in teamplay, see below):

| Game | Lines |
|---|---|
| Team DM, no friendly fire | `"gametype" "1"`, `"teamplay" "1"`, `"fraglimit" "50"` |
| Team DM, friendly fire | `"gametype" "1"`, `"teamplay" "2"`, `"friendlykill" "2.0"` |
| Conquer | `"gametype" "2"`, `"teamplay" "0"`, any PM map |

Spawn points: `PlayerStart` (ClassDef `0x14a2a0`, size 0x1e4) has a `GameType` property (`0x14a2f0`, read at `0xf7710` → `+0x1d4`). Multiplayer respawn collects starts with `GameType != 0` (`0xf0a20(0, …)` from `0xf0ad0`); the fallback `0xf08a0` takes starts with `GameType == shell+0x1d0`. No team spawn points exist.

## Team of a player

| Item | Evidence |
|---|---|
| Field `CPlayerObj+0x24c` (dword, 0 in ctor `0xeebee`) | read by every team test below |
| On enter: `g_ClientData+0x10c` → `+0x24c` (`PreCreate` `0xef17c`) | client's 0x110-byte enter-world block |
| `MID_PLAYER_MULTIPLAYER_INIT` 0x17 (`0xf4be0`): last byte → `+0x24c`, value > 8 → 0 (`0xf4c68`) | name, title, hue `+0x258`, brightness `+0x25c` (→ colour `0xd69a0`, `SDE+0x19c`), team |
| Console `PlayerTeam n` (`0xfa430`): `+0x24c = n` unchecked | string `0x14ab00` |
| Names: `0x13fee8[team]` → `"Team %s"` (`0xfc579`): 0 Earth, 1 Wind, 2 Fire, 3 Water (4..7 read on into Alpha, Beta, Gamma, Epsilon) | `cshell.dll` has the same names and `PlayerTeam`/`Teamplay` strings |
| Sent to clients: byte `+0x24c` in player info (`0xf6191`, `0xfbf5c`) | |

No code assigns teams automatically: the only writers are the ctor, PreCreate, MP-init, `PlayerTeam` and load game (`0xf6734`). **Bot:** put the team in the enter-world block `+0x10c` (or write `+0x24c` before the first spawn).

## Damage and kill rules

| Rule | Code |
|---|---|
| Teamplay 1: no damage from self or a teammate | `OnDamage` `0xf3c08`: `shell+0x1f0 == 1` and (attacker == own object, or attacker player `+0x24c` == own `+0x24c`) → return |
| Kill value `0xfc380(killer, victim, bool *leader, bool *loser)` | teamplay 2 and killer ≠ victim and same team → `-ftol(FriendlyKillPenalty)`; else gametype 2 → Conquer value `0xfc2e0`; else self → `-ftol(SuicidePenalty)`; else +1 |
| Conquer value `0xfc2e0(killer, victim)` | self → -1; victim frags == max frags of all players → +3 (`*leader = 1`, obituary type 8); == min → -3 (`*loser = 1`, type 7); else +1 |
| Credit (`0xf3e7f..0xf3eea`) | multiplayer, attacker is a player: `killer+0x250 += value`, `MID_MULTI_ADD_FRAG` 0x49 (`0xfc270`), frag-limit check |
| Kills by non-players | no credit; victim loses nothing |

## Game end (`0xfc520`, every `Update` via `0xffbb8`; state `0x16da78`)

| Mode | Condition |
|---|---|
| teamplay 0 | `0xfc430` after each kill: `fraglimit > 0` and killer frags ≥ limit → `[0x16da78] = 1`, `+8` = winner HOBJECT |
| teamplay ≠ 0 | `0xfc470` each frame: per team (0..7) sum `+0x250` of present players; a team with sum ≥ `fraglimit` wins, `+0xc` = team. **No `fraglimit > 0` guard** (with 0 the game would end at once; not tested) |
| time | `timelimit > 0` and `GetTime - [+4] ≥ timelimit × [0x118750]` → end message |
| announce | message 5 (`0x101fc0(5, name)`) shown through `0xf8cf0`: winner name `+0x1e8`, or `"Team %s"`; time end uses message 6 |

State `0x16da78`: +0 ended, +1 announced, +2 time announced, +4 start time, +8 winner object, +0xc winning team.

Open: the meaning of `teamplay 3`; whether the client forces colours by team (changes.txt says so, not traced); block +0x2c/+0x30; the scale `[0x118750]` (presumably 60).

Addresses and their status: [symbols.md](symbols.md).
