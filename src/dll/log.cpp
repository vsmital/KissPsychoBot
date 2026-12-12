#include "dll/kpcbot.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

static HANDLE g_file = INVALID_HANDLE_VALUE;
static CRITICAL_SECTION g_lock;
static char g_tag[32];

void kp_log_open()
{
	wchar_t path[MAX_PATH], exe[MAX_PATH];
	InitializeCriticalSection(&g_lock);
	if (GetModuleFileNameW(nullptr, exe, MAX_PATH)) {
		const wchar_t *base = wcsrchr(exe, L'\\');
		_snprintf_s(g_tag, sizeof g_tag, _TRUNCATE, "%ls", base ? base + 1 : exe);
	}
	DWORD n = GetEnvironmentVariableW(L"LOCALAPPDATA", path, MAX_PATH);
	if (!n || n > MAX_PATH - 32)
		return;
	wcscat_s(path, L"\\kpcbot");
	CreateDirectoryW(path, nullptr);
	wcscat_s(path, L"\\kpcbot.log");
	// Appended: psycho.exe and the client.exe it starts both write here.
	g_file = CreateFileW(path, FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_ALWAYS,
	                     FILE_ATTRIBUTE_NORMAL, nullptr);
}

void kp_log(const char *fmt, ...)
{
	char buf[1024];
	SYSTEMTIME t;
	GetLocalTime(&t);
	int n = _snprintf_s(buf, sizeof buf, _TRUNCATE, "%02d:%02d:%02d.%03d %s[%lu:%lu] ", t.wHour, t.wMinute,
	                    t.wSecond, t.wMilliseconds, g_tag, GetCurrentProcessId(), GetCurrentThreadId());
	va_list ap;
	va_start(ap, fmt);
	int m = _vsnprintf_s(buf + n, sizeof buf - n - 2, _TRUNCATE, fmt, ap);
	va_end(ap);
	n = m < 0 ? (int)strlen(buf) : n + m;
	buf[n++] = '\r';
	buf[n++] = '\n';
	OutputDebugStringA(buf);
	if (g_file == INVALID_HANDLE_VALUE)
		return;
	DWORD w;
	EnterCriticalSection(&g_lock);
	WriteFile(g_file, buf, n, &w, nullptr);
	LeaveCriticalSection(&g_lock);
}

void kp_log_hex(const char *what, const void *p, size_t len)
{
	const unsigned char *b = static_cast<const unsigned char *>(p);
	for (size_t off = 0; off < len; off += 16) {
		char hex[16 * 3 + 1] = {}, txt[17] = {};
		size_t n = len - off < 16 ? len - off : 16;
		for (size_t i = 0; i < n; ++i) {
			snprintf(hex + i * 3, 4, "%02x ", b[off + i]);
			txt[i] = b[off + i] >= 0x20 && b[off + i] < 0x7f ? static_cast<char>(b[off + i]) : '.';
		}
		kp_log("%s +%03zx: %-48s %s", what, off, hex, txt);
	}
}

namespace
{
const char *const kProfNames[kProfCount] = {"game Update", "kpcbot total", "sense", "fight", "roam", "plan (A*)",
                                            "physics", "position msg", "update msg"};
double g_prof_sum[kProfCount], g_prof_max[kProfCount], g_prof_tick[kProfCount], g_prof_tick_max[kProfCount];
unsigned g_prof_calls[kProfCount], g_prof_ticks;
DWORD g_prof_start;
}

bool kp_prof_on()
{
	static bool on = GetEnvironmentVariableA("KPCBOT_PROFILE", nullptr, 0) != 0;
	return on;
}

void kp_prof_add(int s, double ms)
{
	g_prof_sum[s] += ms;
	g_prof_tick[s] += ms;
	++g_prof_calls[s];
	if (ms > g_prof_max[s])
		g_prof_max[s] = ms;
}

void kp_prof_tick()
{
	if (!kp_prof_on())
		return;
	++g_prof_ticks;
	for (int s = 0; s < kProfCount; s++) {
		if (g_prof_tick[s] > g_prof_tick_max[s])
			g_prof_tick_max[s] = g_prof_tick[s];
		g_prof_tick[s] = 0;
	}
	DWORD now = GetTickCount();
	if (!g_prof_start)
		g_prof_start = now;
	if (now - g_prof_start < 5000)
		return;
	double secs = (now - g_prof_start) / 1000.0;
	kp_log("profile: %u ticks in %.1f s", g_prof_ticks, secs);
	for (int s = 0; s < kProfCount; s++)
		if (g_prof_calls[s])
			kp_log("profile: %-14s %7.1f ms/s, %6u calls, worst call %6.2f ms, worst tick %6.2f ms", kProfNames[s],
			       g_prof_sum[s] / secs, g_prof_calls[s], g_prof_max[s], g_prof_tick_max[s]);
	for (int s = 0; s < kProfCount; s++)
		g_prof_sum[s] = g_prof_max[s] = g_prof_tick_max[s] = 0, g_prof_calls[s] = 0;
	g_prof_ticks = 0;
	g_prof_start = now;
}
