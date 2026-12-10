// A message reader (HMESSAGEREAD) of our own, so a bot's client messages go through the game's own
// OnMessage handlers. ServerDE's ReadFromMessage* call virtual reads on the reader (server.dll vtable
// 0x4273c +0x40..: float vt+0x10, byte vt+4, word vt+8, dword vt+0xc, vector vt+0x20, compressed
// vector vt+0x24, compressed position vt+0x28, rotation vt+0x2c, object vt+0x38); strings are read
// without a virtual call from the packet at reader+8 (server.dll 0x1da4f: +0x3a end, +0x3c position,
// +0x58 buffer, +0x5c size). Values are stored raw, in the order written; strings NUL-terminated.
#include "dll/kpcbot.h"

#include <stdarg.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>

namespace
{
struct Packet {
	uint8_t pad0[0x3a];
	uint16_t end;      // +0x3a
	uint16_t pos;      // +0x3c
	uint8_t pad1[0x58 - 0x3e];
	uint8_t *buf;      // +0x58
	uint32_t size;     // +0x5c
	uint8_t pad2[0x20];
};
static_assert(offsetof(Packet, end) == 0x3a && offsetof(Packet, pos) == 0x3c && offsetof(Packet, buf) == 0x58,
              "engine packet layout");

struct Reader {
	void **vtable;  // +0
	uint32_t pad;   // +4
	Packet *packet; // +8
	uint8_t pad2[0x40];
};

bool take(Reader *r, void *out, size_t n)
{
	Packet *p = r->packet;
	if (p->pos + n > p->end) {
		memset(out, 0, n);
		kp_log("message: read of %u bytes past the end", (unsigned)n);
		return false;
	}
	memcpy(out, p->buf + p->pos, n);
	p->pos = static_cast<uint16_t>(p->pos + n);
	return true;
}

// thiscall slots (ecx = reader, callee pops), written as fastcall with an unused edx.
void __fastcall rd_byte(Reader *r, void *, uint8_t *out) { take(r, out, 1); }
void __fastcall rd_word(Reader *r, void *, uint16_t *out) { take(r, out, 2); }
void __fastcall rd_dword(Reader *r, void *, uint32_t *out) { take(r, out, 4); }
void __fastcall rd_float(Reader *r, void *, float *out) { take(r, out, 4); }
void __fastcall rd_vector(Reader *r, void *, float *out) { take(r, out, 12); }
void __fastcall rd_rotation(Reader *r, void *, float *out) { take(r, out, 16); }
void __fastcall rd_object(Reader *r, void *, void **out) { take(r, out, 4); }
void __fastcall rd_unknown(Reader *, void *, void *out)
{
	kp_log("message: unmapped reader slot called (out %p)", out);
}

void *g_vtable[32];

void init_vtable()
{
	if (g_vtable[0])
		return;
	for (void *&s : g_vtable)
		s = reinterpret_cast<void *>(rd_unknown);
	g_vtable[1] = reinterpret_cast<void *>(rd_byte);
	g_vtable[2] = reinterpret_cast<void *>(rd_word);
	g_vtable[3] = reinterpret_cast<void *>(rd_dword);
	g_vtable[4] = reinterpret_cast<void *>(rd_float);
	g_vtable[8] = reinterpret_cast<void *>(rd_vector);
	g_vtable[9] = reinterpret_cast<void *>(rd_vector);   // compressed vector
	g_vtable[10] = reinterpret_cast<void *>(rd_vector);  // compressed position
	g_vtable[11] = reinterpret_cast<void *>(rd_rotation);
	g_vtable[14] = reinterpret_cast<void *>(rd_object);
}
} // namespace

void kp_msg_begin(KpMessage *m)
{
	m->len = 0;
}

void kp_msg_put(KpMessage *m, const void *p, size_t n)
{
	if (m->len + n > sizeof m->data) {
		kp_log("message: overflow");
		return;
	}
	memcpy(m->data + m->len, p, n);
	m->len += static_cast<uint32_t>(n);
}

void kp_msg_string(KpMessage *m, const char *s)
{
	kp_msg_put(m, s, strlen(s) + 1);
}

void kp_msg_deliver(void *client, uint8_t id, const KpMessage *m)
{
	init_vtable();
	Packet packet = {};
	uint8_t copy[sizeof m->data];
	memcpy(copy, m->data, m->len);
	packet.buf = copy;
	packet.size = m->len;
	packet.end = static_cast<uint16_t>(m->len);
	Reader reader = {};
	reader.vtable = g_vtable;
	reader.packet = &packet;
	kp_shell_message(client, id, &reader);
	if (packet.pos != packet.end)
		kp_log("message 0x%02x: %u of %u bytes read", id, packet.pos, packet.end);
}

namespace
{
void **g_engine_vtable;
void *g_trace_vtable[32];
char g_trace_line[512];
size_t g_trace_len;

void trace_add(const char *fmt, ...)
{
	va_list ap;
	va_start(ap, fmt);
	if (g_trace_len < sizeof g_trace_line)
		g_trace_len += _vsnprintf_s(g_trace_line + g_trace_len, sizeof g_trace_line - g_trace_len, _TRUNCATE, fmt, ap);
	va_end(ap);
}

template <int Slot> void __fastcall tr_out(void *r, void *edx, void *out)
{
	using Fn = void(__fastcall *)(void *, void *, void *);
	reinterpret_cast<Fn>(g_engine_vtable[Slot])(r, edx, out);
	switch (Slot) {
	case 1: trace_add(" b%u", *static_cast<uint8_t *>(out)); break;
	case 2: trace_add(" w%d", *static_cast<int16_t *>(out)); break;
	case 3: trace_add(" d%08x", *static_cast<uint32_t *>(out)); break;
	case 4: trace_add(" f%.3f", *static_cast<float *>(out)); break;
	case 8: case 9: case 10: {
		float *v = static_cast<float *>(out);
		trace_add(" v%d(%.1f %.1f %.1f)", Slot, v[0], v[1], v[2]);
		break;
	}
	case 11: {
		float *q = static_cast<float *>(out);
		trace_add(" r(%.3f %.3f %.3f %.3f)", q[0], q[1], q[2], q[3]);
		break;
	}
	case 14: trace_add(" o%p", *static_cast<void **>(out)); break;
	default: trace_add(" s%d", Slot); break;
	}
}
} // namespace

void kp_msg_trace(void *client, uint32_t id, void *reader, const std::function<void()> &call)
{
	Reader *r = static_cast<Reader *>(reader);
	if (!r || r->vtable == g_vtable || (id == 0x11 && !GetEnvironmentVariableW(L"KPCBOT_MSGTRACE_ALL", nullptr, 0))) {
		call();
		return;
	}
	if (!g_engine_vtable) {
		g_engine_vtable = r->vtable;
		for (int i = 0; i < 32; i++)
			g_trace_vtable[i] = g_engine_vtable[i];
		g_trace_vtable[1] = reinterpret_cast<void *>(tr_out<1>);
		g_trace_vtable[2] = reinterpret_cast<void *>(tr_out<2>);
		g_trace_vtable[3] = reinterpret_cast<void *>(tr_out<3>);
		g_trace_vtable[4] = reinterpret_cast<void *>(tr_out<4>);
		g_trace_vtable[8] = reinterpret_cast<void *>(tr_out<8>);
		g_trace_vtable[9] = reinterpret_cast<void *>(tr_out<9>);
		g_trace_vtable[10] = reinterpret_cast<void *>(tr_out<10>);
		g_trace_vtable[11] = reinterpret_cast<void *>(tr_out<11>);
		g_trace_vtable[14] = reinterpret_cast<void *>(tr_out<14>);
	}
	g_trace_len = 0;
	g_trace_line[0] = 0;
	void **saved = r->vtable;
	r->vtable = g_trace_vtable;
	call();
	r->vtable = saved;
	kp_log("msg client %p id 0x%02x:%s", client, id & 0xff, g_trace_line);
}
