// client.exe's client shell (cshell.dll): the `bot` command in the in-game console, and, test only
// (KPCBOT_HOST=worlds/deathmatch/PM01), hosting a multiplayer game on that world without the menu,
// doing what the Host Game screen does (cshell.dll 0x15560; Documentation/engine/dedicated.md,
// "Scripted host without the screen"). Settings come from +c_Var on the command line.
#include "dll/kpcbot.h"

#include <algorithm>
#include <vector>

#include <psapi.h>
#include <stdlib.h>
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
constexpr uintptr_t kConsole = 0x1c8de0; // console interface *: vt+0x40 thiscall Register(name, cdecl fn(argc, argv))
constexpr int kRegister = 0x40, kRun = 0x28; // vt+0x28 thiscall RunConsoleString(line) (cshell 0x2794b)
constexpr int kPrint = 0x220; // ClientDE: print a line to the console (cshell 0xc39b2)

using UpdateFn = void(__fastcall *)(void *shell, void *);
uintptr_t g_base;
UpdateFn g_update;
char g_world[100];  // the first world
char g_worlds[400]; // KPCBOT_HOST: ';'-separated worlds, the game's map list (rotation)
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
	int maps = 0; // game info +0x40 maps[50][0x7f], count +0x1910
	char list[sizeof g_worlds];
	strcpy_s(list, g_worlds);
	char *next = nullptr;
	for (char *w = strtok_s(list, ";", &next); w && maps < 50; w = strtok_s(nullptr, ";", &next))
		strncpy_s(reinterpret_cast<char *>(info + 0x40 + 0x7f * maps++), 0x7f, w, _TRUNCATE);
	field<int>(info, 0x1910) = maps;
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

void console_print(const char *line)
{
	kp_log("bot> %s", line);
	void *client_de = *at<void **>(kClientDE);
	if (!client_de)
		return;
	char buf[600];
	size_t n = 0;
	for (const char *p = line; *p && n < sizeof buf - 1; ++p)
		if (*p != '%')
			buf[n++] = *p;
	buf[n] = 0;
	void *fn = static_cast<void **>(client_de)[kPrint / 4];
	// One argument; whether the callee pops it is not known, so the stack pointer is restored either way.
	__asm {
		mov esi, esp
		lea eax, buf
		push eax
		call fn
		mov esp, esi
	}
}

// The client console passes the arguments without the command's own name.
void __cdecl cmd_bot(int argc, const char **argv)
{
	const char *all[16] = {"bot"};
	int n = 1;
	for (int i = 0; i < argc && n < 16; ++i)
		all[n++] = argv[i];
	kp_bot_command(n, all, console_print);
}

void register_command()
{
	void *console = *at<void **>(kConsole);
	if (!console)
		return;
	auto reg = reinterpret_cast<void(__fastcall *)(void *, void *, const char *, void *)>((*static_cast<void ***>(console))[kRegister / 4]);
	reg(console, nullptr, "bot", reinterpret_cast<void *>(cmd_bot));
	kp_log("host: console command 'bot' registered");
}

// Test only: KPCBOT_CEXEC runs ';'-separated console lines once the game is in play (state 1), a line
// "wait <ms>" pausing before the next.
char g_exec[1024];
char *g_exec_next;
DWORD g_exec_at;

void run_exec(void *shell)
{
	static bool loaded;
	if (!loaded) {
		loaded = true;
		if (GetEnvironmentVariableA("KPCBOT_CEXEC", g_exec, sizeof g_exec))
			g_exec_next = g_exec;
	}
	if (!g_exec_next || field<int>(shell, kState) != 1 || GetTickCount() < g_exec_at)
		return;
	char *line = g_exec_next;
	char *end = strchr(line, ';');
	g_exec_next = end ? end + 1 : nullptr;
	if (end)
		*end = 0;
	if (!_strnicmp(line, "wait ", 5)) {
		g_exec_at = GetTickCount() + strtoul(line + 5, nullptr, 10);
		return;
	}
	void *console = *at<void **>(kConsole);
	kp_log("host: console> %s", line);
	reinterpret_cast<void(__fastcall *)(void *, void *, const char *)>((*static_cast<void ***>(console))[kRun / 4])(console, nullptr, line);
}

// Test only (KPCBOT_FRAMES=1): every 5 s, frame intervals (between Update calls) and the time inside the
// shell's Update, which draws the frame and flips it.
struct FrameStats {
	std::vector<double> gaps, inside;
	LARGE_INTEGER last{}, window{};
	double freq = 0;
};

void frame_report(FrameStats &f, int state)
{
	auto pct = [](std::vector<double> v, double p) {
		std::sort(v.begin(), v.end());
		return v.empty() ? 0.0 : v[static_cast<size_t>(p * (v.size() - 1))];
	};
	double sum = 0;
	unsigned over33 = 0, over50 = 0, over100 = 0;
	for (double g : f.gaps) {
		sum += g;
		over33 += g > 33.4;
		over50 += g > 50;
		over100 += g > 100;
	}
	double in = 0;
	for (double v : f.inside)
		in += v;
	size_t n = f.gaps.size();
	kp_log("frames: state %d, %zu frames, %.1f fps; gap median %.1f, 95%% %.1f, 99%% %.1f, max %.1f ms; over 33 ms %u, "
	       "50 ms %u, 100 ms %u; in Update %.1f ms on average (95%% %.1f, max %.1f)",
	       state, n, n ? 1000.0 * n / sum : 0.0, pct(f.gaps, .5), pct(f.gaps, .95), pct(f.gaps, .99),
	       pct(f.gaps, 1), over33, over50, over100, n ? in / n : 0.0, pct(f.inside, .95), pct(f.inside, 1));
	f.gaps.clear();
	f.inside.clear();
}

void __fastcall kp_client_update(void *shell, void *edx)
{
	static bool timing = GetEnvironmentVariableA("KPCBOT_FRAMES", nullptr, 0) != 0;
	static FrameStats fs;
	LARGE_INTEGER t0{};
	if (timing) {
		QueryPerformanceCounter(&t0);
		if (!fs.freq) {
			LARGE_INTEGER f;
			QueryPerformanceFrequency(&f);
			fs.freq = f.QuadPart / 1000.0;
			fs.window = t0;
		} else
			fs.gaps.push_back((t0.QuadPart - fs.last.QuadPart) / fs.freq);
		fs.last = t0;
		if ((t0.QuadPart - fs.window.QuadPart) / fs.freq >= 5000) {
			frame_report(fs, field<int>(shell, kState));
			fs.window = t0;
		}
	}
	run_exec(shell);
	static bool registered;
	if (!registered) {
		registered = true;
		register_command();
	}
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
	if (timing) {
		LARGE_INTEGER t1;
		QueryPerformanceCounter(&t1);
		fs.inside.push_back((t1.QuadPart - t0.QuadPart) / fs.freq);
	}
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
	kp_log("crash: access violation at %s (%08lx), address %08lx, ecx %08lx edx %08lx esi %08lx edi %08lx ebx %08lx ebp %08lx",
	       buf, c->Eip, static_cast<unsigned long>(e->ExceptionRecord->ExceptionInformation[1]), c->Ecx, c->Edx, c->Esi,
	       c->Edi, c->Ebx, c->Ebp);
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
	if (g_base)
		return;
	if (!GetEnvironmentVariableA("KPCBOT_HOST", g_worlds, sizeof g_worlds))
		g_worlds[0] = 0;
	strncpy_s(g_world, g_worlds, strcspn(g_worlds, ";"));
	char hex[65];
	if (!kp_sha256_module(cshell, hex) || strcmp(hex, kCshellBuild)) {
		kp_log("host: cshell.dll build unknown");
		return;
	}
	g_base = reinterpret_cast<uintptr_t>(cshell);
	if (g_world[0])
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
	kp_log("host: cshell.dll at %p, Update hooked%s%s", (void *)cshell, g_world[0] ? "; will host " : "", g_world);
}
