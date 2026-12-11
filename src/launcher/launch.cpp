// kpcbot-launch.exe [--dedicated | --client] [--game DIR] [game arguments...]
//
// The game folder: --game, else KPCBOT_GAME, else this program's folder if it holds psycho.exe, else
// the game's uninstall entry in the registry. Starting psycho.exe, the arguments go to the DLL as KPCBOT_ARGS, so
// +bots N / +bot_skill N reach client.exe when psycho.exe builds its command line.
//
// Default: starts psycho.exe (the game's launcher) with kpcbot.dll; the DLL follows it into
// client.exe, so the game keeps the command line psycho.exe builds. --dedicated starts
// Dedicated.exe in this console; --client starts client.exe directly with the given arguments.
#include <windows.h>

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string>

#include "common/inject.h"

static HANDLE g_child;

[[noreturn]] static void fail(const wchar_t *fmt, ...)
{
	wchar_t msg[1024];
	va_list ap;
	va_start(ap, fmt);
	_vsnwprintf_s(msg, _countof(msg), _TRUNCATE, fmt, ap);
	va_end(ap);
	fwprintf(stderr, L"[kpcbot-launch] %ls\n", msg);
	fflush(stderr);
	if (g_child)
		TerminateProcess(g_child, 1);
	exit(1);
}

static bool file_exists(const std::wstring &p)
{
	DWORD a = GetFileAttributesW(p.c_str());
	return a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY);
}

static std::wstring dir_of(const std::wstring &p)
{
	size_t s = p.find_last_of(L"\\/");
	return s == std::wstring::npos ? L"." : p.substr(0, s);
}

static std::wstring quote(const std::wstring &a)
{
	if (!a.empty() && a.find_first_of(L" \t\"") == std::wstring::npos)
		return a;
	std::wstring q = L"\"";
	for (wchar_t c : a) {
		if (c == L'"')
			q += L'\\';
		q += c;
	}
	return q + L"\"";
}

// The folder of the game's uninstaller, from its uninstall entry ("Kiss - Psycho Circus").
static std::wstring registry_game()
{
	const wchar_t *keys[] = {L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\Kiss - Psycho Circus",
	                         L"SOFTWARE\\WOW6432Node\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\Kiss - Psycho Circus"};
	for (const wchar_t *k : keys)
		for (const wchar_t *value : {L"InstallLocation", L"UninstallString"}) {
			wchar_t buf[MAX_PATH] = L"";
			DWORD n = sizeof buf;
			if (RegGetValueW(HKEY_LOCAL_MACHINE, k, value, RRF_RT_REG_SZ, nullptr, buf, &n) ||
			    !buf[0])
				continue;
			std::wstring p = buf;
			if (!p.empty() && p[0] == L'"')
				p = p.substr(1, p.find(L'"', 1) - 1);
			if (!wcscmp(value, L"UninstallString"))
				p = dir_of(p);
			if (file_exists(p + L"\\psycho.exe"))
				return p;
		}
	return {};
}

int wmain(int argc, wchar_t **argv)
{
	wchar_t self[MAX_PATH];
	if (!GetModuleFileNameW(nullptr, self, MAX_PATH))
		fail(L"GetModuleFileName failed");
	std::wstring dll = dir_of(self) + L"\\kpcbot.dll";

	enum { PSYCHO, DEDICATED, CLIENT } mode = PSYCHO;
	std::wstring game, args;
	wchar_t env[MAX_PATH];
	if (GetEnvironmentVariableW(L"KPCBOT_GAME", env, MAX_PATH) - 1 < MAX_PATH - 1)
		game = env;
	if (GetEnvironmentVariableW(L"KPCBOT_DLL", env, MAX_PATH) - 1 < MAX_PATH - 1)
		dll = env;
	for (int i = 1; i < argc; i++) {
		std::wstring a = argv[i];
		if (a == L"--dedicated")
			mode = DEDICATED;
		else if (a == L"--client")
			mode = CLIENT;
		else if (a == L"--game" && i + 1 < argc)
			game = argv[++i];
		else
			args += L" " + quote(a);
	}
	if (game.empty() && file_exists(dir_of(self) + L"\\psycho.exe"))
		game = dir_of(self);
	if (game.empty())
		game = registry_game();
	if (game.empty())
		fail(L"game folder not found; pass --game DIR or set KPCBOT_GAME");
	if (mode == PSYCHO)
		SetEnvironmentVariableW(L"KPCBOT_ARGS", args.c_str());
	const wchar_t *exe_name = mode == DEDICATED ? L"Dedicated.exe" : mode == CLIENT ? L"client.exe" : L"psycho.exe";
	std::wstring exe = game + L"\\" + exe_name;
	if (!file_exists(exe))
		fail(L"%ls not found; pass --game DIR or set KPCBOT_GAME", exe.c_str());
	if (!file_exists(dll))
		fail(L"kpcbot.dll not found (%ls)", dll.c_str());

	// The DLL reads this to know where it was loaded from when it follows psycho.exe into client.exe.
	SetEnvironmentVariableW(L"KPCBOT_DLL", dll.c_str());

	std::wstring cmd = quote(exe) + args;
	STARTUPINFOW si = {sizeof si};
	PROCESS_INFORMATION pi = {};
	if (!CreateProcessW(exe.c_str(), cmd.data(), nullptr, nullptr, FALSE, CREATE_SUSPENDED, nullptr, game.c_str(),
	                    &si, &pi))
		fail(L"CreateProcess %ls failed (%lu)", exe.c_str(), GetLastError());
	g_child = pi.hProcess;
	wprintf(L"[kpcbot-launch] started %ls (pid %lu, suspended)\n", exe_name, pi.dwProcessId);

	const char *what = "";
	DWORD err = kp_inject(pi.hProcess, dll.c_str(), &what);
	if (err)
		fail(L"injection failed at %hs (%lu); see %%LOCALAPPDATA%%\\kpcbot\\kpcbot.log", what, err);
	wprintf(L"[kpcbot-launch] injected; resuming\n");
	fflush(stdout);
	ResumeThread(pi.hThread);
	CloseHandle(pi.hThread);
	WaitForSingleObject(pi.hProcess, INFINITE);
	DWORD code = 0;
	GetExitCodeProcess(pi.hProcess, &code);
	wprintf(L"[kpcbot-launch] %ls exited (%lu)\n", exe_name, code);
	CloseHandle(pi.hProcess);
	return 0;
}
