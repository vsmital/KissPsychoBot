// Bots as engine clients with no connection (Documentation/engine/clients.md): server.dll's own
// CreateClient builds the record, so the game's OnAddClient / OnClientEnterWorld make the player.
// Dedicated.exe (server.dll) only for now; runs on the main thread (console command, shell Update).
#include "dll/kpcbot.h"
#include "dll/brain.h"
#include "dll/nav.h"

#include <algorithm>
#include <unordered_set>
#include <string>
#include <utility>
#include <vector>

#include <limits.h>
#include <math.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>

namespace
{
// The server code: server.dll (Dedicated.exe) or its copy built into client.exe (the in-game host);
// same record and packet layouts (Documentation/engine/clients.md). RVAs of build kpc-3a03f879.
struct ServerCode {
	const char *module, *sha256;
	uintptr_t global;        // CServerMgr *
	uintptr_t create_client; // cdecl Client *(server, conn, isLocal)
	uintptr_t remove_client; // cdecl void(server, client)
};
constexpr ServerCode kServerCodes[] = {
    {"server.dll", "93178237bf15f09b5f9316232309d30df623a9c62cc296874dd83c51aa5e40bf", 0x4e3d0, 0x1e3df, 0x1e94b},
    {"client.exe", "16131ccf2f80a7569a347f8311158b38bab816e6d08a0c1d9a6e861df472f156", 0xacc6c, 0x546e0, 0x550b0},
};
constexpr int kWorldFile = 0x1a4; // CServerMgr: current world file entry; its name at +0x16 ("worlds/x/PM01.dat")
// CServerMgr
constexpr int kClientList = 0x2f8; // sentinel node; first node at +0x2fc (node+4 = next, node+8 = client)
// Client record (0x2d8 bytes)
constexpr int kClientData = 0x0c, kClientDataLen = 0x10;
constexpr int kUserData = 0x2a8, kPlayer = 0x2a4, kId = 0x2ac, kState = 0x2b0, kFlags = 0x2b8, kConn = 0x2c0;
constexpr uint32_t kGotHello = 0x100, kLocal = 2;
constexpr uint32_t kInWorld = 3;
constexpr uint8_t kMultiplayerInit = 0x17;
// Client messages (Documentation/engine/players.md; formats as recorded from a real client 2026-12-10).
constexpr uint8_t kStarTrigger = 0x6e; // MID_UFLAG2_WP_TRIGGER: one object, clears its user flags2 0x4000000
constexpr uint8_t kPlayerPosition = 0x10, kPlayerUpdate = 0x11, kPlayerReady = 0x15, kWeaponSelectReady = 0x2d, kWeaponAttack = 0x31;
// CPlayerObj fields
constexpr int kMaxHealth = 0x1c8;
constexpr int kObjHandle = 0x08, kMoveCode = 0x1b0, kPlayerState = 0x198, kYaw = 0xfc, kHealth = 0x1cc, kFrags = 0x250;
constexpr uint32_t kAlive = 1;
// ServerDE function pointers (cdecl)
constexpr int kGetObjectPos = 0x1d0, kIsCommandOn = 0x134, kGetObjectFlags = 0x1f8;
constexpr uint32_t kFlagSolid = 0x2000;
// IsCommandOn ids (players.md, default.cfg AddAction)
constexpr int kCommandForward = 0, kCommandBackward = 1, kCommandStrafeLeft = 3, kCommandStrafeRight = 4, kCommandFire = 31;
constexpr float kTurnRate = 1.2f, kSendInterval = 1.0f / 30;
constexpr float kMinGroundNormal = 0.76f; // steeper ground slides (movement.md)

// Game client data as a real client sends it (272 bytes, recorded 2026-12-10): name at +4, title at +0x83.
constexpr size_t kDataLen = 272;

struct Vec {
	float x, y, z;
};

struct Bot {
	void *client;
	void *player; // the game's CPlayerObj (BaseClass *); hObject at +8
	Vec pos, vel;
	uint8_t move_code;
	bool on_ground, spawned, test_spot_done;
	float yaw, send_timer, log_timer, fire_timer;
	float burst; // time left of a rapid-fire burst (Zero Cannon), as a player holds the trigger
	uint32_t shots, last_pstate;
	float dead_time;
	int last_frags;
	bool fire_held; // the bot's Fire command, as IsCommandOn reports it
	float attack_hold; // Fire held after a shot: the server plays the torso's Attack animation while it is on
	char data[kDataLen];
	char name[32];
	bool init_sent;
	bool new_world;   // a world started and the engine has not put the bot in it yet
	// Hit probe (diagnostic): a shot's target, its health and state then, read again 1.5 s later.
	void *probe_target;
	float probe_health, probe_min; // health at the shot; lowest since (0 once dead)
	float probe_dist, probe_self;  // distance at the shot; the shooter's own lowest health since
	float star_confirm;            // seconds until the Stargaze targets are confirmed (0: none pending)
	double probe_at;
	uint8_t probe_weapon;
	// Navigation (route over the world's graph).
	bool jump_wanted, teleport_flag;
	std::vector<uint32_t> path;
	std::vector<uint32_t> avoid; // nodes the bot failed to reach since its last node reached
	// Brain (M4).
	unsigned skill;
	float view_yaw, view_pitch, move_yaw;
	float sense_timer, noise_timer, noise_yaw, noise_pitch, strafe_timer, strafe, chase_time;
	void *enemy;          // the game player being fought, or null
	Vec enemy_pos, enemy_vel, last_seen;
	float enemy_seen;     // seconds the enemy has been continuously visible
	bool enemy_visible;
	uint8_t weapon;       // weapon id in hand (0: choose one)
	float weapon_timer;
	std::vector<double> item_free_at; // per world object: when this bot expects the item back
	int item_goal;                    // world object index being fetched, -1 none
	Vec correction;                   // last server correction (got - want), for stuck reports
	bool route_drop;                  // following a graph drop or jump link: leaving the ledge is intended
	float pursue_timer;               // until the next pursuit replan
	bool holding, hold_wanted;        // held weapon attacking; wanted this tick
	float hold_grace;                 // time the hold conditions have failed while holding
	float hold_time, hold_health, hold_dist; // diagnostics of the current hold: duration, target health at start, distance sum
	uint32_t hold_ticks;
	bool first_shot;                  // no shot yet with the weapon in hand (logged)
	uint8_t grapple;                  // 0 none, 1 pulled toward grapple_at, 2 released (falling to the link's end)
	Vec grapple_at;
	float grapple_speed, grapple_time, grapple_blocked;
	uint32_t grapple_edge;
	uint32_t grapples;                // grapples completed (landed)
	std::unordered_set<uint32_t> route_block; // blocked plus the world's solid-model links, for route()
	std::vector<uint32_t> recent;     // the last nodes reached: reaching one again is not progress
	std::unordered_set<uint32_t> blocked; // graph edges this bot failed on, skipped until blocked_until
	double blocked_until;
	uint32_t goal;        // route goal node (UINT32_MAX: none)
	size_t next;
	float progress_timer, best_dist, stuck_time, idle_time;
	uint32_t goals, replans, stucks;
};

HMODULE g_engine;
const ServerCode *g_code;
Bot g_bots[16];

template <typename T> T &field(void *p, int off)
{
	return *reinterpret_cast<T *>(static_cast<uint8_t *>(p) + off);
}

void *server()
{
	return g_engine ? *reinterpret_cast<void **>(reinterpret_cast<uintptr_t>(g_engine) + g_code->global) : nullptr;
}

bool listed(void *srv, void *client)
{
	uint8_t *sentinel = static_cast<uint8_t *>(srv) + kClientList;
	for (void *n = field<void *>(srv, kClientList + 4); n && n != sentinel; n = field<void *>(n, 4))
		if (field<void *>(n, 8) == client)
			return true;
	return false;
}
} // namespace

void kp_bots_attach(HMODULE module)
{
	char hex[65];
	if (!kp_sha256_module(module, hex)) {
		kp_log("bots: cannot hash the server module, bots disabled");
		return;
	}
	for (auto &c : kServerCodes)
		if (!strcmp(hex, c.sha256)) {
			g_engine = module;
			g_code = &c;
			kp_log("bots: server code of %s known", c.module);
			return;
		}
	kp_log("bots: server module build %s unknown, bots disabled", hex);
}

// The loaded world's name ("worlds/deathmatch/PM01"), from the server manager; empty before a world.
bool world_file(char *out, size_t n)
{
	void *srv = server();
	if (!srv)
		return false;
	__try {
		void *entry = field<void *>(srv, kWorldFile);
		void *rec = entry ? *static_cast<void **>(entry) : nullptr;
		if (!rec)
			return false;
		const char *name = static_cast<const char *>(rec) + 0x16;
		uint16_t len = field<uint16_t>(rec, 0x14);
		if (len < 2 || len > n || name[len - 1])
			return false;
		memcpy(out, name, len);
		return true;
	} __except (EXCEPTION_EXECUTE_HANDLER) {
		return false;
	}
}

std::string kp_bots_world_name()
{
	char name[264];
	if (!world_file(name, sizeof name))
		return {};
	std::string s = name;
	if (s.size() > 4 && !_stricmp(s.c_str() + s.size() - 4, ".dat"))
		s.resize(s.size() - 4);
	return s;
}

bool kp_bot_add(const char *name, unsigned skill, char *msg, size_t n, int character_wanted)
{
	void *srv = server();
	if (!g_code) {
		_snprintf_s(msg, n, _TRUNCATE, "server code build unknown: no bots");
		return false;
	}
	if (!srv) {
		_snprintf_s(msg, n, _TRUNCATE, "no server running");
		return false;
	}
	if (!kp_shell() || !kp_server_de()) {
		_snprintf_s(msg, n, _TRUNCATE, "game code not hooked (unknown object.lto build?): no bots");
		return false;
	}
	for (Bot &s : g_bots)
		if (s.client && !_stricmp(s.name, name)) {
			_snprintf_s(msg, n, _TRUNCATE, "a bot named '%s' is already in", name);
			return false;
		}
	Bot *b = nullptr;
	for (Bot &s : g_bots)
		if (!s.client) {
			b = &s;
			break;
		}
	if (!b) {
		_snprintf_s(msg, n, _TRUNCATE, "bot slots full");
		return false;
	}
	*b = Bot{};
	// Character (client data +0, player +0x264): asked for, else the settings' list by slot (default all
	// four in turn). Each starts with its own melee weapon and picks up only its own character weapon
	// (weapons.md, items.md).
	static const uint8_t melee[4] = {5, 3, 6, 4}; // Thornblade, BeastClaws, Twister, Punisher
	const BotSettings &set = bot_settings();
	uint32_t character = character_wanted >= 0 && character_wanted < 4
	                         ? static_cast<uint32_t>(character_wanted)
	                         : static_cast<uint32_t>(set.characters[static_cast<size_t>(b - g_bots) % set.character_count]);
	memcpy(b->data, &character, 4);
	b->weapon = melee[character]; // MID_WEAPON_SELECTREADY after entering
	b->goal = UINT32_MAX;
	b->item_goal = -1;
	b->skill = skill;
	strncpy_s(b->name, name, _TRUNCATE);
	strncpy_s(b->data + 4, 0x7f, name, _TRUNCATE);
	strcpy_s(b->data + 0x83, 0x7f, bot_character_name(static_cast<int>(character))); // character name (players.md)
	float one = 1.0f;
	memcpy(b->data + 0x108, &one, 4);
	using CreateFn = void *(__cdecl *)(void *, void *, int);
	void *c = reinterpret_cast<CreateFn>(reinterpret_cast<uintptr_t>(g_engine) + g_code->create_client)(srv, nullptr, 0);
	if (!c) {
		_snprintf_s(msg, n, _TRUNCATE, "CreateClient failed");
		return false;
	}
	b->client = c;
	field<void *>(c, kClientData) = b->data;
	field<uint32_t>(c, kClientDataLen) = kDataLen;
	field<uint32_t>(c, kFlags) |= kGotHello;
	_snprintf_s(msg, n, _TRUNCATE, "bot '%s' added: client %p id %u state %u", name, c, field<uint16_t>(c, kId),
	            field<uint32_t>(c, kState));
	return true;
}

int kp_bot_kick_all()
{
	void *srv = server();
	int k = 0;
	for (Bot &b : g_bots) {
		if (!b.client)
			continue;
		if (srv && listed(srv, b.client)) {
			using RemoveFn = void(__cdecl *)(void *, void *);
			reinterpret_cast<RemoveFn>(reinterpret_cast<uintptr_t>(g_engine) + g_code->remove_client)(srv, b.client);
			k++;
		}
		b.client = nullptr;
	}
	return k;
}

namespace
{
// A player in spectator mode is not solid (players.md, spectator mode).
bool spectating(void *player)
{
	void *sde = kp_server_de();
	if (!sde || !bot_settings().spectators)
		return false;
	using Fn = uint32_t(__cdecl *)(void *);
	return !(field<Fn>(sde, kGetObjectFlags)(field<void *>(player, kObjHandle)) & kFlagSolid);
}

Vec object_pos(void *player)
{
	Vec v = {};
	void *sde = kp_server_de();
	if (sde && player) {
		using Fn = void(__cdecl *)(void *, Vec *);
		field<Fn>(sde, kGetObjectPos)(field<void *>(player, kObjHandle), &v);
	}
	return v;
}

void send_update(Bot &b)
{
	KpMessage m;
	kp_msg_begin(&m);
	kp_msg_put(&m, static_cast<uint16_t>(1)); // flags: view angles and position follow
	kp_msg_put(&m, -b.view_pitch);            // pitch, radians, negative = up (movement.md); aims held and melee weapons
	kp_msg_put(&m, b.yaw);
	kp_msg_put(&m, Vec{b.pos.x, b.pos.y + 34, b.pos.z}); // camera: origin of held and melee attacks
	kp_msg_deliver(b.client, kPlayerUpdate, &m);
}

// ServerDE+0x134 IsCommandOn(HCLIENT, command): the engine keeps a connected client's command state;
// for a bot we answer from the bot (a dead player respawns on Fire or Use, object.lto 0xef960).
using IsCommandOnFn = int(__cdecl *)(void *client, int command);
IsCommandOnFn g_is_command_on;

// Test only: KPCBOT_SPECTATE=1 makes human players watchers: bots do not target them, and a dead one
// respawns at once (as if pressing Fire), so a client can see the bots.
bool spectate()
{
	static bool on = GetEnvironmentVariableA("KPCBOT_SPECTATE", nullptr, 0) != 0;
	return on;
}

bool is_bot_player(void *player)
{
	for (Bot &b : g_bots)
		if (b.client && b.player == player)
			return true;
	return false;
}

int __cdecl kp_is_command_on(void *client, int command)
{
	for (Bot &b : g_bots)
		if (b.client && b.client == client) {
			// The server picks the body animation from the movement commands (players.md, body animation):
			// any of Forward/Backward/Strafe gives Run, none gives Stand. A moving bot holds the keys of its
			// movement relative to the way it faces (yaw: forward (sin, cos), right (cos, -sin), left-handed
			// axes); a diagonal holds two, as a player's would.
			float speed = sqrtf(b.vel.x * b.vel.x + b.vel.z * b.vel.z);
			if (speed > 40.0f && command != kCommandFire) {
				float f = (b.vel.x * sinf(b.yaw) + b.vel.z * cosf(b.yaw)) / speed;
				float r = (b.vel.x * cosf(b.yaw) - b.vel.z * sinf(b.yaw)) / speed;
				switch (command) {
				case kCommandForward: return f > .38f;
				case kCommandBackward: return f < -.38f;
				case kCommandStrafeRight: return r > .38f;
				case kCommandStrafeLeft: return r < -.38f;
				}
			}
			return command == kCommandFire && b.fire_held;
		}
	if (spectate() && command == kCommandFire) {
		void *p = field<void *>(client, kUserData);
		if (p && field<uint32_t>(p, kPlayerState) != kAlive)
			return 1;
	}
	return g_is_command_on(client, command);
}

void hook_commands()
{
	void *sde = kp_server_de();
	if (!sde)
		return;
	IsCommandOnFn &slot = field<IsCommandOnFn>(sde, kIsCommandOn);
	if (slot == kp_is_command_on)
		return;
	g_is_command_on = slot;
	slot = kp_is_command_on;
	kp_log("bots: ServerDE IsCommandOn wrapped (was %p)", reinterpret_cast<void *>(g_is_command_on));
}

// The game player of the first connected (human) client in the world, or null.
void *first_human()
{
	void *srv = server();
	uint8_t *sentinel = static_cast<uint8_t *>(srv) + kClientList;
	for (void *n = field<void *>(srv, kClientList + 4); n && n != sentinel; n = field<void *>(n, 4)) {
		void *c = field<void *>(n, 8);
		if (field<void *>(c, kConn) && field<uint32_t>(c, kState) == kInWorld && field<void *>(c, kUserData))
			return field<void *>(c, kUserData);
	}
	return nullptr;
}

// The nearest living game player other than the bot's own (human or bot), or null.
void *nearest_player(const Bot &b)
{
	void *srv = server();
	uint8_t *sentinel = static_cast<uint8_t *>(srv) + kClientList;
	void *best = nullptr;
	float best_d = 1e30f;
	for (void *n = field<void *>(srv, kClientList + 4); n && n != sentinel; n = field<void *>(n, 4)) {
		void *c = field<void *>(n, 8);
		void *p = field<void *>(c, kUserData);
		if (field<uint32_t>(c, kState) != kInWorld || !p || p == b.player ||
		    field<uint32_t>(p, kPlayerState) != kAlive)
			continue;
		Vec v = object_pos(p);
		float d = (v.x - b.pos.x) * (v.x - b.pos.x) + (v.z - b.pos.z) * (v.z - b.pos.z);
		if (d < best_d) {
			best_d = d;
			best = p;
		}
	}
	return best;
}

// MID_WEAPON_ATTACK as the client's weapon sends it (cshell.dll 0x96fd0): byte 0xff, origin, direction,
// flags 0. One message per shot; the server drops shots inside the weapon's refire time.
void fire(Bot &b, Vec origin, Vec dir, uint8_t aflags = 0)
{
	KpMessage m;
	kp_msg_begin(&m);
	kp_msg_put(&m, static_cast<uint8_t>(0xff));
	kp_msg_put(&m, origin);
	kp_msg_put(&m, dir);
	kp_msg_put(&m, aflags);
	if (aflags & 0x20) { // Galaxion traces from these, not from the origin above (weapons.md)
		kp_msg_put(&m, origin);
		kp_msg_put(&m, dir);
	}
	kp_msg_deliver(b.client, kWeaponAttack, &m);
}

// Test only: KPCBOT_TESTSPOT="x y z", or "near[:distance]" for 200 (or distance) units in front of the first human player once
// one is in the world, teleports the bot there once (MID_PLAYER_POSITION flag 8 = teleport).
void test_spot(Bot &b, uint8_t code)
{
	char spot[64];
	if (b.test_spot_done || !GetEnvironmentVariableA("KPCBOT_TESTSPOT", spot, sizeof spot))
		return;
	Vec t;
	if (!_strnicmp(spot, "near", 4)) {
		float d = spot[4] == ':' ? static_cast<float>(atof(spot + 5)) : 200.0f;
		void *human = first_human();
		if (!human)
			human = nearest_player(b);
		static DWORD seen;
		if (!human) {
			seen = 0;
			return;
		}
		if (!seen)
			seen = GetTickCount();
		if (GetTickCount() - seen < 3000) // until the human has spawned
			return;
		Vec h = object_pos(human);
		float yaw = field<float>(human, kYaw);
		t = {h.x + sinf(yaw) * d, h.y, h.z + cosf(yaw) * d};
	} else if (sscanf_s(spot, "%f %f %f", &t.x, &t.y, &t.z) == 3) {
		t.z -= 90.0f * static_cast<float>(&b - g_bots); // bots side by side
	} else {
		return;
	}
	b.test_spot_done = true;
	KpMessage m;
	kp_msg_begin(&m);
	kp_msg_put(&m, code);
	kp_msg_put(&m, t);
	for (int i = 0; i < 3; i++)
		kp_msg_put(&m, static_cast<int16_t>(0));
	kp_msg_put(&m, static_cast<uint8_t>(0x09));
	kp_msg_deliver(b.client, kPlayerPosition, &m);
	b.pos = object_pos(b.player);
	kp_log("bots: '%s' test spot (%.0f %.0f %.0f) -> at (%.0f %.0f %.0f)", b.name, t.x, t.y, t.z, b.pos.x, b.pos.y,
	       b.pos.z);
}

// Client-side physics as the game client runs it (movement.md): ground acceleration 10, air 2.5,
// gravity, slide along walls, step up to kStepHeight, stick to ground down steps. Collision is the
// world's main BSP (nav.h); the server then moves the object through the engine's own collision.
using OpenBlood2::CollisionHit;
using OpenBlood2::CollisionQuery;

DVector dv(Vec v) { return {v.x, v.y, v.z}; }

bool sweep(const KpNav &nav, Vec from, Vec to, CollisionHit &hit)
{
	const DVector half = {kBodyHalfX, kBodyHalfY, kBodyHalfX};
	return nav.collision.sweep(dv(from), dv(to), half, hit, 0.01, OpenBlood2::StartOverlap::Leave) ==
	       CollisionQuery::Hit;
}

// Slide move: up to 3 planes. Returns the end position; `ground` set when a walkable floor was hit.
Vec slide(const KpNav &nav, Vec pos, Vec delta, bool &ground)
{
	for (int i = 0; i < 3; ++i) {
		float len = sqrtf(delta.x * delta.x + delta.y * delta.y + delta.z * delta.z);
		if (len < 0.001f)
			break;
		Vec to = {pos.x + delta.x, pos.y + delta.y, pos.z + delta.z};
		CollisionHit hit;
		if (!sweep(nav, pos, to, hit))
			return to;
		float f = static_cast<float>(hit.fraction) - 0.05f / len;
		if (f > 0)
			pos = {pos.x + delta.x * f, pos.y + delta.y * f, pos.z + delta.z * f};
		float rest = 1 - (f > 0 ? f : 0);
		Vec n = {hit.normal.x, hit.normal.y, hit.normal.z};
		if (n.y >= kMinGroundNormal)
			ground = true;
		Vec r = {delta.x * rest, delta.y * rest, delta.z * rest};
		float d = r.x * n.x + r.y * n.y + r.z * n.z;
		delta = {r.x - n.x * d, r.y - n.y * d, r.z - n.z * d};
	}
	return pos;
}

// Whether a standing body at `at` has floor within a survivable fall below it (fall damage starts at 510).
bool floor_below(const KpNav &nav, Vec at)
{
	CollisionHit hit;
	return sweep(nav, {at.x, at.y + 4, at.z}, {at.x, at.y - 500, at.z}, hit);
}

Vec physics(Bot &b, const KpNav *nav, Vec wish, float t)
{
	KpProfScope prof(kProfPhysics);
	float k = (b.on_ground ? 10.0f : 2.5f) * t;
	if (k > 1)
		k = 1;
	b.vel.x += (wish.x - b.vel.x) * k;
	b.vel.z += (wish.z - b.vel.z) * k;
	if (b.on_ground && b.jump_wanted) {
		// A jump off the route must land on floor: the point 0.6 s ahead at the current speed.
		Vec land = {b.pos.x + b.vel.x * .6f, b.pos.y, b.pos.z + b.vel.z * .6f};
		if (b.route_drop || !nav || floor_below(*nav, land)) {
			b.vel.y = kJumpSpeed;
			b.on_ground = false;
		}
	}
	b.jump_wanted = false;
	if (!nav) {
		b.vel.y -= kGravity * t;
		if (b.vel.y < -2000)
			b.vel.y = -2000;
		return {b.pos.x + b.vel.x * t, b.pos.y + b.vel.y * t, b.pos.z + b.vel.z * t};
	}
	Vec pos = b.pos;
	Vec flat = {b.vel.x * t, 0, b.vel.z * t};
	bool ground = false;
	if (b.on_ground) {
		// Walk: plain slide, or up a step, across and down; keep the one that goes farther.
		bool g1 = false, g2 = false;
		Vec a = slide(*nav, pos, flat, g1);
		Vec up = slide(*nav, pos, {0, kStepHeight, 0}, g2);
		Vec across = slide(*nav, up, flat, g2);
		g2 = false;
		Vec down = slide(*nav, across, {0, -(up.y - pos.y) - 1, 0}, g2);
		float da = (a.x - pos.x) * (a.x - pos.x) + (a.z - pos.z) * (a.z - pos.z);
		float dd = (down.x - pos.x) * (down.x - pos.x) + (down.z - pos.z) * (down.z - pos.z);
		pos = g2 && dd > da + 1 ? down : a;
		// Never walk off into a pit or a fall that hurts, unless the route's drop link leads there.
		// (Only when the probe finds the floor under the bot itself: elsewhere it is not trusted.)
		if (!b.route_drop && !floor_below(*nav, pos) && floor_below(*nav, b.pos)) {
			pos = b.pos;
			b.vel.x = b.vel.z = 0;
		}
		// Stay on the ground down steps and slopes; else start falling.
		Vec stick = slide(*nav, pos, {0, -kStepHeight, 0}, ground);
		if (ground) {
			pos = stick;
			b.vel.y = 0;
		} else {
			b.on_ground = false;
		}
	} else {
		b.vel.y -= kGravity * t;
		if (b.vel.y < -2000)
			b.vel.y = -2000;
		pos = slide(*nav, pos, {flat.x, b.vel.y * t, flat.z}, ground);
		if (ground && b.vel.y <= 0) {
			b.on_ground = true;
			b.vel.y = 0;
		} else if (ground) {
			b.vel.y = 0; // head hit a slope above
		}
	}
	return pos;
}

// Roaming over the graph (M3): a random goal in the bot's component, A* route, steer at the next
// node, jump on jump edges, replan when progress stops.
uint32_t start_node(const KpNav &nav, Vec pos, const std::vector<uint32_t> &avoid)
{
	std::vector<uint32_t> near_nodes;
	nav.graph.near(dv(pos), near_nodes);
	for (uint32_t n : near_nodes) {
		if (std::find(avoid.begin(), avoid.end(), n) != avoid.end())
			continue;
		CollisionHit hit;
		auto p = nav.graph.nodes()[n].position;
		if (!sweep(nav, pos, {p.x, p.y, p.z}, hit))
			return n;
	}
	if (!near_nodes.empty())
		return near_nodes[0];
	// Off the graph's cells (a spawn or landing spot the generator did not sample): the closest node in
	// sight within 600 units.
	uint32_t best = UINT32_MAX;
	float best_d = 600 * 600;
	const auto &nodes = nav.graph.nodes();
	for (uint32_t n = 0; n < nodes.size(); ++n) {
		auto p = nodes[n].position;
		float d = (p.x - pos.x) * (p.x - pos.x) + (p.y - pos.y) * (p.y - pos.y) + (p.z - pos.z) * (p.z - pos.z);
		CollisionHit hit;
		if (d < best_d && !sweep(nav, pos, {p.x, p.y, p.z}, hit)) {
			best_d = d;
			best = n;
		}
	}
	return best;
}

double g_time; // seconds since the DLL started updating bots

// Links the bot must not take: its own failed links (30 s) and the links into solid models.
int inv_count(void *player, uint32_t id);

// Grapple (items.md): the Scourge (7) with at least 3 earth ammo (0x14), checked by the client.
bool can_grapple(const Bot &b)
{
	return b.player && inv_count(b.player, 7) >= 0 && inv_count(b.player, 0x14) >= 3;
}

// Links the bot must not take: its own failed links (30 s), links into solid models, and grapple links
// without a Scourge.
const std::unordered_set<uint32_t> *blocked_edges(Bot &b, const KpNav &nav)
{
	if (b.blocked_until < g_time)
		b.blocked.clear();
	bool grapple = !nav.grapple_edges.empty() && !can_grapple(b);
	if (b.blocked.empty() && !grapple)
		return nav.solid_edges.empty() ? nullptr : &nav.solid_edges;
	if (nav.solid_edges.empty() && !grapple)
		return &b.blocked;
	b.route_block = b.blocked;
	b.route_block.insert(nav.solid_edges.begin(), nav.solid_edges.end());
	if (grapple)
		b.route_block.insert(nav.grapple_edges.begin(), nav.grapple_edges.end());
	return &b.route_block;
}

bool plan(Bot &b, const KpNav &nav, uint32_t goal = UINT32_MAX)
{
	KpProfScope prof(kProfPlan);
	b.path.clear();
	b.next = 0;
	uint32_t from = start_node(nav, b.pos, b.avoid);
	if (from == UINT32_MAX)
		return false;
	const auto &nodes = nav.graph.nodes();
	uint32_t comp = nodes[from].component;
	if (goal != UINT32_MAX) {
		if (goal == from || nodes[goal].component != comp || !nav.graph.route(from, goal, b.path, blocked_edges(b, nav)))
			return false;
		b.next = 1;
		b.best_dist = 1e9f;
		b.progress_timer = 0;
		return true;
	}
	// Now and then (KPCBOT_GRAPPLEGOAL percent, default 15) a bot with a Scourge heads across a grapple
	// link of its component.
	static int grapple_goal = [] {
		char v[16];
		return GetEnvironmentVariableA("KPCBOT_GRAPPLEGOAL", v, sizeof v) ? atoi(v) : 15;
	}();
	if (!nav.grapple_point.empty() && rand() % 100 < grapple_goal && can_grapple(b)) {
		std::vector<uint32_t> ends;
		for (auto &[key, point] : nav.grapple_point)
			if (nodes[static_cast<uint32_t>(key >> 32)].component == comp)
				ends.push_back(static_cast<uint32_t>(key));
		if (!ends.empty() && nav.graph.route(from, ends[rand() % ends.size()], b.path, blocked_edges(b, nav))) {
			b.next = 1;
			b.best_dist = 1e9f;
			b.progress_timer = 0;
			return true;
		}
	}
	for (int attempt = 0; attempt < 32; ++attempt) {
		uint32_t to = static_cast<uint32_t>(rand() % nodes.size());
		if (nodes[to].component != comp || to == from)
			continue;
		auto d = nodes[to].position;
		if (fabsf(d.x - b.pos.x) + fabsf(d.z - b.pos.z) < 300)
			continue;
		if (nav.graph.route(from, to, b.path, blocked_edges(b, nav))) {
			b.next = 1;
			b.best_dist = 1e9f;
			b.progress_timer = 0;
			return true;
		}
	}
	// A small component: random picks over the whole graph miss it, so choose among its own nodes.
	std::vector<uint32_t> own;
	for (uint32_t n = 0; n < nodes.size(); ++n)
		if (nodes[n].component == comp && n != from)
			own.push_back(n);
	for (int attempt = 0; attempt < 8 && !own.empty(); ++attempt)
		if (nav.graph.route(from, own[rand() % own.size()], b.path, blocked_edges(b, nav))) {
			b.next = 1;
			b.best_dist = 1e9f;
			b.progress_timer = 0;
			return true;
		}
	return false;
}

// ---- Items (M4 D5, Documentation/engine/items.md) ----
// Items come from the world file's objects; a bot remembers when it took one and expects it back after the
// multiplayer respawn time (weapons 10 s, ammo and armour 15 s, others the map's default 10 s).
constexpr int kArmorBits = 0x260; // bits 26..31: gauntlets, boots, belt, breastplate, shoulderplates, mask
constexpr uint32_t kGauntlets = 1u << 26;

struct ItemKind {
	const char *cls;
	uint8_t kind; // 0 health, 1 armour, 2 weapon, 3 ammo, 4 powerup
	uint8_t id;   // armour bit, weapon id or ammo id
	float respawn;
};
const ItemKind *item_kind(const std::string &cls)
{
	static const ItemKind kinds[] = {
	    {"healthItem_t", 0, 0, 10},        {"bloodRoseItem_t", 0, 1, 10},
	    {"gauntletsArmorItem_t", 1, 26, 15}, {"bootsArmorItem_t", 1, 27, 15},
	    {"beltArmorItem_t", 1, 28, 15},    {"breastplateArmorItem_t", 1, 29, 15},
	    {"shoulderplatesArmorItem_t", 1, 30, 15}, {"maskArmorItem_t", 1, 31, 15},
	    {"scourgeItem_t", 2, 7, 10},       {"magmaCannonItem_t", 2, 8, 10},
	    {"zeroCannonItem_t", 2, 9, 10},    {"windbladeItem_t", 2, 10, 10},
	    {"spiritlanceItem_t", 2, 13, 10},  {"stargazeItem_t", 2, 14, 10},
	    {"dracoItem_t", 2, 11, 10},        {"galaxionItem_t", 2, 12, 10},
	    {"fireAmmoItem_t", 3, 0x11, 15},   {"waterAmmoItem_t", 3, 0x12, 15},
	    {"airAmmoItem_t", 3, 0x13, 15},    {"earthAmmoItem_t", 3, 0x14, 15},
	    {"invulnerabilityItem_t", 4, 0, 10}, {"rageOrbItem_t", 4, 0, 10},
	    {"powerShardItem_t", 4, 0, 10},    {"chaosHeartItem_t", 4, 0, 10},
	};
	for (auto &k : kinds)
		if (!_stricmp(k.cls, cls.c_str()))
			return &k;
	return nullptr;
}

float item_value(const Bot &b, const ItemKind &k)
{
	uint32_t armor = field<uint32_t>(b.player, kArmorBits);
	float health = field<float>(b.player, kHealth), max = field<float>(b.player, kMaxHealth);
	switch (k.kind) {
	case 0:
		return max > 0 && health < max ? 1.2f * (1 - health / max) + (k.id ? .3f : 0) : 0;
	case 1:
		return armor & (1u << k.id) ? 0 : (k.id == 26 ? 1.5f : 1.0f);
	case 2:
		if (!(armor & kGauntlets))
			return 0;
		// Character weapons go only to their character (items.md): 11 Draco 3, 12 Galaxion 2, 13 Lance 1, 14 Stargaze 0.
		if (k.id >= 11 && k.id <= 14 && *reinterpret_cast<const uint32_t *>(b.data) != static_cast<uint32_t>(14 - k.id))
			return 0;
		return inv_count(b.player, k.id) < 0 ? .9f : .2f;
	case 3: {
		if (!(armor & kGauntlets))
			return 0;
		int n = inv_count(b.player, k.id);
		return n < 50 ? .4f : 0;
	}
	default:
		return .5f;
	}
}

// The most wanted item by value (scaled by awareness) over route-free distance; plans a route to it.
bool plan_item(Bot &b, const KpNav &nav)
{
	const auto &objs = nav.data.objects;
	if (b.item_free_at.size() != objs.size())
		b.item_free_at.assign(objs.size(), 0);
	const BotSkill &sk = bot_settings().skills[(b.skill ? b.skill : bot_settings().skill) - 1];
	int best = -1;
	float best_score = 0.15f;
	for (size_t i = 0; i < objs.size(); ++i) {
		const auto &o = objs[i];
		if (!o.has_pos || b.item_free_at[i] > g_time || (i < nav.item_blocked.size() && nav.item_blocked[i]))
			continue;
		const ItemKind *k = item_kind(o.class_name);
		if (!k)
			continue;
		float dx = o.pos.x - b.pos.x, dy = o.pos.y - b.pos.y, dz = o.pos.z - b.pos.z;
		float score = item_value(b, *k) * (.3f + sk.awareness) / (1 + sqrtf(dx * dx + dy * dy + dz * dz) / 800);
		if (score > best_score) {
			best_score = score;
			best = static_cast<int>(i);
		}
	}
	for (int attempt = 0; best >= 0 && attempt < 1; ++attempt) {
		DVector at = objs[best].pos;
		uint32_t node = nav.graph.nearest(at);
		if (node == UINT32_MAX) {
			at.y += kBodyHalfY;
			node = nav.graph.nearest(at);
		}
		if (node != UINT32_MAX && plan(b, nav, node)) {
			b.item_goal = best;
			return true;
		}
		b.item_free_at[best] = g_time + 30; // unreachable from here for now
	}
	b.item_goal = -1;
	return false;
}

void select_weapon(Bot &b, uint8_t id);

// MID_START/STOP_GRAPPLE_SOUNDS (0x6c/0x6d): one byte, the client id; the server only plays the sound.
void grapple_sound(Bot &b, uint8_t id)
{
	KpMessage m;
	kp_msg_begin(&m);
	kp_msg_put(&m, static_cast<uint8_t>(field<uint16_t>(b.client, kId)));
	kp_msg_deliver(b.client, id, &m);
}

// The client's grapple pull (items.md): straight at the point, 800 rising by 300/s to 1600, gravity off,
// normal collision; within 75 units the pull ends. The bot does not hold fire, so it lets go there (or
// when blocked) and falls toward the link's end with air control.
Vec grapple_step(Bot &b, const KpNav &nav, float t)
{
	b.grapple_time += t;
	b.grapple_speed = std::min(1600.0f, b.grapple_speed + 300 * t);
	Vec d = {b.grapple_at.x - b.pos.x, b.grapple_at.y - b.pos.y, b.grapple_at.z - b.pos.z};
	float len = sqrtf(d.x * d.x + d.y * d.y + d.z * d.z);
	b.on_ground = false;
	auto release = [&](const char *why) {
		b.grapple = 2;
		b.vel = {};
		grapple_sound(b, 0x6d);
		kp_log("bots: '%s' grapple %s at (%.0f %.0f %.0f), %.0f from the point", b.name, why, b.pos.x, b.pos.y,
		       b.pos.z, len);
		return b.pos;
	};
	if (len <= 75)
		return release("released");
	if (b.grapple_time > 6)
		return release("timed out");
	float step = std::min(b.grapple_speed * t, len - 75);
	Vec delta = {d.x / len * step, d.y / len * step, d.z / len * step};
	bool ground = false;
	Vec to = slide(nav, b.pos, delta, ground);
	float moved = sqrtf((to.x - b.pos.x) * (to.x - b.pos.x) + (to.y - b.pos.y) * (to.y - b.pos.y) +
	                    (to.z - b.pos.z) * (to.z - b.pos.z));
	b.vel = {delta.x / t, delta.y / t, delta.z / t};
	if (moved < step * .3f) {
		b.grapple_blocked += t;
		if (b.grapple_blocked > .3f) {
			if (len > 100) {
				b.blocked.insert(b.grapple_edge);
				b.blocked_until = g_time + 30;
				b.next = 0;
			}
			return release(len > 100 ? "blocked" : "released");
		}
	}
	return to;
}

Vec roam(Bot &b, const KpNav &nav, float dt)
{
	KpProfScope prof(kProfRoam);
	if (b.next && b.next >= b.path.size() && b.item_goal >= 0 &&
	    static_cast<size_t>(b.item_goal) < nav.data.objects.size()) {
		// Reached the item's node: taken (or not there); expect it after its respawn time.
		const ItemKind *k = item_kind(nav.data.objects[b.item_goal].class_name);
		if (b.item_free_at.size() == nav.data.objects.size())
			b.item_free_at[b.item_goal] = g_time + (k ? k->respawn : 10);
		kp_log("bots: '%s' at item %s, armour %08x", b.name, nav.data.objects[b.item_goal].class_name.c_str(),
		       field<uint32_t>(b.player, kArmorBits));
		b.item_goal = -1;
	}
	if (b.next == 0 || b.next >= b.path.size()) {
		if (b.next && b.next >= b.path.size())
			b.goals++;
		if (!plan_item(b, nav) && !plan(b, nav)) {
			// No route: report, and after a while forget avoided nodes and blocked links.
			b.idle_time += dt;
			if (b.idle_time >= 3 && fmodf(b.idle_time, 10) < dt) {
				uint32_t from = start_node(nav, b.pos, b.avoid);
				size_t size = 0;
				if (from != UINT32_MAX)
					for (auto &n : nav.graph.nodes())
						size += n.component == nav.graph.nodes()[from].component;
				kp_log("bots: '%s' IDLE %.0f s at (%.0f %.0f %.0f): no route, start node %d, component of %zu nodes",
				       b.name, b.idle_time, b.pos.x, b.pos.y, b.pos.z, from == UINT32_MAX ? -1 : (int)from, size);
				b.avoid.clear();
				b.blocked.clear();
			}
			return {};
		}
		b.idle_time = 0;
	}
	const auto &nodes = nav.graph.nodes();
	auto p = nodes[b.path[b.next]].position;
	float dx = p.x - b.pos.x, dz = p.z - b.pos.z, dy = p.y - b.pos.y;
	float dist = sqrtf(dx * dx + dz * dz);
	if (dist < 20 && fabsf(dy) < kBodyHalfY + kStepHeight) {
		uint32_t reached = b.path[b.next];
		++b.next;
		b.best_dist = 1e9f;
		b.progress_timer = 0;
		if (std::find(b.recent.begin(), b.recent.end(), reached) == b.recent.end()) {
			b.stuck_time = 0;
			b.avoid.clear();
			b.recent.push_back(reached);
			if (b.recent.size() > 24)
				b.recent.erase(b.recent.begin());
		}
		return roam(b, nav, 0);
	}
	auto *edge = nav.graph.edge(b.path[b.next - 1], b.path[b.next]);
	b.route_drop = edge && edge->kind != OpenBlood2::NavigationLink::Walk;
	if (edge && edge->kind == OpenBlood2::NavigationLink::Lift && !b.grapple && b.on_ground) {
		// Grapple link: switch to the Scourge and fire at the point (the client starts the pull; no 0x31).
		auto it = nav.grapple_point.find(uint64_t(b.path[b.next - 1]) << 32 | b.path[b.next]);
		if (it == nav.grapple_point.end() || !can_grapple(b)) {
			b.blocked.insert(static_cast<uint32_t>(edge - nav.graph.edges().data()));
			b.blocked_until = g_time + 30;
			b.next = 0;
			return {};
		}
		b.grapple = 1;
		b.grapple_at = {static_cast<float>(it->second.x), static_cast<float>(it->second.y),
		                static_cast<float>(it->second.z)};
		b.grapple_speed = 800;
		b.grapple_time = b.grapple_blocked = 0;
		b.grapple_edge = static_cast<uint32_t>(edge - nav.graph.edges().data());
		select_weapon(b, 7);
		grapple_sound(b, 0x6c);
		kp_log("bots: '%s' grapples from (%.0f %.0f %.0f) to (%.0f %.0f %.0f)", b.name, b.pos.x, b.pos.y, b.pos.z,
		       b.grapple_at.x, b.grapple_at.y, b.grapple_at.z);
	}
	if (b.grapple) {
		// Pulled or falling from the release: no progress checks until landed.
		b.progress_timer = 0;
		b.stuck_time = 0;
	}
	if (edge && edge->kind == OpenBlood2::NavigationLink::Jump && b.on_ground)
		b.jump_wanted = true;
	// Progress: the distance to the next node must reach a new best by 16 units every 1.5 s (a bot
	// sliding back and forth makes none). stuck_time counts from the last node reached.
	b.stuck_time += dt;
	if (dist < b.best_dist - 16) {
		b.best_dist = dist;
		b.progress_timer = 0;
	} else {
		b.progress_timer += dt;
		if (b.progress_timer > 1.5f) {
			b.progress_timer = 0;
			if (b.stuck_time < 3.5f) {
				b.jump_wanted = true;
			} else {
				b.replans++;
				b.avoid.push_back(b.path[b.next]);
				if (auto *e = nav.graph.edge(b.path[b.next - 1], b.path[b.next])) {
					b.blocked.insert(static_cast<uint32_t>(e - nav.graph.edges().data()));
					b.blocked_until = g_time + 30;
				}
				if (b.item_goal >= 0 && static_cast<size_t>(b.item_goal) < b.item_free_at.size())
					b.item_free_at[b.item_goal] = g_time + 20; // not reachable this way now
				b.item_goal = -1;
				b.next = 0;
			}
		}
		if (b.stuck_time > 10 && fmodf(b.stuck_time, 10) < dt) {
			b.stucks++;
			void *other = nearest_player(b);
			Vec o = other ? object_pos(other) : Vec{1e6f, 1e6f, 1e6f};
			kp_log("bots: '%s' STUCK %.0f s at (%.0f %.0f %.0f), next node (%.0f %.0f %.0f), server correction "
			       "(%.1f %.1f %.1f), nearest player %.0f units",
			       b.name, b.stuck_time, b.pos.x, b.pos.y, b.pos.z, p.x, p.y, p.z, b.correction.x, b.correction.y,
			       b.correction.z, sqrtf((o.x - b.pos.x) * (o.x - b.pos.x) + (o.z - b.pos.z) * (o.z - b.pos.z)));
		}
	}
	b.move_yaw = atan2f(dx, dz);
	if (dist <= 0.01f)
		return {};
	Vec d = {dx / dist, 0, dz / dist};
	// Give way to players ahead: keep right of them (both sides do, so they pass), and when stuck beside
	// one, back off at an angle for a moment.
	if (void *other = nearest_player(b)) {
		Vec o = object_pos(other);
		float ox = o.x - b.pos.x, oz = o.z - b.pos.z, od = sqrtf(ox * ox + oz * oz);
		if (od < 110 && fabsf(o.y - b.pos.y) < 90 && od > 0.01f) {
			float ahead = (ox * d.x + oz * d.z) / od;
			Vec right = {d.z, 0, -d.x};
			if (b.stuck_time > 2 && od < 70)
				d = {-ox / od * .7f + right.x * .7f, 0, -oz / od * .7f + right.z * .7f};
			else if (ahead > .3f)
				d = {d.x + right.x * ahead, 0, d.z + right.z * ahead};
			float l = sqrtf(d.x * d.x + d.z * d.z);
			d = {d.x / l, 0, d.z / l};
		}
	}
	return {d.x * kRunSpeed, 0, d.z * kRunSpeed};
}

// ---- Brain (M4): sight, aim, fight ----

// Game settings the shell copied from the server's start request (Documentation/engine/teams.md):
// game type (1 deathmatch, 2 Conquer) and teamplay (0 off, 1 no team damage, 2 team kills penalised).
constexpr int kShellGameType = 0x1d0, kShellTeamPlay = 0x1f0, kPlayerTeam = 0x24c;
uint32_t game_type()
{
	void *sh = kp_shell();
	return sh ? field<uint32_t>(sh, kShellGameType) : 1;
}
uint32_t team_play()
{
	void *sh = kp_shell();
	uint32_t t = sh ? field<uint32_t>(sh, kShellTeamPlay) : 0;
	return t <= 3 ? t : 0;
}

// Whether `other` is an enemy of `self`: everyone in deathmatch and Conquer, the other teams in team games.
bool kp_bots_enemies(void *self, void *other)
{
	return !team_play() || field<uint32_t>(self, kPlayerTeam) != field<uint32_t>(other, kPlayerTeam);
}

// Team games: the emptiest of the first `teams` teams, counting players already in the world.
uint8_t choose_team(const Bot &self)
{
	unsigned count[4] = {};
	void *srv = server();
	uint8_t *sentinel = static_cast<uint8_t *>(srv) + kClientList;
	for (void *n = field<void *>(srv, kClientList + 4); n && n != sentinel; n = field<void *>(n, 4)) {
		void *c = field<void *>(n, 8);
		void *p = field<void *>(c, kUserData);
		if (c == self.client || !p || field<uint32_t>(c, kState) != kInWorld)
			continue;
		uint32_t t = field<uint32_t>(p, kPlayerTeam);
		if (t < 4)
			count[t]++;
	}
	unsigned teams = bot_settings().teams, best = 0;
	for (unsigned t = 1; t < teams; ++t)
		if (count[t] < count[best])
			best = t;
	return static_cast<uint8_t>(best);
}

// Team kills cost frags in teamplay 2: hold fire while a teammate is near the line of fire.
bool teammate_in_line(const Bot &b, Vec from, Vec to)
{
	if (team_play() != 2)
		return false;
	void *srv = server();
	uint8_t *sentinel = static_cast<uint8_t *>(srv) + kClientList;
	Vec d = {to.x - from.x, to.y - from.y, to.z - from.z};
	float len2 = d.x * d.x + d.y * d.y + d.z * d.z;
	for (void *n = field<void *>(srv, kClientList + 4); n && n != sentinel; n = field<void *>(n, 4)) {
		void *c = field<void *>(n, 8);
		void *p = field<void *>(c, kUserData);
		if (!p || p == b.player || field<uint32_t>(c, kState) != kInWorld ||
		    field<uint32_t>(p, kPlayerState) != kAlive || kp_bots_enemies(b.player, p))
			continue;
		Vec v = object_pos(p);
		Vec w = {v.x - from.x, v.y - from.y, v.z - from.z};
		float t = len2 > 0 ? (w.x * d.x + w.y * d.y + w.z * d.z) / len2 : 0;
		if (t < 0 || t > 1.1f)
			continue;
		float cx = w.x - d.x * t, cy = w.y - d.y * t, cz = w.z - d.z * t;
		if (cx * cx + cy * cy + cz * cz < 60.0f * 60.0f)
			return true;
	}
	return false;
}

// Highest frag count among the other players in the world.
int top_frags(void *self)
{
	int top = INT_MIN;
	void *srv = server();
	uint8_t *sentinel = static_cast<uint8_t *>(srv) + kClientList;
	for (void *n = field<void *>(srv, kClientList + 4); n && n != sentinel; n = field<void *>(n, 4)) {
		void *c = field<void *>(n, 8);
		void *p = field<void *>(c, kUserData);
		if (p && p != self && field<uint32_t>(c, kState) == kInWorld && field<int>(p, kFrags) > top)
			top = field<int>(p, kFrags);
	}
	return top;
}

// Inventory (weapons.md): player+0x54 points to it; +4 list head, node {+4 id, +8 count, +0xc next}.
// Count of item `id` (weapon ids 2..14, ammo 0x11..0x14), -1 when absent. Reads are guarded: the layout
// is confirmed by the inventory log at spawn.
int inv_count(void *player, uint32_t id)
{
	__try {
		void *inv = field<void *>(player, 0x54);
		int guard = 0;
		for (void *n = inv ? field<void *>(inv, 4) : nullptr; n && guard < 64; n = field<void *>(n, 0xc), ++guard)
			if (field<uint32_t>(n, 4) == id)
				return field<int>(n, 8);
	} __except (EXCEPTION_EXECUTE_HANDLER) {
	}
	return -1;
}

void log_inventory(const Bot &b)
{
	char out[256] = {};
	size_t len = 0;
	for (uint32_t id = 2; id <= 0x2c; ++id) {
		int n = inv_count(b.player, id);
		if (n >= 0 && len < sizeof out - 16)
			len += _snprintf_s(out + len, sizeof out - len, _TRUNCATE, " %u:%d", id, n);
	}
	kp_log("bots: '%s' inventory:%s", b.name, out[0] ? out : " (none read)");
}

// Best usable weapon at `distance`: owned, enough ammo, highest score; switches with 0x2c then 0x2d
// (the client's sequence; the server fires the new weapon with the next 0x31).
// MID_WEAPON_SELECT (0x2c) and SELECTREADY (0x2d) with the new id in one tick (weapons.md, Switching).
void select_weapon(Bot &b, uint8_t id)
{
	if (id == b.weapon)
		return;
	KpMessage m;
	kp_msg_begin(&m);
	kp_msg_put(&m, id);
	kp_msg_deliver(b.client, 0x2c, &m);
	kp_msg_begin(&m);
	kp_msg_put(&m, id);
	kp_msg_deliver(b.client, kWeaponSelectReady, &m);
	b.weapon = id;
	b.fire_timer = 0;
	b.burst = 0;
	b.holding = false; // 0x2c tears a held attack down
	b.first_shot = true;
}

void choose_weapon(Bot &b, float distance)
{
	uint8_t best = 0;
	float best_score = 0;
	for (uint8_t id = 2; id <= 14; ++id) {
		const BotWeapon *w = bot_weapon(id);
		if (!w || inv_count(b.player, id) < 0)
			continue;
		if (w->ammo_type && inv_count(b.player, w->ammo_type) < bot_ammo_per_shot(id))
			continue;
		float s = bot_weapon_score(*w, distance);
		if (id == b.weapon)
			s *= 1.15f; // keep the weapon in hand unless another is clearly better
		if (s > best_score) {
			best_score = s;
			best = id;
		}
	}
	if (!best || best == b.weapon)
		return;
	kp_log("bots: '%s' switches weapon %u -> %u (%s) at %.0f units", b.name, b.weapon, best, bot_weapon(best)->name,
	       distance);
	select_weapon(b, best);
}

// Eye: the server's head point, origin + 34 standing (movement.md).
Vec eye(Vec p) { return {p.x, p.y + 34, p.z}; }

bool clear_line(const KpNav *nav, Vec from, Vec to)
{
	if (!nav)
		return true;
	CollisionHit hit;
	return nav->collision.sweep(dv(from), dv(to), {1, 1, 1}, hit, 0.01, OpenBlood2::StartOverlap::Leave) !=
	       CollisionQuery::Hit;
}

// Every 0.1 s: the nearest enemy in view (vision range, 160 degree field unless already fought,
// clear line from eye to eye), its velocity from successive positions.
void sense(Bot &b, const KpNav *nav, float dt)
{
	const BotSkill &sk = bot_settings().skills[b.skill - 1];
	// Test only: KPCBOT_NOFIGHT=1 keeps bots roaming (navigation checks).
	static bool no_fight = GetEnvironmentVariableA("KPCBOT_NOFIGHT", nullptr, 0) != 0;
	if (b.enemy && b.enemy_visible)
		b.enemy_seen += dt;
	b.sense_timer += dt;
	if (b.sense_timer < 0.1f)
		return;
	float t = b.sense_timer;
	b.sense_timer = 0;
	void *srv = server();
	uint8_t *sentinel = static_cast<uint8_t *>(srv) + kClientList;
	void *best = nullptr;
	float best_d = sk.vision * sk.vision;
	Vec best_pos = {};
	for (void *n = field<void *>(srv, kClientList + 4); n && n != sentinel; n = field<void *>(n, 4)) {
		void *c = field<void *>(n, 8);
		void *p = field<void *>(c, kUserData);
		if (field<uint32_t>(c, kState) != kInWorld || !p || p == b.player ||
		    field<uint32_t>(p, kPlayerState) != kAlive || !kp_bots_enemies(b.player, p) || no_fight ||
		    (spectate() && !is_bot_player(p)) || spectating(p))
			continue;
		Vec v = object_pos(p);
		float dx = v.x - b.pos.x, dy = v.y - b.pos.y, dz = v.z - b.pos.z;
		float d = dx * dx + dy * dy + dz * dz;
		if (game_type() == 2 && field<int>(p, kFrags) >= top_frags(b.player))
			d *= 0.4f; // Conquer: the frag leader is worth 3
		if (d >= best_d)
			continue;
		if (p != b.enemy && fabsf(bot_angle(atan2f(dx, dz), b.view_yaw)) > 1.4f)
			continue;
		if (!clear_line(nav, eye(b.pos), eye(v)))
			continue;
		best = p;
		best_d = d;
		best_pos = v;
	}
	if (best) {
		if (best == b.enemy && b.enemy_visible)
			b.enemy_vel = {(best_pos.x - b.enemy_pos.x) / t, (best_pos.y - b.enemy_pos.y) / t,
			               (best_pos.z - b.enemy_pos.z) / t};
		else {
			b.enemy_vel = {};
			if (best != b.enemy || !b.enemy_visible)
				b.enemy_seen = 0;
		}
		b.enemy = best;
		b.enemy_pos = best_pos;
		b.last_seen = best_pos;
		b.enemy_visible = true;
		b.chase_time = 0;
		b.goal = UINT32_MAX;
	} else if (b.enemy) {
		if (b.enemy_visible)
			b.next = 0; // plan the chase from here
		b.enemy_visible = false;
		if (field<uint32_t>(b.enemy, kPlayerState) != kAlive || spectating(b.enemy))
			b.enemy = nullptr;
	}
}

// The Galaxion's ray passes through players and opens the vortex on the world surface it hits, as a
// cylinder along the surface normal up to 1000 long and about 220 wide that pulls and hurts everyone in it,
// the shooter included (weapons.md). Fire only when the ray, as aimed now, lands on a floor next to the
// enemy and away from the bot: a wall hit would point the cylinder back at the shooter.
bool galaxion_safe(const Bot &b, const KpNav *nav, Vec from)
{
	if (!nav)
		return true;
	float cp = cosf(b.view_pitch);
	Vec to = {from.x + sinf(b.view_yaw) * cp * 4000, from.y + sinf(b.view_pitch) * 4000, from.z + cosf(b.view_yaw) * cp * 4000};
	CollisionHit hit;
	if (nav->collision.sweep(dv(from), dv(to), {1, 1, 1}, hit, 0.01, OpenBlood2::StartOverlap::Leave) !=
	    CollisionQuery::Hit)
		return false;
	auto flat = [](double dx, double dz) { return sqrt(dx * dx + dz * dz); };
	return hit.normal.y > .7 && flat(hit.point.x - b.enemy_pos.x, hit.point.z - b.enemy_pos.z) < 150 &&
	       flat(hit.point.x - b.pos.x, hit.point.z - b.pos.z) > 500;
}

// Facing the visible enemy: turn toward it (with lead and noise), fire when on target and in range,
// keep the weapon's distance band and strafe by agility.
// Along the graph to the enemy's node; replans when the route ends or at most once a second as the
// enemy moves.
Vec pursue(Bot &b, const KpNav &nav, float dt)
{
	b.pursue_timer -= dt;
	bool done = b.next == 0 || b.next >= b.path.size();
	if (done || b.pursue_timer <= 0) {
		b.pursue_timer = 1.0f;
		uint32_t node = nav.graph.nearest(dv(b.enemy_pos));
		if (node != UINT32_MAX && (done || node != b.goal || b.path.back() != node)) {
			b.item_goal = -1;
			if (plan(b, nav, node))
				b.goal = node;
			else
				b.goal = UINT32_MAX;
		}
	}
	if (b.next == 0 || b.next >= b.path.size())
		return {};
	return roam(b, nav, dt);
}

Vec fight(Bot &b, const KpNav *nav, const BotSkill &sk, float dt)
{
	b.route_drop = false;
	{
		float ddx = b.enemy_pos.x - b.pos.x, ddz = b.enemy_pos.z - b.pos.z;
		b.weapon_timer -= dt;
		if (b.weapon_timer <= 0 || !b.weapon) {
			b.weapon_timer = 0.5f;
			choose_weapon(b, sqrtf(ddx * ddx + ddz * ddz));
		}
	}
	const BotWeapon *w = bot_weapon(b.weapon);
	Vec from = eye(b.pos);
	Vec at = b.enemy_pos;
	float dx = at.x - b.pos.x, dz = at.z - b.pos.z;
	float flat = sqrtf(dx * dx + dz * dz);
	if (w && w->speed > 0) {
		float lead = flat / w->speed;
		at = {at.x + b.enemy_vel.x * lead, at.y + b.enemy_vel.y * lead * .5f, at.z + b.enemy_vel.z * lead};
	}
	float aim_y = w && w->splash ? -30.0f : 10.0f;
	if (w && w->id == 12)
		aim_y = -kBodyHalfY - 8; // Galaxion: the floor just under the enemy's feet
	else if (w && w->id == 11)
		aim_y += 125 * (flat / 520) * (flat / 520); // the Draco beam droops
	Vec aim = {at.x - from.x, at.y + aim_y - from.y, at.z - from.z};
	b.noise_timer -= dt;
	if (b.noise_timer <= 0) {
		b.noise_timer = 0.25f;
		b.noise_yaw = sk.aim_error * (rand() / (float)RAND_MAX * 2 - 1);
		b.noise_pitch = sk.aim_error * .5f * (rand() / (float)RAND_MAX * 2 - 1);
	}
	float want_yaw = atan2f(aim.x, aim.z) + b.noise_yaw;
	float want_pitch = atan2f(aim.y, sqrtf(aim.x * aim.x + aim.z * aim.z)) + b.noise_pitch;
	b.view_yaw = bot_turn(b.view_yaw, want_yaw, sk.turn_rate * dt);
	b.view_pitch = bot_turn(b.view_pitch, want_pitch, sk.turn_rate * dt);
	float err = fabsf(bot_angle(atan2f(aim.x, aim.z), b.view_yaw));
	// Fire once the view has settled where the bot means to aim, its aim error included: gating on the true
	// target instead would keep only the shots whose error happens to be small, and every skill would hit alike.
	float settle = fabsf(bot_angle(want_yaw, b.view_yaw));
	float body = atan2f(20.0f, flat > 1 ? flat : 1);
	b.fire_timer += dt;
	// A rapid-fire weapon (refire under 0.2 s, one ammo per shot: the Zero Cannon) is sprayed: after the
	// first aimed shot the bot holds the trigger for 0.5-1 s while its aim stays near the target.
	bool rapid = w && !w->melee && !w->held && w->refire < .2f && bot_ammo_per_shot(w->id) <= 1;
	b.burst = rapid ? b.burst - dt : 0;
	float cone = body + sk.fire_cone + (b.burst > 0 ? .2f : 0);
	if (w && w->held) {
		b.hold_wanted = b.enemy_seen >= sk.reaction && err < body + sk.fire_cone + .3f &&
		                bot_weapon_score(*w, flat) > 0 && !teammate_in_line(b, from, b.enemy_pos);
		// Once holding, keep on while the target stays in the weapon's cone (Twister: dot >= 0.707, 45
		// degrees) and reach, and through 0.3 s of failing: a held attack restarted every few frames
		// hardly ever hurts.
		if (b.holding && !b.hold_wanted) {
			bool keep = err < .75f && flat < w->far_ * 1.15f && !teammate_in_line(b, from, b.enemy_pos);
			b.hold_grace += dt;
			b.hold_wanted = keep || b.hold_grace < .3f;
		} else
			b.hold_grace = 0;
		if (b.holding) {
			b.hold_time += dt;
			b.hold_dist += sqrtf(flat * flat + (b.enemy_pos.y - b.pos.y) * (b.enemy_pos.y - b.pos.y));
			++b.hold_ticks;
		}
		if (b.hold_wanted && !b.holding) {
			b.holding = true;
			b.hold_time = 0;
			b.hold_dist = 0;
			b.hold_ticks = 0;
			b.hold_health = field<float>(b.enemy, kHealth);
			float cp = cosf(b.view_pitch);
			fire(b, from, {sinf(b.view_yaw) * cp, sinf(b.view_pitch), cosf(b.view_yaw) * cp});
			b.attack_hold = .3f;
			++b.shots;
			kp_log("bots: '%s' starts %s at %.0f units, pitch %.2f; target health %.0f", b.name, w->name, flat,
			       b.view_pitch, field<float>(b.enemy, kHealth));
		}
	} else if (w && b.enemy_seen >= sk.reaction && settle < cone && bot_weapon_score(*w, flat) > 0 &&
	    b.fire_timer >= w->refire && !teammate_in_line(b, from, b.enemy_pos) &&
	    (w->id != 12 || galaxion_safe(b, nav, from))) {
		b.fire_timer = 0;
		if (rapid && b.burst <= 0)
			b.burst = .5f + .5f * (rand() / (float)RAND_MAX);
		float cp = cosf(b.view_pitch);
		float health = field<float>(b.enemy, kHealth); // before: the game applies an instant hit inside fire()
		fire(b, from, {sinf(b.view_yaw) * cp, sinf(b.view_pitch), cosf(b.view_yaw) * cp}, w->aflags);
		b.attack_hold = .3f;
		if (w->id == 14)
			b.star_confirm = 1.2f;
		if (!b.probe_target) {
			b.probe_target = b.enemy;
			b.probe_health = health;
			b.probe_dist = sqrtf(flat * flat + (b.enemy_pos.y - b.pos.y) * (b.enemy_pos.y - b.pos.y));
			b.probe_self = field<float>(b.player, kHealth);
			b.probe_min = field<uint32_t>(b.enemy, kPlayerState) != kAlive ? 0 : field<float>(b.enemy, kHealth);
			b.probe_at = g_time + 1.5;
			b.probe_weapon = w->id;
		}
		if (++b.shots % 20 == 1 || std::exchange(b.first_shot, false))
			kp_log("bots: '%s' fires %s at %.0f units (%u shots); target health %.0f, ammo %d, aim error %.3f, "
			       "pitch %.3f",
			       b.name, w->name, flat, b.shots, health,
			       w->ammo_type ? inv_count(b.player, w->ammo_type) : -1, err, b.view_pitch);
	}
	// Out of the weapon's reach: run to the enemy along the graph (still aiming and firing when in range).
	if (nav && (!w || bot_weapon_score(*w, flat) <= 0 || fabsf(b.enemy_pos.y - b.pos.y) > 120))
		return pursue(b, *nav, dt);
	// Movement: close in beyond the band, back off inside it, strafe with agility.
	Vec dir = flat > 1 ? Vec{dx / flat, 0, dz / flat} : Vec{0, 0, 1};
	float forward = 0;
	if (w && w->id == 6)
		forward = flat > 40 ? 1.0f : 0.0f; // Twister: stay on top of the target, in its cone
	else if (w && flat > w->far_ * .8f)
		forward = 1;
	else if (w && flat < w->near_)
		forward = -1;
	else if (!w)
		forward = -1;
	b.strafe_timer -= dt;
	if (b.strafe_timer <= 0) {
		b.strafe_timer = 0.6f + rand() / (float)RAND_MAX;
		float r = rand() / (float)RAND_MAX;
		b.strafe = r < sk.agility ? (rand() & 1 ? 1.0f : -1.0f) : 0.0f;
		if (b.on_ground && rand() / (float)RAND_MAX < sk.agility * .15f)
			b.jump_wanted = true;
	}
	Vec side = {dir.z, 0, -dir.x};
	Vec move = {dir.x * forward + side.x * b.strafe, 0, dir.z * forward + side.z * b.strafe};
	float len = sqrtf(move.x * move.x + move.z * move.z);
	if (len < 0.01f)
		return {};
	// Do not run off a ledge while fighting: the body must still find ground ahead.
	if (nav && b.on_ground) {
		Vec ahead = {b.pos.x + move.x / len * 48, b.pos.y, b.pos.z + move.z / len * 48};
		CollisionHit hit;
		if (!sweep(*nav, ahead, {ahead.x, ahead.y - 80, ahead.z}, hit))
			return pursue(b, *nav, dt);
	}
	return {move.x / len * kRunSpeed, 0, move.z / len * kRunSpeed};
}

// Client-side movement as the game's client does it: the bot computes where it wants to be and
// sends MID_PLAYER_POSITION; the game moves its object there through the engine's collision.
void move(Bot &b, float dt)
{
	uint8_t code = field<uint8_t>(b.player, kMoveCode);
	if (code != b.move_code || !b.spawned) {
		// Spawned or teleported by the server (MID_PLAYER_SERVER_FORCE_POS): take its position.
		b.move_code = code;
		b.pos = object_pos(b.player);
		b.vel = {};
		b.spawned = true;
		b.on_ground = false;
		b.teleport_flag = true;
		b.next = 0;
		b.stuck_time = 0;
		b.avoid.clear();
		b.recent.clear();
		kp_log("bots: '%s' at (%.0f %.0f %.0f), move code %u", b.name, b.pos.x, b.pos.y, b.pos.z, code);
	}
	test_spot(b, code);
	uint32_t pstate = field<uint32_t>(b.player, kPlayerState);
	if (pstate != b.last_pstate) {
		kp_log("bots: '%s' player state %u -> %u, health %.0f, frags %d", b.name, b.last_pstate, pstate,
		       field<float>(b.player, kHealth), field<int>(b.player, kFrags));
		b.last_pstate = pstate;
		b.holding = false;
		b.grapple = 0;
		if (pstate == kAlive) {
			log_inventory(b);
			b.weapon = 0; // respawned: choose again
			b.item_goal = -1;
		}
	}
	// Stargaze: its server object deals damage to each target only after a client confirms it with
	// MID_UFLAG2_WP_TRIGGER, which the game's client sends when its star effect ends; bots run no client.
	// 1.2 s after the shot (past the 1.0 s re-check) confirm every living player within reach; for one the
	// star did not pick the message changes nothing (weapons.md, Stargaze).
	if (b.star_confirm > 0 && (b.star_confirm -= dt) <= 0) {
		void *srv = server();
		uint8_t *sentinel = static_cast<uint8_t *>(srv) + kClientList;
		for (void *n = field<void *>(srv, kClientList + 4); n && n != sentinel; n = field<void *>(n, 4)) {
			void *c = field<void *>(n, 8);
			void *p = field<void *>(c, kUserData);
			if (field<uint32_t>(c, kState) != kInWorld || !p || p == b.player ||
			    field<uint32_t>(p, kPlayerState) != kAlive)
				continue;
			Vec v = object_pos(p);
			float dx = v.x - b.pos.x, dy = v.y - b.pos.y, dz = v.z - b.pos.z;
			if (dx * dx + dy * dy + dz * dz > 2100.0f * 2100.0f)
				continue;
			KpMessage m;
			kp_msg_begin(&m);
			kp_msg_put(&m, field<void *>(p, kObjHandle));
			kp_msg_deliver(b.client, kStarTrigger, &m);
		}
	}
	if (b.probe_target) {
		float h = field<uint32_t>(b.probe_target, kPlayerState) != kAlive ? 0 : field<float>(b.probe_target, kHealth);
		b.probe_min = std::min(b.probe_min, h);
		b.probe_self = std::min(b.probe_self, pstate != kAlive ? 0.0f : field<float>(b.player, kHealth));
		if (g_time >= b.probe_at) {
			const BotWeapon *pw = bot_weapon(b.probe_weapon);
			kp_log("bots: '%s' probe %s at %.0f units: target health %.0f -> lowest %.0f, own lowest %.0f", b.name,
			       pw ? pw->name : "?", b.probe_dist, b.probe_health, b.probe_min, b.probe_self);
			b.probe_target = nullptr;
		}
	}
	int frags = field<int>(b.player, kFrags);
	if (frags != b.last_frags) {
		kp_log("bots: '%s' frags %d -> %d", b.name, b.last_frags, frags);
		b.last_frags = frags;
	}
	if (pstate != kAlive) {
		// Dead: press Fire after a second, as a player clicks to respawn.
		b.dead_time += dt;
		b.fire_held = b.dead_time > 1.0f && fmodf(b.dead_time, 0.5f) < 0.25f;
		b.attack_hold = 0;
		b.enemy = nullptr;
		b.goal = UINT32_MAX;
		return;
	}
	if (b.dead_time > 0)
		b.test_spot_done = false; // respawned: test spot again
	b.dead_time = 0;
	// Fire drives only animation and respawn (players.md, commands): held through each shot, as a player's
	// click, and all through a held weapon's attack.
	b.attack_hold -= dt;
	b.fire_held = b.attack_hold > 0 || b.holding;
	static float turn = [] {
		char v[32];
		return GetEnvironmentVariableA("KPCBOT_TESTTURN", v, sizeof v) ? static_cast<float>(atof(v)) : kTurnRate;
	}();
	auto nav = kp_nav();
	Vec wish = {};
	if (b.skill == 0)
		b.skill = bot_settings().skill;
	const BotSkill &sk = bot_settings().skills[b.skill - 1];
	{
		KpProfScope p(kProfSense);
		sense(b, nav.get(), dt);
	}
	b.hold_wanted = false;
	if (b.enemy && b.enemy_visible && !b.grapple) {
		KpProfScope p(kProfFight);
		wish = fight(b, nav.get(), sk, dt);
	} else if (b.enemy && nav && b.chase_time < 6) {
		// Lost sight: run along the graph to where the enemy was last seen.
		b.chase_time += dt;
		if (b.goal == UINT32_MAX) {
			b.goal = nav->graph.nearest(dv(b.last_seen));
			if (b.goal == UINT32_MAX || !plan(b, *nav, b.goal)) {
				b.enemy = nullptr;
				b.goal = UINT32_MAX;
			}
		}
		wish = roam(b, *nav, dt);
		if (b.next == 0 || b.next >= b.path.size())
			b.enemy = nullptr;
		b.view_yaw = bot_turn(b.view_yaw, b.move_yaw, sk.turn_rate * dt);
		b.view_pitch = bot_turn(b.view_pitch, 0, sk.turn_rate * dt);
	} else if (nav) {
		b.enemy = nullptr;
		b.goal = UINT32_MAX;
		wish = roam(b, *nav, dt);
		b.view_yaw = bot_turn(b.view_yaw, b.move_yaw, sk.turn_rate * dt);
		b.view_pitch = 0;
	} else {
		b.view_yaw += turn * dt;
		wish = {sinf(b.view_yaw) * kRunSpeed, 0, cosf(b.view_yaw) * kRunSpeed};
	}
	if (b.holding && !b.hold_wanted) {
		if (b.hold_ticks)
			kp_log("bots: '%s' stops %s after %.2f s at %.0f units on average; target health %.0f -> %.0f", b.name,
			       bot_weapon(b.weapon) ? bot_weapon(b.weapon)->name : "?", b.hold_time, b.hold_dist / b.hold_ticks,
			       b.hold_health, b.enemy ? field<float>(b.enemy, kHealth) : -1.0f);
		KpMessage stop; // 0x32: stop a held attack (no payload)
		kp_msg_begin(&stop);
		kp_msg_deliver(b.client, 0x32, &stop);
		b.holding = false;
	}
	b.yaw = b.view_yaw;
	b.send_timer += dt;
	if (b.send_timer < kSendInterval)
		return;
	float t = b.send_timer > 0.1f ? 0.1f : b.send_timer;
	b.send_timer = 0;
	Vec want = b.grapple == 1 && nav ? grapple_step(b, *nav, t) : physics(b, nav.get(), wish, t);
	if (b.grapple == 2 && b.on_ground) {
		b.grapple = 0;
		++b.grapples;
		kp_log("bots: '%s' landed from the grapple at (%.0f %.0f %.0f)", b.name, want.x, want.y, want.z);
	}
	KpMessage m;
	kp_msg_begin(&m);
	kp_msg_put(&m, code);
	kp_msg_put(&m, want);
	kp_msg_put(&m, static_cast<int16_t>(b.vel.x));
	kp_msg_put(&m, static_cast<int16_t>(b.vel.y));
	kp_msg_put(&m, static_cast<int16_t>(b.vel.z));
	// 1: solid; 0x20: standing on ground; 8: position forced (no fall damage from the jump to it).
	uint8_t flags = static_cast<uint8_t>(0x01 | (b.on_ground ? 0x20 : 0) | (b.teleport_flag ? 0x08 : 0));
	b.teleport_flag = false;
	kp_msg_put(&m, flags);
	{
		KpProfScope p(kProfPosition);
		kp_msg_deliver(b.client, kPlayerPosition, &m);
	}
	Vec got = object_pos(b.player);
	float ex = got.x - want.x, ey = got.y - want.y, ez = got.z - want.z;
	b.correction = {ex, ey, ez};
	if (!nav) {
		b.on_ground = b.vel.y < 0 && got.y > want.y + 0.5f;
		if (b.on_ground)
			b.vel.y = 0;
	} else if (ex * ex + ey * ey + ez * ez > 1.0f) {
		// The server's collision (doors, other players, world models we do not model) stopped us.
		if (ey > 0.5f && b.vel.y < 0) {
			b.on_ground = true;
			b.vel.y = 0;
		}
	}
	b.pos = got;
	b.log_timer += t;
	if (b.log_timer >= 2.0f) {
		b.log_timer = 0;
		kp_log("bots: '%s' pos (%.0f %.0f %.0f) vel (%.0f %.0f %.0f) %s, route %zu/%zu, goals %u, replans %u, stuck %u",
		       b.name, got.x, got.y, got.z, b.vel.x, b.vel.y, b.vel.z, b.on_ground ? "ground" : "air", b.next,
		       b.path.size(), b.goals, b.replans, b.stucks);
	}
	// View angles with every position (30 Hz; a client sends them every frame, movement.md): the server
	// turns the body from them, so a slower rate shows a turning bot in jumps.
	KpProfScope p(kProfUpdateMsg);
	send_update(b);
}
} // namespace

void kp_bots_on_enter(void *client, void *player)
{
	for (Bot &b : g_bots)
		if (b.client == client) {
			b.new_world = false;
			b.player = player;
			b.spawned = false;
		}
}

bool g_world_started;

// A new world: the old world's objects are freed. Each bot keeps its client, name, skill and character and
// forgets the rest (player, enemy, route, items); it sends nothing until the engine puts it in the new world
// (kp_bots_on_enter), as messages before that reach a freed player.
void kp_bots_world_started()
{
	static const uint8_t melee[4] = {5, 3, 6, 4};
	for (Bot &b : g_bots) {
		if (!b.client)
			continue;
		Bot keep = std::move(b);
		b = Bot{};
		b.client = keep.client;
		b.skill = keep.skill;
		memcpy(b.name, keep.name, sizeof b.name);
		memcpy(b.data, keep.data, sizeof b.data);
		b.weapon = melee[*reinterpret_cast<uint32_t *>(b.data) % 4];
		b.goal = UINT32_MAX;
		b.item_goal = -1;
		b.new_world = true;
	}
	g_world_started = true;
	std::string world = kp_bots_world_name();
	kp_log("bots: world %s", world.empty() ? "(name not found)" : world.c_str());
	if (!world.empty())
		kp_nav_world_loaded(world.c_str());
}

// Bots configured by `+bots N` or `bots=N` (brain.cpp), added on the first Update of a multiplayer world
// up to N in all (bots already in from an earlier world stay).
void add_configured_bots()
{
	g_world_started = false;
	unsigned want = bot_settings().bots, have = 0;
	if (!want || !game_type())
		return;
	for (Bot &b : g_bots)
		have += b.client != nullptr;
	static const char *const names[] = {"Gene", "Paul", "Ace", "Peter", "Tommy", "Eric", "Vinnie", "Bruce",
	                                    "Mark", "Bob", "Eddie", "Sean", "Carl", "Dave", "Lou"};
	for (unsigned i = 0; have < want && i < 15; ++i) {
		bool used = false;
		for (Bot &b : g_bots)
			used |= b.client && !strcmp(b.name, names[i]);
		if (used)
			continue;
		char msg[160];
		bool ok = kp_bot_add(names[i], 0, msg, sizeof msg);
		kp_log("bots: %s", msg);
		if (!ok)
			break;
		++have;
	}
}

void kp_bots_update(float dt)
{
	if (g_world_started)
		add_configured_bots();
	void *srv = server();
	if (!srv)
		return;
	g_time += dt;
	hook_commands();
	for (Bot &b : g_bots) {
		if (!b.client)
			continue;
		if (!listed(srv, b.client)) {
			kp_log("bots: '%s' no longer listed by the engine", b.name);
			b.client = nullptr;
			continue;
		}
		void *c = b.client;
		// A real client acknowledges the server's file list (client+0x84) before it is admitted; a bot never
		// does. The engine admits local clients (flag 2) without it and puts them in the world at once, so
		// the bot carries flag 2 only until it is in the world (game reads the flags only to add 0x20).
		uint32_t state = field<uint32_t>(c, kState);
		uint32_t &flags = field<uint32_t>(c, kFlags);
		flags |= kGotHello;
		if (state == kInWorld)
			flags &= ~kLocal;
		else
			flags |= kLocal;
		if (state != kInWorld) {
			b.init_sent = false;
			b.player = nullptr;
			continue;
		}
		if (!b.player || b.new_world)
			continue;
		if (!b.init_sent) {
			// The client's replies after entering: MID_PLAYER_MULTIPLAYER_INIT (object.lto 0xf4be0: name,
			// title, two floats, character byte, as in the client data block), then 0x15 and weapon 5 ready.
			KpMessage m;
			kp_msg_begin(&m);
			kp_msg_string(&m, b.name);
			kp_msg_string(&m, b.data + 0x83);
			kp_msg_put(&m, 0.0f);
			kp_msg_put(&m, 1.0f);
			uint8_t team = team_play() ? choose_team(b) : 0;
			kp_msg_put(&m, team); // team (teams.md: the init message's last byte)
			b.init_sent = true;
			kp_log("bots: '%s' joins game type %u, teamplay %u, team %u, skill %u, character %u", b.name, game_type(),
			       team_play(), team, b.skill ? b.skill : bot_settings().skill, *reinterpret_cast<uint32_t *>(b.data));
			kp_log("bots: '%s' sends MID_PLAYER_MULTIPLAYER_INIT", b.name);
			kp_msg_deliver(c, kMultiplayerInit, &m);
			kp_msg_begin(&m);
			kp_msg_put(&m, static_cast<uint8_t>(0));
			kp_msg_deliver(c, kPlayerReady, &m);
			kp_msg_begin(&m);
			kp_msg_put(&m, b.weapon);
			kp_msg_deliver(c, kWeaponSelectReady, &m);
			continue;
		}
		move(b, dt);
	}
}

void kp_bots_status(char *out, size_t n)
{
	size_t used = 0;
	out[0] = 0;
	for (Bot &b : g_bots)
		if (b.client && used < n)
			used += _snprintf_s(out + used, n - used, _TRUNCATE, "%s%s(state %u, player %p)", used ? ", " : "",
			                    b.name, field<uint32_t>(b.client, kState), field<void *>(b.client, kPlayer));
}

// The `bot` console command of both hosts: prints each line through `print`.
void kp_bot_command(int argc, const char *const *argv, void (*print)(const char *))
{
	char out[600];
	const char *sub = argc > 1 ? argv[1] : "status";
	if (!_stricmp(sub, "status")) {
		char status[256];
		kp_shell_status(status, sizeof status);
		_snprintf_s(out, _TRUNCATE, "kpcbot: %s", status);
	} else if (!_stricmp(sub, "add")) {
		char msg[256];
		unsigned skill = argc > 3 ? strtoul(argv[3], nullptr, 10) : 0;
		int character = -1;
		if (argc > 4) {
			char rest[128] = "";
			for (int i = 4; i < argc; ++i)
				strncat_s(rest, argv[i], _TRUNCATE);
			character = bot_character(rest);
		}
		if (argc > 4 && character < 0)
			_snprintf_s(msg, _TRUNCATE, "unknown character '%s' (starbearer, beastking, celestial, demon or 0-3)", argv[4]);
		else
			kp_bot_add(argc > 2 ? argv[2] : "Bot", skill <= 5 ? skill : 5, msg, sizeof msg, character);
		_snprintf_s(out, _TRUNCATE, "kpcbot: %s", msg);
	} else if (!_stricmp(sub, "kick")) {
		_snprintf_s(out, _TRUNCATE, "kpcbot: %d bots removed", kp_bot_kick_all());
	} else if (!_stricmp(sub, "list")) {
		char list[512];
		kp_bots_status(list, sizeof list);
		_snprintf_s(out, _TRUNCATE, "kpcbot: bots: %s", list[0] ? list : "none");
	} else {
		_snprintf_s(out, _TRUNCATE, "kpcbot: unknown subcommand '%s' (try: bot status|add <name> [skill 1-5] [character]|list|kick)", sub);
	}
	print(out);
}
