#include "dll/kpcbot.h"

#include <bcrypt.h>
#include <string.h>

// Documentation/engine/binary.md records each build; shell offsets in shell.cpp hold for these.
static const char *const g_object_builds[] = {
	"3a03f8796c482b1a7ad72755df33ee8f1f8056bb10957f6f700e64bd006b3e5b", // 1.13 (kpc-3a03f879)
};

bool kp_sha256_module(HMODULE module, char hex[65])
{
	wchar_t path[MAX_PATH];
	hex[0] = 0;
	if (!GetModuleFileNameW(module, path, MAX_PATH))
		return false;
	HANDLE f = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr,
	                       OPEN_EXISTING, 0, nullptr);
	if (f == INVALID_HANDLE_VALUE)
		return false;
	BCRYPT_ALG_HANDLE alg = nullptr;
	BCRYPT_HASH_HANDLE h = nullptr;
	static unsigned char buf[1 << 16];
	unsigned char d[32];
	DWORD got;
	bool ok = false;
	if (BCryptOpenAlgorithmProvider(&alg, BCRYPT_SHA256_ALGORITHM, nullptr, 0) == 0 &&
	    BCryptCreateHash(alg, &h, nullptr, 0, nullptr, 0, 0) == 0) {
		while (ReadFile(f, buf, sizeof buf, &got, nullptr) && got)
			BCryptHashData(h, buf, got, 0);
		ok = BCryptFinishHash(h, d, 32, 0) == 0;
	}
	if (h)
		BCryptDestroyHash(h);
	if (alg)
		BCryptCloseAlgorithmProvider(alg, 0);
	CloseHandle(f);
	for (int i = 0; ok && i < 32; i++)
		wsprintfA(hex + 2 * i, "%02x", d[i]);
	return ok;
}

int kp_object_build(HMODULE module)
{
	char hex[65];
	if (!kp_sha256_module(module, hex))
		return -1;
	for (int i = 0; i < (int)(sizeof g_object_builds / sizeof *g_object_builds); i++)
		if (!strcmp(hex, g_object_builds[i]))
			return i;
	kp_log("object module %p: unknown build sha256 %s; kpcbot stays inert", (void *)module, hex);
	return -1;
}
