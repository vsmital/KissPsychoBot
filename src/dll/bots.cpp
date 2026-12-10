// Bots as engine clients with no connection (Documentation/engine/clients.md): server.dll's own
// CreateClient builds the record, so the game's OnAddClient / OnClientEnterWorld make the player.
// Dedicated.exe (server.dll) only for now; runs on the main thread (console command, shell Update).
#include "dll/kpcbot.h"

#include <math.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>

namespace
{
// server.dll build 93178237... (kpc-3a03f879), RVAs.
constexpr char kServerBuild[] = "93178237bf15f09b5f9316232309d30df623a9c62cc296874dd83c51aa5e40bf";
constexpr uintptr_t kServerGlobal = 0x4e3d0; // CServerMgr *
constexpr uintptr_t kCreateClient = 0x1e3df; // cdecl Client *(server, conn, isLocal)
constexpr uintptr_t kRemoveClient = 0x1e94b; // cdecl void(server, client)
// CServerMgr
constexpr int kClientList = 0x2f8; // sentinel node; first node at +0x2fc (node+4 = next, node+8 = client)
// Client record (0x2d8 bytes)
constexpr int kClientData = 0x0c, kClientDataLen = 0x10;
constexpr int kUserData = 0x2a8, kPlayer = 0x2a4, kId = 0x2ac, kState = 0x2b0, kFlags = 0x2b8, kConn = 0x2c0;
constexpr uint32_t kGotHello = 0x100, kLocal = 2;
constexpr uint32_t kInWorld = 3;
constexpr uint8_t kMultiplayerInit = 0x17;
// Client messages (Documentation/engine/players.md; formats as recorded from a real client 2026-12-10).
constexpr uint8_t kPlayerPosition = 0x10, kPlayerUpdate = 0x11, kPlayerReady = 0x15, kWeaponSelectReady = 0x2d, kWeaponAttack = 0x31;
// CPlayerObj fields
constexpr int kObjHandle = 0x08, kMoveCode = 0x1b0, kPlayerState = 0x198, kYaw = 0xfc, kHealth = 0x1cc, kFrags = 0x250;
constexpr uint32_t kAlive = 1;
// ServerDE function pointers (cdecl)
constexpr int kGetObjectPos = 0x1d0, kIsCommandOn = 0x134;
constexpr int kCommandFire = 31;
constexpr float kGravity = -1200.0f, kRunSpeed = 280.0f, kTurnRate = 1.2f, kSendInterval = 1.0f / 30;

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
	float yaw, send_timer, update_timer, log_timer, fire_timer;
	uint32_t shots, last_pstate;
	float dead_time;
	int last_frags;
	bool fire_held; // the bot's Fire command, as IsCommandOn reports it
	char data[kDataLen];
	char name[32];
	bool init_sent;
};

HMODULE g_engine;
Bot g_bots[16];

template <typename T> T &field(void *p, int off)
{
	return *reinterpret_cast<T *>(static_cast<uint8_t *>(p) + off);
}

void *server()
{
	return g_engine ? *reinterpret_cast<void **>(reinterpret_cast<uintptr_t>(g_engine) + kServerGlobal) : nullptr;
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

void kp_bots_attach(HMODULE server_dll)
{
	char hex[65];
	if (!kp_sha256_module(server_dll, hex) || strcmp(hex, kServerBuild)) {
		kp_log("bots: server.dll build unknown, bots disabled");
		return;
	}
	g_engine = server_dll;
	kp_log("bots: server.dll known");
}

bool kp_bot_add(const char *name, char *msg, size_t n)
{
	void *srv = server();
	if (!srv) {
		_snprintf_s(msg, n, _TRUNCATE, "no server running");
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
	memset(b, 0, sizeof *b);
	strncpy_s(b->name, name, _TRUNCATE);
	strncpy_s(b->data + 4, 0x7f, name, _TRUNCATE);
	strcpy_s(b->data + 0x83, 0x7f, "No Title");
	float one = 1.0f;
	memcpy(b->data + 0x108, &one, 4);
	using CreateFn = void *(__cdecl *)(void *, void *, int);
	void *c = reinterpret_cast<CreateFn>(reinterpret_cast<uintptr_t>(g_engine) + kCreateClient)(srv, nullptr, 0);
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
			reinterpret_cast<RemoveFn>(reinterpret_cast<uintptr_t>(g_engine) + kRemoveClient)(srv, b.client);
			k++;
		}
		b.client = nullptr;
	}
	return k;
}

namespace
{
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
	kp_msg_put(&m, 0.0f);                     // pitch
	kp_msg_put(&m, b.yaw);
	kp_msg_put(&m, b.pos);
	kp_msg_deliver(b.client, kPlayerUpdate, &m);
}

// ServerDE+0x134 IsCommandOn(HCLIENT, command): the engine keeps a connected client's command state;
// for a bot we answer from the bot (a dead player respawns on Fire or Use, object.lto 0xef960).
using IsCommandOnFn = int(__cdecl *)(void *client, int command);
IsCommandOnFn g_is_command_on;

int __cdecl kp_is_command_on(void *client, int command)
{
	for (Bot &b : g_bots)
		if (b.client && b.client == client)
			return command == kCommandFire && b.fire_held;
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
void fire(Bot &b, Vec origin, Vec dir)
{
	KpMessage m;
	kp_msg_begin(&m);
	kp_msg_put(&m, static_cast<uint8_t>(0xff));
	kp_msg_put(&m, origin);
	kp_msg_put(&m, dir);
	kp_msg_put(&m, static_cast<uint8_t>(0));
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
		kp_log("bots: '%s' at (%.0f %.0f %.0f), move code %u", b.name, b.pos.x, b.pos.y, b.pos.z, code);
	}
	test_spot(b, code);
	uint32_t pstate = field<uint32_t>(b.player, kPlayerState);
	if (pstate != b.last_pstate) {
		kp_log("bots: '%s' player state %u -> %u, health %.0f, frags %d", b.name, b.last_pstate, pstate,
		       field<float>(b.player, kHealth), field<int>(b.player, kFrags));
		b.last_pstate = pstate;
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
		return;
	}
	if (b.dead_time > 0)
		b.test_spot_done = false; // respawned: test spot again
	b.dead_time = 0;
	b.fire_held = false;
	static float turn = [] {
		char v[32];
		return GetEnvironmentVariableA("KPCBOT_TESTTURN", v, sizeof v) ? static_cast<float>(atof(v)) : kTurnRate;
	}();
	float speed = kRunSpeed;
	// Test only: KPCBOT_TESTATTACK=1 chases the first human player and attacks at close range.
	static bool attack = GetEnvironmentVariableA("KPCBOT_TESTATTACK", nullptr, 0) != 0;
	void *target = attack ? nearest_player(b) : nullptr;
	if (target && field<uint32_t>(target, kPlayerState) == kAlive) {
		Vec t = object_pos(target);
		float dx = t.x - b.pos.x, dy = t.y - b.pos.y, dz = t.z - b.pos.z;
		float dist = sqrtf(dx * dx + dz * dz);
		b.yaw = atan2f(dx, dz);
		if (dist < 60)
			speed = 0;
		b.fire_timer += dt;
		if (dist < 150 && b.fire_timer >= 0.25f) {
			b.fire_timer = 0;
			float len = sqrtf(dx * dx + dy * dy + dz * dz);
			Vec origin = {b.pos.x, b.pos.y + 20, b.pos.z};
			Vec dir = {dx / len, (dy - 20) / len, dz / len};
			fire(b, origin, dir);
			b.shots++;
			if (b.shots % 20 == 1)
				kp_log("bots: '%s' attacks at %.0f units (%u shots)", b.name, dist, b.shots);
		}
	} else {
		b.yaw += turn * dt;
	}
	b.vel.x = sinf(b.yaw) * speed;
	b.vel.z = cosf(b.yaw) * speed;
	b.vel.y += kGravity * dt;
	if (b.vel.y < -2000)
		b.vel.y = -2000;
	b.send_timer += dt;
	if (b.send_timer < kSendInterval)
		return;
	float t = b.send_timer;
	b.send_timer = 0;
	Vec want = {b.pos.x + b.vel.x * t, b.pos.y + b.vel.y * t, b.pos.z + b.vel.z * t};
	KpMessage m;
	kp_msg_begin(&m);
	kp_msg_put(&m, code);
	kp_msg_put(&m, want);
	kp_msg_put(&m, static_cast<int16_t>(b.vel.x));
	kp_msg_put(&m, static_cast<int16_t>(b.vel.y));
	kp_msg_put(&m, static_cast<int16_t>(b.vel.z));
	kp_msg_put(&m, static_cast<uint8_t>(b.on_ground ? 0x21 : 0x01));
	kp_msg_deliver(b.client, kPlayerPosition, &m);
	Vec got = object_pos(b.player);
	b.on_ground = b.vel.y < 0 && got.y > want.y + 0.5f;
	if (b.on_ground)
		b.vel.y = 0;
	b.pos = got;
	b.log_timer += t;
	if (b.log_timer >= 2.0f) {
		b.log_timer = 0;
		kp_log("bots: '%s' pos (%.0f %.0f %.0f) vel (%.0f %.0f %.0f) %s", b.name, got.x, got.y, got.z, b.vel.x, b.vel.y,
		       b.vel.z, b.on_ground ? "ground" : "air");
	}
	b.update_timer += t;
	if (b.update_timer >= 0.08f) {
		b.update_timer = 0;
		send_update(b);
	}
}
} // namespace

void kp_bots_on_enter(void *client, void *player)
{
	for (Bot &b : g_bots)
		if (b.client == client) {
			b.player = player;
			b.spawned = false;
		}
}

void kp_bots_update(float dt)
{
	void *srv = server();
	if (!srv)
		return;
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
		if (!b.player)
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
			kp_msg_put(&m, static_cast<uint8_t>(0));
			b.init_sent = true;
			kp_log("bots: '%s' sends MID_PLAYER_MULTIPLAYER_INIT", b.name);
			kp_msg_deliver(c, kMultiplayerInit, &m);
			kp_msg_begin(&m);
			kp_msg_put(&m, static_cast<uint8_t>(0));
			kp_msg_deliver(c, kPlayerReady, &m);
			kp_msg_begin(&m);
			kp_msg_put(&m, static_cast<uint8_t>(5));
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
