// kpcbot.dll: injected suspended into psycho.exe, client.exe or Dedicated.exe (loader contract).
#include "dll/kpcbot.h"
#include "dll/nav.h"

#include <string.h>
#include <wchar.h>

#include "common/inject.h"

namespace
{
using GetProcAddressFn = FARPROC(WINAPI *)(HMODULE, LPCSTR);
using LoadLibraryAFn = HMODULE(WINAPI *)(LPCSTR);
using CreateProcessAFn = BOOL(WINAPI *)(LPCSTR, LPSTR, LPSECURITY_ATTRIBUTES, LPSECURITY_ATTRIBUTES, BOOL, DWORD,
                                        LPVOID, LPCSTR, LPSTARTUPINFOA, LPPROCESS_INFORMATION);

wchar_t g_dll_path[MAX_PATH];
HMODULE g_server_dll;

// Both the exe (client.exe hosts with its built-in server) and server.dll (Dedicated.exe)
// find object.lto's entry points by name through their own import of GetProcAddress.
FARPROC WINAPI kp_get_proc_address(HMODULE module, LPCSTR name)
{
	FARPROC f = GetProcAddress(module, name);
	if (reinterpret_cast<uintptr_t>(name) > 0xffff && !strcmp(name, "GetClientShellFunctions") && f)
		kp_host_attach(module);
	if (reinterpret_cast<uintptr_t>(name) > 0xffff)
		return kp_wrap_export(module, name, f);
	return f;
}

void hook_lookups(HMODULE module, const char *what)
{
	void *prev = kp_hook_import(module, "KERNEL32.dll", "GetProcAddress", reinterpret_cast<void *>(kp_get_proc_address));
	kp_log("%s: GetProcAddress import %s", what, prev ? "hooked" : "NOT FOUND");
}

HMODULE WINAPI kp_load_library_a(LPCSTR name)
{
	HMODULE m = LoadLibraryA(name);
	if (m && !g_server_dll && name && GetModuleHandleW(L"server.dll") == m && !GetEnvironmentVariableW(L"KPCBOT_NOSHELL", nullptr, 0)) {
		g_server_dll = m;
		char hex[65];
		kp_sha256_module(m, hex);
		kp_log("server.dll loaded at %p, sha256 %s", (void *)m, hex);
		hook_lookups(m, "server.dll");
		kp_net_attach(m, "server.dll");
		kp_bots_attach(m);
	}
	return m;
}

// Dedicated.exe prints through the CRT, which ends in WriteFile on stdout: mirror it into our log.
BOOL WINAPI kp_write_file(HANDLE h, LPCVOID buf, DWORD n, LPDWORD written, LPOVERLAPPED ov)
{
	static char line[512];
	static size_t len;
	if (h == GetStdHandle(STD_OUTPUT_HANDLE) || h == GetStdHandle(STD_ERROR_HANDLE)) {
		auto p = static_cast<const char *>(buf);
		for (DWORD i = 0; i < n; i++) {
			if (p[i] == '\n' || len == sizeof line - 1) {
				line[len] = 0;
				if (len) {
					kp_log("console: %s", line);
				}
				len = 0;
			} else if (p[i] != '\r') {
				line[len++] = p[i];
			}
		}
	}
	return WriteFile(h, buf, n, written, ov);
}

// psycho.exe: start client.exe suspended, inject ourselves, then resume as the caller asked.
BOOL WINAPI kp_create_process_a(LPCSTR app, LPSTR cmd, LPSECURITY_ATTRIBUTES pa, LPSECURITY_ATTRIBUTES ta,
                                BOOL inherit, DWORD flags, LPVOID env, LPCSTR dir, LPSTARTUPINFOA si,
                                LPPROCESS_INFORMATION pi)
{
	const char *image = app ? app : cmd ? cmd : "";
	bool client = strstr(image, "client.exe") || strstr(image, "CLIENT.EXE") || strstr(image, "Client.exe");
	kp_log("psycho.exe CreateProcessA app=%s cmd=%s dir=%s", app ? app : "(null)", cmd ? cmd : "(null)",
	       dir ? dir : "(null)");
	if (!client)
		return CreateProcessA(app, cmd, pa, ta, inherit, flags, env, dir, si, pi);
	if (!CreateProcessA(app, cmd, pa, ta, inherit, flags | CREATE_SUSPENDED, env, dir, si, pi))
		return FALSE;
	const char *what = "";
	DWORD err = kp_inject(pi->hProcess, g_dll_path, &what);
	kp_log("client.exe pid %lu: injection %s (%s, %lu)", pi->dwProcessId, err ? "FAILED" : "done", what, err);
	if (!(flags & CREATE_SUSPENDED))
		ResumeThread(pi->hThread);
	return TRUE;
}

void attach(HMODULE self)
{
	kp_log_open();
	GetModuleFileNameW(self, g_dll_path, MAX_PATH);
	wchar_t exe[MAX_PATH];
	GetModuleFileNameW(nullptr, exe, MAX_PATH);
	const wchar_t *base = wcsrchr(exe, L'\\');
	base = base ? base + 1 : exe;
	kp_log("attached to %ls (kpcbot %s %s)", exe, __DATE__, __TIME__);
	HMODULE host = GetModuleHandleW(nullptr);
	if (!_wcsicmp(base, L"psycho.exe")) {
		void *prev = kp_hook_import(host, "KERNEL32.dll", "CreateProcessA", reinterpret_cast<void *>(kp_create_process_a));
		kp_log("psycho.exe: CreateProcessA import %s", prev ? "hooked" : "NOT FOUND");
	} else if (!_wcsicmp(base, L"client.exe")) {
		hook_lookups(host, "client.exe");
		kp_net_attach(host, "client.exe");
		kp_bots_attach(host); // client.exe hosts with its own copy of the server code
	} else if (!_wcsicmp(base, L"Dedicated.exe")) {
		void *prev = kp_hook_import(host, "KERNEL32.dll", "LoadLibraryA", reinterpret_cast<void *>(kp_load_library_a));
		kp_log("Dedicated.exe: LoadLibraryA import %s", prev ? "hooked" : "NOT FOUND");
		prev = kp_hook_import(host, "KERNEL32.dll", "WriteFile", reinterpret_cast<void *>(kp_write_file));
		kp_log("Dedicated.exe: WriteFile import %s (console mirror)", prev ? "hooked" : "NOT FOUND");
		kp_dedicated_attach(host);
	} else {
		kp_log("unknown host; staying inert");
	}
}
} // namespace

BOOL WINAPI DllMain(HINSTANCE self, DWORD reason, LPVOID)
{
	if (reason == DLL_PROCESS_ATTACH) {
		DisableThreadLibraryCalls(self);
		attach(self);
	}
	return TRUE;
}
