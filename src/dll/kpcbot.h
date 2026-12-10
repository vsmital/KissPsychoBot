#pragma once
#include <windows.h>

#include <stdint.h>

// log.cpp: %LOCALAPPDATA%\kpcbot\kpcbot.log, shared by every process of a session (appended).
void kp_log_open();
void kp_log(const char *fmt, ...);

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

// dedicated.cpp: Dedicated.exe console command and test hook.
void kp_dedicated_attach(HMODULE exe);
