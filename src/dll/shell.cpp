// The engine/game boundary (Documentation/engine/interface.md): wrap object.lto's
// GetServerShellFunctions, then swap entries of the server shell's callback table.
#include "dll/kpcbot.h"
#include "dll/brain.h"

#include <stdio.h>
#include <string.h>

namespace
{
using ObjectDLLSetupFn = void **(__cdecl *)(int *count, void *server_de, int *version);
using CreateShellFn = void *(__cdecl *)(void *server_de);
using DeleteShellFn = void(__cdecl *)(void *shell);
using GetShellFunctionsFn = void(__cdecl *)(CreateShellFn *create, DeleteShellFn *destroy);
using UpdateFn = void(__cdecl *)(void *shell, float dt);
using PostStartWorldFn = void(__cdecl *)(void *shell);
using ClientEnterWorldFn = void *(__cdecl *)(void *shell, void *client, void *data, uint32_t len);

// Callback table at shell+0x04; entry offsets from the shell base (build kpc-3a03f879).
constexpr int kTable = 0x04;
constexpr int kClientEnterWorld = 0x10;
constexpr int kPostStartWorld = 0x1c;
constexpr int kMessage = 0x24;
constexpr int kUpdate = 0x34;

ObjectDLLSetupFn g_setup;
GetShellFunctionsFn g_get_functions;
CreateShellFn g_create;
DeleteShellFn g_delete;
UpdateFn g_update;
PostStartWorldFn g_post_start;
ClientEnterWorldFn g_enter;
void *g_shell;
HMODULE g_object; // object.lto, a known build

// Console command 0x2d `spectator` (players.md, MID_CON_COMMAND): the shell ctor registers it with flags 3
// (local client only, not in multiplayer). With the `spectators` setting kpcbot clears them.
constexpr uintptr_t kSpectatorCommandFlags = 0x16d8a0 + 4 * 0x2d;

void allow_spectators()
{
	if (!g_object || !bot_settings().spectators)
		return;
	auto *flags = reinterpret_cast<uint32_t *>(reinterpret_cast<uint8_t *>(g_object) + kSpectatorCommandFlags);
	if (*flags != 3) {
		kp_log("spectators: command flags %u, expected 3; left alone", *flags);
		return;
	}
	*flags = 0;
	kp_log("spectators: console command `spectator` allowed");
}
void *g_server_de;

uint32_t g_ticks, g_ticks_window;
DWORD g_window_start;
float g_dt_sum;

void **entry(void *shell, int offset)
{
	return reinterpret_cast<void **>(static_cast<uint8_t *>(shell) + offset);
}

void __cdecl kp_update(void *shell, float dt)
{
	DWORD now = GetTickCount();
	if (g_ticks++ == 0) {
		kp_log("shell Update: first tick, dt %.4f", dt);
		g_window_start = now;
	}
	g_ticks_window++;
	g_dt_sum += dt;
	if (now - g_window_start >= 5000) {
		kp_log("shell Update: %u ticks in %.1f s (dt sum %.2f s), %u total", g_ticks_window,
		       (now - g_window_start) / 1000.0, g_dt_sum, g_ticks);
		g_window_start = now;
		g_ticks_window = 0;
		g_dt_sum = 0;
	}
	{
		KpProfScope p(kProfBots);
		kp_bots_update(dt);
	}
	{
		KpProfScope p(kProfGame);
		g_update(shell, dt);
	}
	kp_prof_tick();
}

// Test only (KPCBOT_MSGTRACE=1): logs each client message and the values the game reads from it, by
// swapping the engine reader's vtable for a logging copy during the call (message.cpp).
using MessageFn = void(__cdecl *)(void *shell, void *client, uint32_t id, void *reader);
MessageFn g_message;

void __cdecl kp_message(void *shell, void *client, uint32_t id, void *reader)
{
	kp_msg_trace(client, id, reader, [&] { g_message(shell, client, id, reader); });
}

void __cdecl kp_post_start_world(void *shell)
{
	kp_log("shell PostStartWorld");
	g_post_start(shell);
	kp_bots_world_started();
}

void *__cdecl kp_client_enter_world(void *shell, void *client, void *data, uint32_t len)
{
	void *obj = g_enter(shell, client, data, len);
	kp_log("shell OnClientEnterWorld: client %p, data %p len %u -> object %p", client, data, len, obj);
	kp_bots_on_enter(client, obj);
	if (GetEnvironmentVariableW(L"KPCBOT_DUMP", nullptr, 0)) {  // test only
		if (data)
			kp_log_hex("client data", data, len < 1024 ? len : 1024);
		kp_log_hex("client record", client, 0x300);
	}
	return obj;
}

void *__cdecl kp_create_shell(void *server_de)
{
	void *shell = g_create(server_de);
	kp_log("CreateServerShell(ServerDE %p) -> shell %p", server_de, shell);
	if (!shell)
		return shell;
	g_shell = shell;
	g_ticks = 0;
	allow_spectators();
	g_update = static_cast<UpdateFn>(*entry(shell, kUpdate));
	g_post_start = static_cast<PostStartWorldFn>(*entry(shell, kPostStartWorld));
	g_enter = static_cast<ClientEnterWorldFn>(*entry(shell, kClientEnterWorld));
	*entry(shell, kUpdate) = reinterpret_cast<void *>(kp_update);
	*entry(shell, kPostStartWorld) = reinterpret_cast<void *>(kp_post_start_world);
	*entry(shell, kClientEnterWorld) = reinterpret_cast<void *>(kp_client_enter_world);
	g_message = static_cast<MessageFn>(*entry(shell, kMessage));
	if (GetEnvironmentVariableW(L"KPCBOT_MSGTRACE", nullptr, 0))
		*entry(shell, kMessage) = reinterpret_cast<void *>(kp_message);
	kp_log("shell table at %p hooked: Update %p, PostStartWorld %p, OnClientEnterWorld %p",
	       static_cast<void *>(entry(shell, kTable)), reinterpret_cast<void *>(g_update),
	       reinterpret_cast<void *>(g_post_start), reinterpret_cast<void *>(g_enter));
	return shell;
}

void __cdecl kp_delete_shell(void *shell)
{
	kp_log("DeleteServerShell(%p) after %u ticks", shell, g_ticks);
	if (shell == g_shell)
		g_shell = nullptr;
	g_delete(shell);
}

void __cdecl kp_get_shell_functions(CreateShellFn *create, DeleteShellFn *destroy)
{
	g_get_functions(create, destroy);
	g_create = *create;
	g_delete = *destroy;
	*create = kp_create_shell;
	*destroy = kp_delete_shell;
}

void **__cdecl kp_object_dll_setup(int *count, void *server_de, int *version)
{
	void **defs = g_setup(count, server_de, version);
	g_server_de = server_de;
	kp_log("ObjectDLLSetup(ServerDE %p) -> %d class definitions, version %d", server_de, count ? *count : -1,
	       version ? *version : -1);
	return defs;
}
} // namespace

FARPROC kp_wrap_export(HMODULE module, const char *name, FARPROC original)
{
	bool setup = !strcmp(name, "ObjectDLLSetup");
	bool shell = !strcmp(name, "GetServerShellFunctions");
	if (!original || (!setup && !shell))
		return original;
	wchar_t path[MAX_PATH] = L"?";
	GetModuleFileNameW(module, path, MAX_PATH);
	int build = kp_object_build(module);
	kp_log("lookup %s in %ls (module %p): build %d", name, path, (void *)module, build);
	if (build < 0)
		return original;
	g_object = module;
	if (setup) {
		g_setup = reinterpret_cast<ObjectDLLSetupFn>(original);
		return reinterpret_cast<FARPROC>(kp_object_dll_setup);
	}
	g_get_functions = reinterpret_cast<GetShellFunctionsFn>(original);
	return reinterpret_cast<FARPROC>(kp_get_shell_functions);
}

void kp_shell_status(char *out, size_t n)
{
	_snprintf_s(out, n, _TRUNCATE, "shell %p, %u updates, ServerDE %p", g_shell, g_ticks, g_server_de);
}

void kp_shell_message(void *client, uint8_t id, void *reader)
{
	if (!g_shell)
		return;
	g_message(g_shell, client, id, reader);
}

void *kp_shell()
{
	return g_shell;
}

void *kp_server_de()
{
	return g_server_de;
}
