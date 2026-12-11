// Test only (KPCBOT_HOST=worlds/deathmatch/PM01): client.exe hosts a multiplayer game on that world
// without the menu, doing what the Host Game screen does (cshell.dll 0x15560; Documentation/engine/
// dedicated.md, "Scripted host without the screen"). Settings come from +c_Var on the command line.
#include "dll/kpcbot.h"

#include <psapi.h>
#include <string.h>

namespace
{
constexpr char kCshellBuild[] = "703813a4dff8da967f5cc81bd587ad63b3c20b2b3b15dbbdb04459cf9f0db5e9";
// cshell.dll RVAs (build kpc-3a03f879)
constexpr uintptr_t kUpdateSlot = 0xff754;   // CClientShell vtable +0x34
constexpr uintptr_t kUpdate = 0xc8bc0;
constexpr uintptr_t kClientDE = 0x1c8dfc;    // ClientDE *
constexpr uintptr_t kSettings = 0x1d30e4;    // settings object *
constexpr uintptr_t kNetMgr = 0x1c5db0;      // +4 NetHost (0x104c), +0x1050 game info (0x1914)
constexpr uintptr_t kNetInit = 0xbf6d0;      // thiscall NetMgr, returns al = 1 on success
constexpr uintptr_t kGameInfoFill = 0xbf990; // thiscall NetMgr
constexpr uintptr_t kSet = 0xdb800;          // thiscall settings (group, index, float)
constexpr uintptr_t kSetString = 0xdb980;    // thiscall settings (group, index, const char *)
constexpr uintptr_t kLoadString = 0xdcca0;   // cdecl const char *(id)
constexpr uintptr_t kSelectService = 0x15500;
constexpr uintptr_t kSession = 0xdcb30; // cdecl (buf, len, name, host, level, type, plrs, maxc)
constexpr uintptr_t kClientData = 0x1c8738;  // 0x110, filled by thiscall 0xb9910
constexpr uintptr_t kClientDataFill = 0xb9910;
constexpr uintptr_t kEnterLoading = 0xcdc80; // thiscall shell (bool)
constexpr uintptr_t kLeaveLoading = 0xcdcf0; // thiscall shell (state)
constexpr int kState = 0x1398;               // shell game state: 2 menu
constexpr int kNetPort = 0x19c0, kMaxPlayers = 0x1918; // settings, floats

using UpdateFn = void(__fastcall *)(void *shell, void *);
uintptr_t g_base;
UpdateFn g_update;
char g_world[100];
unsigned g_frames;

template <typename T> T at(uintptr_t rva)
{
	return reinterpret_cast<T>(g_base + rva);
}

template <typename T> T &field(void *p, int off)
{
	return *reinterpret_cast<T *>(static_cast<uint8_t *>(p) + off);
}

void host(void *shell)
{
	auto net = at<void *>(kNetMgr);
	if (!reinterpret_cast<bool(__fastcall *)(void *, void *)>(at<void *>(kNetInit))(net, nullptr)) {
		kp_log("host: networking init failed");
		return;
	}
	void *settings = *at<void **>(kSettings);
	reinterpret_cast<void(__fastcall *)(void *, void *, int, int, float)>(at<void *>(kSet))(settings, nullptr, 8, 5, 1.f);
	const char *tcp = reinterpret_cast<const char *(__cdecl *)(int)>(at<void *>(kLoadString))(6);
	reinterpret_cast<void(__fastcall *)(void *, void *, int, int, const char *)>(at<void *>(kSetString))(settings, nullptr, 8, 0xf, tcp);
	reinterpret_cast<void(__fastcall *)(void *, void *)>(at<void *>(kSelectService))(nullptr, nullptr);

	auto nethost = at<uint8_t *>(kNetMgr + 4);
	auto info = at<uint8_t *>(kNetMgr + 0x1050);
	memset(nethost, 0, 0x104c);
	memset(info, 0, 0x1914);
	field<int>(info, 0x1914) = 0; // 0x1c8714
	int port = static_cast<int>(field<float>(settings, kNetPort));
	int maxp = static_cast<int>(field<float>(settings, kMaxPlayers)) & 0xff;
	field<int>(nethost, 0) = port;
	field<int>(nethost, 8) = maxp;
	const char *level = strrchr(g_world, '/') ? strrchr(g_world, '/') + 1 : g_world;
	reinterpret_cast<void(__cdecl *)(char *, int, const char *, const char *, const char *, int, int, int)>(at<void *>(kSession))(
	    reinterpret_cast<char *>(nethost + 0xc), 0x1000, "kpcbot", "ClientHost", level, 1, 0, maxp);
	reinterpret_cast<void(__fastcall *)(void *, void *)>(at<void *>(kGameInfoFill))(net, nullptr);
	strncpy_s(reinterpret_cast<char *>(info + 0x40), 0x7f, g_world, _TRUNCATE); // maps[0]
	field<int>(info, 0x1910) = 1;                                                 // map count
	reinterpret_cast<void(__fastcall *)(void *, void *)>(at<void *>(kClientDataFill))(at<void *>(kClientData), nullptr);
	reinterpret_cast<void(__fastcall *)(void *, void *, int)>(at<void *>(kEnterLoading))(shell, nullptr, 0);

	static uint8_t req[0x11f8];
	memset(req, 0, sizeof req);
	field<int>(req, 0) = 0; // STARTGAME_HOST
	strncpy_s(reinterpret_cast<char *>(req + 4), 100, g_world, _TRUNCATE);
	memcpy(req + 0x198, nethost, 0x104c);
	field<void *>(req, 0x11e8) = info;
	field<uint32_t>(req, 0x11ec) = 0x1914;
	field<void *>(req, 0x11f0) = at<void *>(kClientData);
	field<uint32_t>(req, 0x11f4) = 0x110;
	void *client_de = *at<void **>(kClientDE);
	auto start = reinterpret_cast<int(__cdecl *)(void *)>(static_cast<void **>(client_de)[1]); // ClientDE+4 StartGame
	int r = start(req);
	kp_log("host: StartGame %s port %d max %d -> %d", g_world, port, maxp, r);
	if (r)
		reinterpret_cast<void(__fastcall *)(void *, void *, int)>(at<void *>(kLeaveLoading))(shell, nullptr, 2);
}

void __fastcall kp_client_update(void *shell, void *edx)
{
	// Host once, a second after the menu is up (state 2).
	static int last = -1;
	if (field<int>(shell, kState) != last) {
		last = field<int>(shell, kState);
		kp_log("host: client shell state %d", last);
	}
	if (g_world[0] && field<int>(shell, kState) == 2 && ++g_frames == 30) {
		kp_log("host: menu up, hosting %s", g_world);
		host(shell);
		g_world[0] = 0;
	}
	g_update(shell, edx);
}
// Logs an access violation with module+rva of the fault and of stack words that point into code.
LONG CALLBACK crash_log(EXCEPTION_POINTERS *e)
{
	if (e->ExceptionRecord->ExceptionCode != EXCEPTION_ACCESS_VIOLATION)
		return EXCEPTION_CONTINUE_SEARCH;
	auto where = [](uintptr_t a, char *out, size_t n) {
		HMODULE m = nullptr;
		char name[MAX_PATH] = "?";
		if (GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
		                       reinterpret_cast<LPCSTR>(a), &m) && m) {
			GetModuleBaseNameA(GetCurrentProcess(), m, name, sizeof name);
			_snprintf_s(out, n, _TRUNCATE, "%s+%x", name, static_cast<unsigned>(a - reinterpret_cast<uintptr_t>(m)));
			return true;
		}
		return false;
	};
	char buf[128];
	CONTEXT *c = e->ContextRecord;
	where(c->Eip, buf, sizeof buf);
	kp_log("crash: access violation at %s (%08lx), address %08lx, ecx %08lx edx %08lx", buf, c->Eip,
	       static_cast<unsigned long>(e->ExceptionRecord->ExceptionInformation[1]), c->Ecx, c->Edx);
	auto sp = reinterpret_cast<uintptr_t *>(c->Esp);
	for (int i = 0, shown = 0; i < 256 && shown < 16; ++i) {
		uintptr_t v;
		__try {
			v = sp[i];
		} __except (EXCEPTION_EXECUTE_HANDLER) {
			break;
		}
		MEMORY_BASIC_INFORMATION mi;
		if (VirtualQuery(reinterpret_cast<void *>(v), &mi, sizeof mi) && (mi.Protect & (PAGE_EXECUTE_READ | PAGE_EXECUTE)) &&
		    where(v, buf, sizeof buf)) {
			kp_log("crash:   [esp+%x] %s", i * 4, buf);
			++shown;
		}
	}
	return EXCEPTION_CONTINUE_SEARCH;
}
} // namespace

void kp_host_attach(HMODULE cshell)
{
	if (g_base || !GetEnvironmentVariableA("KPCBOT_HOST", g_world, sizeof g_world) || !g_world[0])
		return;
	char hex[65];
	if (!kp_sha256_module(cshell, hex) || strcmp(hex, kCshellBuild)) {
		kp_log("host: cshell.dll build unknown");
		return;
	}
	g_base = reinterpret_cast<uintptr_t>(cshell);
	AddVectoredExceptionHandler(1, crash_log);
	auto slot = at<void **>(kUpdateSlot);
	if (*slot != at<void *>(kUpdate)) {
		kp_log("host: Update slot holds %p, not %p", *slot, at<void *>(kUpdate));
		return;
	}
	DWORD old;
	VirtualProtect(slot, sizeof *slot, PAGE_READWRITE, &old);
	g_update = reinterpret_cast<UpdateFn>(*slot);
	*slot = reinterpret_cast<void *>(kp_client_update);
	VirtualProtect(slot, sizeof *slot, old, &old);
	kp_log("host: cshell.dll at %p, Update hooked; will host %s", (void *)cshell, g_world);
}
