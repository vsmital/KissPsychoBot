// Dedicated.exe console (Documentation/engine/dedicated.md): our `bot` command and the
// KPCBOT_EXEC test hook, both run on the main loop thread.
#include "dll/kpcbot.h"

#include <mmsystem.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

namespace
{
// Dedicated.exe 1.13 (sha256 19d7766c...), image base 0x400000; RVAs.
constexpr const char *kBuild = "19d7766c949b2278ec1e99c9e559312d35fd26456bb2539d9e525abad8a829a8";
constexpr uint32_t kCommandList = 0x13f00;  // linked list of console commands
constexpr uint32_t kAddCommand = 0x1690;    // thiscall int(list, const char *name, handler)
constexpr uint32_t kExecLine = 0x1b60;      // cdecl void(const char *line)
constexpr uint32_t kConsole = 0x16944;      // console object for kPrint
constexpr uint32_t kPrint = 0x2c50;         // cdecl void(console *, const char *fmt, ...)
constexpr uint32_t kDebugLevelCmd = 0x10d3c; // "debuglevel 0", run by the host function before hosting

struct Args
{
	int argc;
	const char *argv[32];
};
using Handler = void(__cdecl *)(Args *args, int, int);
// thiscall through fastcall: ecx = this, edx unused, the rest on the stack, callee pops.
using AddCommandFn = int(__fastcall *)(void *list, void *edx, const char *name, Handler handler);
using ExecLineFn = void(__cdecl *)(const char *line);
using PrintFn = void(__cdecl *)(void *console, const char *fmt, ...);
using TimeGetTimeFn = DWORD(WINAPI *)();

uint8_t *g_base;
bool g_ready;

template <class T> T at(uint32_t rva)
{
	return reinterpret_cast<T>(g_base + rva);
}

void print(const char *fmt, ...)
{
	char buf[512];
	va_list ap;
	va_start(ap, fmt);
	_vsnprintf_s(buf, sizeof buf, _TRUNCATE, fmt, ap);
	va_end(ap);
	at<PrintFn>(kPrint)(at<void *>(kConsole), "%s", buf);
	kp_log("bot> %s", buf);
}

void __cdecl cmd_bot(Args *args, int, int)
{
	const char *sub = args->argc > 1 ? args->argv[1] : "status";
	if (!_stricmp(sub, "status")) {
		char status[256];
		kp_shell_status(status, sizeof status);
		print("kpcbot: %s", status);
	} else if (!_stricmp(sub, "add")) {
		char msg[256];
		unsigned skill = args->argc > 3 ? strtoul(args->argv[3], nullptr, 10) : 0;
		kp_bot_add(args->argc > 2 ? args->argv[2] : "Bot", skill <= 5 ? skill : 5, msg, sizeof msg);
		print("kpcbot: %s", msg);
	} else if (!_stricmp(sub, "kick")) {
		print("kpcbot: %d bots removed", kp_bot_kick_all());
	} else if (!_stricmp(sub, "list")) {
		char list[512];
		kp_bots_status(list, sizeof list);
		print("kpcbot: bots: %s", list[0] ? list : "none");
	} else {
		print("kpcbot: unknown subcommand '%s' (try: bot status|add <name> [skill 1-5]|list|kick)", sub);
	}
}

// KPCBOT_EXEC (test hook): ';'-separated console lines, run KPCBOT_EXEC_DELAY ms (default 2000) after
// "Ready."; a line "wait <ms>" pauses before the next one.
char g_exec[1024];
char *g_exec_next;
DWORD g_exec_at;

void run_exec_hook(DWORD now)
{
	while (g_exec_next && *g_exec_next && now >= g_exec_at) {
		char *line = g_exec_next;
		char *end = strchr(line, ';');
		g_exec_next = end ? end + 1 : nullptr;
		if (end)
			*end = 0;
		kp_log("KPCBOT_EXEC: %s", line);
		if (!_strnicmp(line, "wait ", 5))
			g_exec_at = now + strtoul(line + 5, nullptr, 10);
		else
			at<ExecLineFn>(kExecLine)(line);
	}
}

// Runs every main-loop iteration; the first call comes after "Ready.".
DWORD WINAPI kp_time_get_time()
{
	DWORD now = timeGetTime();
	if (!g_ready) {
		g_ready = true;
		int ok = at<AddCommandFn>(kAddCommand)(at<void *>(kCommandList), nullptr, "bot", cmd_bot);
		kp_log("dedicated console: 'bot' command %s", ok ? "registered" : "NOT registered");
		DWORD n = GetEnvironmentVariableA("KPCBOT_EXEC", g_exec, sizeof g_exec);
		if (n && n < sizeof g_exec) {
			char delay[16];
			g_exec_next = g_exec;
			g_exec_at = now + (GetEnvironmentVariableA("KPCBOT_EXEC_DELAY", delay, sizeof delay)
			                       ? strtoul(delay, nullptr, 10) : 2000);
		}
	}
	run_exec_hook(now);
	return now;
}
} // namespace

void kp_dedicated_attach(HMODULE exe)
{
	char hex[65];
	if (!kp_sha256_module(exe, hex) || strcmp(hex, kBuild)) {
		kp_log("Dedicated.exe build %s unknown: no console command", hex);
		return;
	}
	g_base = reinterpret_cast<uint8_t *>(exe);
	// Test hook: KPCBOT_DEBUGLEVEL=N makes the host function set engine debug level N instead of 0.
	char level[4];
	if (GetEnvironmentVariableA("KPCBOT_DEBUGLEVEL", level, sizeof level) == 1) {
		char *cmd = at<char *>(kDebugLevelCmd);
		DWORD old;
		if (!strcmp(cmd, "debuglevel 0") && VirtualProtect(cmd + 11, 1, PAGE_READWRITE, &old)) {
			cmd[11] = level[0];
			VirtualProtect(cmd + 11, 1, old, &old);
			kp_log("KPCBOT_DEBUGLEVEL: host sets '%s'", cmd);
		}
	}
	void *prev = kp_hook_import(exe, "WINMM.dll", "timeGetTime", reinterpret_cast<void *>(kp_time_get_time));
	kp_log("Dedicated.exe: timeGetTime import %s (main loop hook)", prev ? "hooked" : "NOT FOUND");
}
