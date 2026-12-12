#pragma once
#include <windows.h>

#include <stdint.h>

// log.cpp: %LOCALAPPDATA%\kpcbot\kpcbot.log, shared by every process of a session (appended).
void kp_log_open();
void kp_log(const char *fmt, ...);
// Logs len bytes at p as hex and ASCII, 16 per line, each line prefixed by what and the offset.
void kp_log_hex(const char *what, const void *p, size_t len);

// hook.cpp: swap one import address table entry of `module`. Returns the previous target or null.
void *kp_hook_import(HMODULE module, const char *dll, const char *function, void *replacement);
// By name, or by ordinal when function is null.
void *kp_hook_import_ex(HMODULE module, const char *dll, const char *function, uint16_t ordinal, void *replacement);

// net.cpp: BindIP compat fix on a module's Winsock bind; KPCBOT_NETTRACE=1 also logs its socket calls.
void kp_net_attach(HMODULE module, const char *what);

// build.cpp: SHA-256 of a module's file; index into the known object.lto builds, or -1.
bool kp_sha256_module(HMODULE module, char hex[65]);
int kp_object_build(HMODULE module);

// shell.cpp: wraps object.lto's exports as server.dll / client.exe look them up by name.
FARPROC kp_wrap_export(HMODULE module, const char *name, FARPROC original);
void kp_shell_status(char *out, size_t n);
void *kp_server_de();
void *kp_shell(); // the game's server shell object, null outside a game
// Calls the game's OnMessage(client, id, reader) on the current shell.
void kp_shell_message(void *client, uint8_t id, void *reader);

// bots.cpp: bots as engine clients without a connection (server.dll, main thread only).
void kp_bots_attach(HMODULE server_dll);
void kp_host_attach(HMODULE cshell); // client.exe: `bot` console command; test only: KPCBOT_HOST=<world> hosts
void kp_bots_world_started(); // shell PostStartWorld: queue the configured bots (added on the next Update)
// skill 0: the settings default; character -1: the settings' list by slot (brain.h)
bool kp_bot_add(const char *name, unsigned skill, char *msg, size_t n, int character = -1);
int kp_bot_kick_all();
void kp_bot_command(int argc, const char *const *argv, void (*print)(const char *)); // `bot` console command
void kp_bots_update(float dt);
void kp_bots_on_enter(void *client, void *player);
void kp_bots_status(char *out, size_t n);

// message.cpp: client messages built by us, read by the game through its own OnMessage.
struct KpMessage {
	uint32_t len;
	uint8_t data[1024];
};
void kp_msg_begin(KpMessage *m);
void kp_msg_put(KpMessage *m, const void *p, size_t n);
template <typename T> void kp_msg_put(KpMessage *m, T v) { kp_msg_put(m, &v, sizeof v); }
void kp_msg_string(KpMessage *m, const char *s);
void kp_msg_deliver(void *client, uint8_t id, const KpMessage *m);
// Test only: runs call() with the reader's vtable swapped for a logging copy (values read are logged).
#include <functional>
void kp_msg_trace(void *client, uint32_t id, void *reader, const std::function<void()> &call);

// dedicated.cpp: Dedicated.exe console command and test hook.
void kp_dedicated_attach(HMODULE exe);

// log.cpp, test only (KPCBOT_PROFILE=1): time spent per section, logged every 5 s from the shell Update.
enum KpProfSection { kProfGame, kProfBots, kProfSense, kProfFight, kProfRoam, kProfPlan, kProfPhysics, kProfPosition, kProfUpdateMsg, kProfCount };
bool kp_prof_on();
void kp_prof_add(int section, double ms);
void kp_prof_tick(); // ends one server tick
struct KpProfScope {
	int section;
	LARGE_INTEGER t0;
	explicit KpProfScope(int s) : section(s) { if (kp_prof_on()) QueryPerformanceCounter(&t0); }
	~KpProfScope()
	{
		if (!kp_prof_on())
			return;
		LARGE_INTEGER t1, f;
		QueryPerformanceCounter(&t1);
		QueryPerformanceFrequency(&f);
		kp_prof_add(section, (t1.QuadPart - t0.QuadPart) * 1000.0 / f.QuadPart);
	}
};
