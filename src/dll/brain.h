// Bot judgement that does not touch the engine: skill levels, the settings file, weapon use, angles.
#pragma once
#include <array>
#include <cstdint>
#include <string>

struct BotSkill {
	float reaction;  // seconds from first sight to the first shot
	float aim_error; // radians of aim noise, resampled several times a second
	float turn_rate; // radians per second the view may turn
	float fire_cone; // extra radians of tolerated aim error before firing
	float vision;    // units a bot can see an enemy at
	float awareness; // 0..1: how readily items are wanted
	float agility;   // 0..1: how much a fighting bot strafes and jumps
};
using BotSkillTable = std::array<BotSkill, 5>;

// %LOCALAPPDATA%\kpcbot\kpcbot.ini: `skill=1..5` (default level for new bots), `teams=2..4`,
// and `level.field=value` overrides of the table (e.g. `1.reaction=1.5`). '#' starts a comment.
struct BotSettings {
	BotSkillTable skills;
	unsigned skill = 3;
	unsigned teams = 2; // team games: bots join the emptiest of the first `teams` teams (2..4)
	unsigned bots = 0;  // bots added when a multiplayer world starts (0..15)
};
const BotSettings &bot_settings(); // loaded once; a bad file keeps the defaults and is logged

// How a bot uses one weapon (Documentation/engine/weapons.md).
struct BotWeapon {
	uint8_t id;
	const char *name;
	float preference;     // higher first among usable weapons
	float near_, far_;    // preferred distance band
	float speed;          // projectile speed; 0 hitscan or melee
	float refire;         // seconds between attack messages
	bool melee, splash;
	uint8_t ammo_type;    // 0: none needed
	uint8_t aflags;       // MID_WEAPON_ATTACK flags the client's weapon sends
	bool held;            // 0x31 starts, 0x32 stops (Draco, Twister); aimed by the view angles in 0x11
};
const BotWeapon *bot_weapon(uint8_t id);
int bot_ammo_per_shot(uint8_t id);
float bot_weapon_score(const BotWeapon &w, float distance); // 0 when unusable there

float bot_angle(float a, float b);                    // shortest a - b in [-pi, pi]
float bot_turn(float current, float wanted, float step);
