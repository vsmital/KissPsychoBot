// Skill table and angle helpers follow OpenBlood2 src/server/bot_brain.cpp (Apache License 2.0,
// NOTICE.md); the weapon table is KPC's (Documentation/engine/weapons.md).
#include "dll/brain.h"
#include "dll/kpcbot.h"

#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

namespace
{
constexpr float kPi = 3.14159265f;

BotSettings load()
{
	BotSettings s;
	// reaction, aim error, turn rate, fire cone, vision, awareness, agility (OpenBlood2's levels).
	s.skills = {{
	    {1.8f, .3f, 2.f, .015f, 1200, .15f, .1f},
	    {1.15f, .17f, 3.2f, .025f, 1800, .3f, .3f},
	    {.5f, .065f, 6.f, .035f, 3000, .65f, .65f},
	    {.3f, .032f, 9.f, .05f, 4000, .85f, .85f},
	    {.2f, .018f, 12.f, .06f, 5000, 1.f, 1.f},
	}};
	char dir[MAX_PATH];
	if (!GetEnvironmentVariableA("LOCALAPPDATA", dir, sizeof dir))
		return s;
	char path[MAX_PATH + 32];
	_snprintf_s(path, _TRUNCATE, "%s\\kpcbot\\kpcbot.ini", dir);
	FILE *f = nullptr;
	if (fopen_s(&f, path, "r") || !f)
		return s;
	BotSettings out = s;
	char line[256];
	int n = 0;
	bool ok = true;
	while (fgets(line, sizeof line, f) && ok) {
		++n;
		if (char *h = strchr(line, '#'))
			*h = 0;
		char key[64], value[64];
		if (sscanf_s(line, " %63[^= \t] = %63s", key, (unsigned)sizeof key, value, (unsigned)sizeof value) != 2)
			continue;
		float v = static_cast<float>(atof(value));
		static const struct {
			const char *name;
			float BotSkill::*member;
			float low, high;
		} fields[] = {{"reaction", &BotSkill::reaction, .05f, 5},  {"aim_error", &BotSkill::aim_error, 0, .6f},
		              {"turn_rate", &BotSkill::turn_rate, .5f, 30}, {"fire_cone", &BotSkill::fire_cone, 0, .5f},
		              {"vision", &BotSkill::vision, 200, 10000},    {"awareness", &BotSkill::awareness, 0, 1},
		              {"agility", &BotSkill::agility, 0, 1}};
		if (!_stricmp(key, "skill")) {
			ok = v >= 1 && v <= 5;
			out.skill = static_cast<unsigned>(v);
			continue;
		}
		const char *dot = strchr(key, '.');
		ok = false;
		if (dot && dot == key + 1 && key[0] >= '1' && key[0] <= '5')
			for (auto &fd : fields)
				if (!_stricmp(dot + 1, fd.name) && v >= fd.low && v <= fd.high) {
					out.skills[key[0] - '1'].*fd.member = v;
					ok = true;
				}
		if (!_stricmp(key, "teams")) {
			ok = v >= 2 && v <= 4;
			out.teams = static_cast<unsigned>(v);
		}
		if (!_stricmp(key, "characters")) {
			const char *eq = strchr(line, '=');
			ok = eq && bot_character_list(eq + 1, out);
			continue;
		}
		if (!_stricmp(key, "spectators")) {
			ok = (v == 0 || v == 1) && value[0] >= '0' && value[0] <= '1';
			out.spectators = v == 1;
		}
		if (!_stricmp(key, "bots")) {
			ok = v >= 0 && v <= 15;
			out.bots = static_cast<unsigned>(v);
		}
	}
	fclose(f);
	if (!ok) {
		kp_log("bots: %s line %d not understood: settings file ignored", path, n);
		return s;
	}
	kp_log("bots: settings from %s (default skill %u, bots %u, spectators %d)", path, out.skill, out.bots,
	       out.spectators);
	return out;
}

// `+bots N` and `+bot_skill N` on the game's command line, or on kpcbot-launch's (KPCBOT_ARGS: psycho.exe
// builds client.exe's command line itself), override the settings file. The engine also sets them as
// console variables, which nothing reads.
void command_line(BotSettings &s)
{
	static char args[2048];
	_snprintf_s(args, _TRUNCATE, "%s ", GetCommandLineA());
	size_t n = strlen(args);
	GetEnvironmentVariableA("KPCBOT_ARGS", args + n, static_cast<DWORD>(sizeof args - n));
	const char *line = args;
	for (const char *p = line; (p = strstr(p, "+bot")) != nullptr; ++p) {
		int v = 0;
		if (sscanf_s(p, "+bots %d", &v) == 1 && v >= 0 && v <= 15)
			s.bots = static_cast<unsigned>(v);
		else if (sscanf_s(p, "+bot_skill %d", &v) == 1 && v >= 1 && v <= 5)
			s.skill = static_cast<unsigned>(v);
		else if (sscanf_s(p, "+bot_spectators %d", &v) == 1 && (v == 0 || v == 1))
			s.spectators = v == 1;
		else {
			char list[128];
			if (sscanf_s(p, "+bot_characters %127s", list, (unsigned)sizeof list) == 1 && !bot_character_list(list, s))
				kp_log("bots: +bot_characters %s not understood", list);
		}
	}
}
} // namespace

namespace
{
const char *const kCharacterNames[4] = {"The Starbearer", "The Beast King", "The Celestial", "The Demon"}; // object.lto 0x13ff28
}

const char *bot_character_name(int character)
{
	return character >= 0 && character < 4 ? kCharacterNames[character] : "No Title";
}

int bot_character(const char *text)
{
	char t[64];
	size_t n = 0;
	for (const char *p = text; *p && n < sizeof t - 1; ++p)
		if (*p != ' ' && *p != '\t')
			t[n++] = static_cast<char>(tolower(static_cast<unsigned char>(*p)));
	t[n] = 0;
	if (n == 1 && t[0] >= '0' && t[0] <= '3')
		return t[0] - '0';
	const char *p = !strncmp(t, "the", 3) && n > 3 ? t + 3 : t;
	static const char *const keys[4] = {"starbearer", "beastking", "celestial", "demon"};
	for (int i = 0; i < 4; ++i)
		if (!strcmp(p, keys[i]))
			return i;
	return -1;
}

bool bot_character_list(const char *text, BotSettings &s)
{
	char buf[256];
	strncpy_s(buf, text, _TRUNCATE);
	if (char *h = strchr(buf, '#'))
		*h = 0;
	unsigned n = 0;
	char *next = nullptr;
	for (char *w = strtok_s(buf, ",\r\n", &next); w; w = strtok_s(nullptr, ",\r\n", &next)) {
		while (*w == ' ' || *w == '\t')
			++w;
		if (!*w)
			continue;
		int c = bot_character(w);
		if (c < 0 || n >= s.characters.size())
			return false;
		s.characters[n++] = c;
	}
	if (!n)
		return false;
	s.character_count = n;
	return true;
}

const BotSettings &bot_settings()
{
	static BotSettings s = [] {
		BotSettings t = load();
		command_line(t);
		return t;
	}();
	return s;
}

float bot_angle(float a, float b)
{
	float d = fmodf(a - b, 2 * kPi);
	if (d > kPi)
		d -= 2 * kPi;
	else if (d < -kPi)
		d += 2 * kPi;
	return d;
}

float bot_turn(float current, float wanted, float step)
{
	float d = bot_angle(wanted, current);
	return bot_angle(fabsf(d) <= step ? wanted : current + (d > 0 ? step : -step), 0);
}

const BotWeapon *bot_weapon(uint8_t id)
{
	// From weapons.md (refire, range, ammo per shot); preference and band are bot tuning.
	// id, name, preference, near, far, speed, refire, melee, splash, ammo type, aflags, held; ammo per shot below.
	// Twister reaches 104 in a 45-degree cone, the Draco beam about 520 (drooping 125), Galaxion's vortex
	// (radius 192) opens at the aimed world surface: aflags 0x20 carries its own position and direction.
	static const BotWeapon table[] = {
	    {2, "Fists", .1f, 0, 85, 0, .16f, true, false, 0, 0},
	    {3, "BeastClaws", .3f, 0, 90, 0, .2f, true, false, 0, 0},
	    {4, "Punisher", .6f, 0, 115, 0, .66f, true, false, 0, 0},
	    {5, "Thornblade", .5f, 0, 100, 0, .6f, true, false, 0, 0},
	    {7, "Scourge", .7f, 100, 1500, 0, .66f, false, false, 0x14, 0},
	    {8, "MagmaCannon", .8f, 0, 600, 0, 1.53f, false, false, 0x11, 0},
	    {9, "ZeroCannon", .75f, 0, 1800, 0, .1f, false, false, 0x12, 0},
	    {10, "Windblade", .85f, 250, 1200, 1024, .7f, false, true, 0x13, 0},
	    {13, "SpiritLance", .9f, 200, 3000, 0, .1f, false, false, 0x14, 0},
	    {14, "Stargaze", .95f, 250, 1100, 0, 1.56f, false, false, 0x12, 0}, // 800*(1-d/2000)^2 after 1 s: 160 at 1100
	    {6, "Twister", .65f, 0, 110, 0, .1f, true, false, 0, 0, true}, // sphere 104 from the eye touching the body
	    {11, "Draco", .92f, 0, 450, 0, .1f, false, false, 0x11, 0, true},
	    {12, "Galaxion", .7f, 500, 1500, 0, 1.03f, false, true, 0x13, 0x20}, // vacuum pulls from 1000: the shooter too
	};
	for (auto &w : table)
		if (w.id == id)
			return &w;
	return nullptr;
}

int bot_ammo_per_shot(uint8_t id)
{
	switch (id) {
	case 7: return 3;
	case 8: return 4;
	case 9: return 1;
	case 10: return 5;
	case 13: return 80;
	case 14: return 80;
	case 11: return 12;
	case 12: return 80;
	default: return 0;
	}
}

float bot_weapon_score(const BotWeapon &w, float distance)
{
	if (distance > w.far_ * (w.melee ? 1.1f : 1.0f))
		return 0; // `far_` is within the weapon's reach (weapons.md): beyond it shots are wasted
	float s = w.preference;
	if (distance < w.near_) {
		if (w.splash)
			return 0; // splash and vortex weapons hurt the shooter inside `near_`
		s *= .7f;
	}
	else if (distance > w.far_)
		s *= .5f;
	return s;
}
