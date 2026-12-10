// Winsock calls of the engine (WSOCK32, imported by ordinal):
// - compat: an empty BindIP makes the engine bind to 255.255.255.255 (inet_addr("") is INADDR_NONE on
//   current Windows), so hosting fails with LT_CANTBINDTOPORT; we bind to INADDR_ANY instead, as old Winsock did.
// - test hook: KPCBOT_NETTRACE=1 logs socket, bind, ioctlsocket and WSAStartup.
#include "dll/kpcbot.h"

#include <winsock.h>

namespace
{
using StartupFn = int(WINAPI *)(WORD, LPWSADATA);
using SocketFn = SOCKET(WINAPI *)(int, int, int);
using BindFn = int(WINAPI *)(SOCKET, const sockaddr *, int);
using IoctlFn = int(WINAPI *)(SOCKET, long, u_long *);
using LastErrorFn = int(WINAPI *)();

StartupFn g_startup;
SocketFn g_socket;
BindFn g_bind;
IoctlFn g_ioctl;
LastErrorFn g_last_error;

int err()
{
	return g_last_error ? g_last_error() : -1;
}

int WINAPI kp_startup(WORD v, LPWSADATA d)
{
	int r = g_startup(v, d);
	kp_log("net: WSAStartup(0x%x) -> %d", v, r);
	return r;
}

SOCKET WINAPI kp_socket(int af, int type, int proto)
{
	SOCKET s = g_socket(af, type, proto);
	kp_log("net: socket(%d, %d, %d) -> %d (error %d)", af, type, proto, (int)s, s == INVALID_SOCKET ? err() : 0);
	return s;
}

bool g_trace;

int WINAPI kp_bind(SOCKET s, const sockaddr *a, int n)
{
	sockaddr_in fixed;
	if (a && n >= (int)sizeof fixed && a->sa_family == AF_INET &&
	    reinterpret_cast<const sockaddr_in *>(a)->sin_addr.S_un.S_addr == INADDR_NONE) {
		fixed = *reinterpret_cast<const sockaddr_in *>(a);
		fixed.sin_addr.S_un.S_addr = INADDR_ANY;
		a = reinterpret_cast<const sockaddr *>(&fixed);
		kp_log("net: bind to 255.255.255.255 (empty BindIP) changed to 0.0.0.0");
	}
	int r = g_bind(s, a, n);
	if (!g_trace && !r)
		return r;
	auto in = reinterpret_cast<const sockaddr_in *>(a);
	kp_log("net: bind(%d, %u.%u.%u.%u:%u) -> %d (error %d)", (int)s, in->sin_addr.S_un.S_un_b.s_b1,
	       in->sin_addr.S_un.S_un_b.s_b2, in->sin_addr.S_un.S_un_b.s_b3, in->sin_addr.S_un.S_un_b.s_b4,
	       (unsigned)(((in->sin_port & 0xff) << 8) | (in->sin_port >> 8)), r, r ? err() : 0);
	return r;
}

int WINAPI kp_ioctl(SOCKET s, long cmd, u_long *arg)
{
	int r = g_ioctl(s, cmd, arg);
	kp_log("net: ioctlsocket(%d, 0x%lx) -> %d (error %d)", (int)s, cmd, r, r ? err() : 0);
	return r;
}

template <class T> void hook(HMODULE m, uint16_t ordinal, T replacement, T *original, const char *name)
{
	*original = reinterpret_cast<T>(kp_hook_import_ex(m, "WSOCK32.dll", nullptr, ordinal, reinterpret_cast<void *>(replacement)));
	kp_log("net: %s (ordinal %u) %s", name, ordinal, *original ? "traced" : "NOT FOUND");
}
} // namespace

void kp_net_attach(HMODULE module, const char *what)
{
	g_trace = GetEnvironmentVariableW(L"KPCBOT_NETTRACE", nullptr, 0) != 0;
	g_last_error = reinterpret_cast<LastErrorFn>(GetProcAddress(LoadLibraryA("wsock32.dll"), "WSAGetLastError"));
	kp_log("net: %s bind fix%s", what, g_trace ? ", tracing" : "");
	hook(module, 2, kp_bind, &g_bind, "bind");
	if (!g_trace)
		return;
	hook(module, 115, kp_startup, &g_startup, "WSAStartup");
	hook(module, 23, kp_socket, &g_socket, "socket");
	hook(module, 12, kp_ioctl, &g_ioctl, "ioctlsocket");
}
