/* SDL_net's TCP calls (compat/SDL_net.h) on vmdos's own TCP, for DOSBox's
 * serial modem and nullmodem (misc_util.cpp) on MS-DOS.
 *
 * vmdos runs TCP connections itself underneath DOS (src/tcp9p.cpp), on the
 * PC's network card beside DOS's packet driver, through INT 2Fh AX=564Eh:
 *   BL=0      is vmdos there, with a card
 *   BL=13-17  connect, close, send, receive, status
 *   BL=18     one UDP question (DNS)
 *   BL=19-21  listen on a port, accept, stop
 * The addresses, gateway and name servers are vmdos's TCP/IP settings,
 * mTCP's config file (MTCPCFG, C:\VMDOS\NET\VMTCP.CFG), as STARTNET's DHCP
 * left them; the same that SSH and WGET use. IPv4 only, as SDL_net.
 */
#include "dosbox.h"

#if C_MODEM && defined(__DJGPP__)

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <stddef.h>
#include <time.h>
#include <dpmi.h>
#include <go32.h>
#include <sys/farptr.h>
#include <sys/movedata.h>
#include "SDL_net.h"

struct _TCPsocket_dos {
	int ready;                 // SDLNet_SocketReady (first, as SDL_net's)
	bool listener;
	int h;                     // the kernel's connection
	Uint16 port;               // listener: its port (host order)
	IPaddress peer;
};
typedef struct _TCPsocket_dos Sock;

struct _SDLNet_SocketSet { int max, n; Sock** s; };

namespace {

char err[160];
void seterr(const char* fmt, const char* arg = "")
{
	snprintf(err, sizeof err, fmt, arg);
}

bool cfg_read, cfg_ok;
unsigned char my4[4], mask4[4], gw4[4], ns4[4][4];
bool have4, have_gw4;
int nns4;

struct __attribute__((packed)) KCfg {         // vmdos's Tcp9pCfg
	unsigned char family;
	unsigned short port;
	unsigned char server[16];
	unsigned char hop_mac[6];
	unsigned char my4[4];
	unsigned char my6[16], my6ll[16];
	unsigned short local_port;
	unsigned char hop4[4];
	unsigned char hop6[16];
};

void kernel(__dpmi_regs* r, int fn)
{
	r->x.ax = 0x564e;
	r->h.bl = fn;
	__dpmi_int(0x2f, r);
}

void close_all()
{
	__dpmi_regs r;
	memset(&r, 0, sizeof r);
	r.x.dx = 0xffff;
	kernel(&r, 14);                          // connections, and the ports listened on
	memset(&r, 0, sizeof r);
	r.x.cx = 0xffff;
	kernel(&r, 21);
}

bool pton4(const char* s, unsigned char* a)
{
	for (int i = 0; i < 4; i++) {
		if (!isdigit((unsigned char)*s)) return false;
		unsigned v = 0;
		while (isdigit((unsigned char)*s)) { v = v * 10 + (*s++ - '0'); if (v > 255) return false; }
		a[i] = (unsigned char)v;
		if (i < 3 && *s++ != '.') return false;
	}
	return *s == 0;
}

void word(char* dst, size_t len, const char* src)
{
	size_t i = 0;
	while (*src == ' ' || *src == '\t') src++;
	while (src[i] && !isspace((unsigned char)src[i]) && i + 1 < len) { dst[i] = src[i]; i++; }
	dst[i] = 0;
}

bool config()
{
	if (cfg_read) return cfg_ok;
	cfg_read = true;
	__dpmi_regs r;
	memset(&r, 0, sizeof r);
	r.x.es = __tb >> 4; r.x.di = __tb & 15;
	kernel(&r, 0);
	if (r.x.bx != 0x564d) { seterr("this needs vmdos (its own TCP)"); return false; }
	if (r.x.ax != 1) { seterr("no network card that vmdos drives"); return false; }
	const char* path = getenv("MTCPCFG");
	if (!path) path = "C:\\VMDOS\\NET\\VMTCP.CFG";
	FILE* f = fopen(path, "r");
	if (!f) { seterr("can't read the TCP/IP settings (%s): run STARTNET first", path); return false; }
	char line[256], key[32], val[128];
	while (fgets(line, sizeof line, f)) {
		word(key, sizeof key, line);
		const char* v = line;
		while (*v == ' ' || *v == '\t') v++;
		word(val, sizeof val, v + strlen(key));
		if (!strcasecmp(key, "IPADDR")) have4 = pton4(val, my4) && (my4[0] | my4[1] | my4[2] | my4[3]);
		else if (!strcasecmp(key, "NETMASK")) pton4(val, mask4);
		else if (!strcasecmp(key, "GATEWAY")) have_gw4 = pton4(val, gw4);
		else if (!strcasecmp(key, "NAMESERVER") && nns4 < 4) nns4 += pton4(val, ns4[nns4]);
	}
	fclose(f);
	if (!have4) { seterr("no IPv4 address in %s: run STARTNET (DHCP) or VMTCP IPADDR", path); return false; }
	close_all();                             // what a program before us left
	atexit(close_all);                       // ours, however DOSBox ends
	cfg_ok = true;
	return true;
}

bool route(const unsigned char* d, Uint16 port, KCfg* c)
{
	memset(c, 0, sizeof *c);
	c->family = 4;
	c->port = port;
	memcpy(c->server, d, 4);
	memcpy(c->my4, my4, 4);
	bool local = true;
	for (int i = 0; i < 4; i++) if ((d[i] ^ my4[i]) & mask4[i]) local = false;
	if (local) memcpy(c->hop4, d, 4);
	else if (have_gw4) memcpy(c->hop4, gw4, 4);
	else { seterr("no gateway to reach that address"); return false; }
	return true;
}

unsigned long now_ticks() { return _farpeekl(_dos_ds, 0x46c); }

// AX state (0 connecting, 1 open, 2 closed by the other side, 3 reset/refused, 4 none), CX bytes waiting
int k_status(int h, unsigned* waiting)
{
	__dpmi_regs r;
	memset(&r, 0, sizeof r);
	r.x.dx = h;
	kernel(&r, 17);
	if (waiting) *waiting = r.x.cx;
	return r.x.ax == 0xffff ? 4 : r.x.ax;
}

// A name's IPv4 address from the name servers (A record)
bool dns_a(const char* name, unsigned char* out)
{
	struct __attribute__((packed)) {
		KCfg c;
		unsigned short len, timeout_ms;
		unsigned char data[1400];
	} u;
	unsigned char q[300], *p = q, ans[1400];
	if (strlen(name) > 253) return false;
	static unsigned short id;
	id = (unsigned short)(id * 31 + now_ticks() + 1);
	memset(q, 0, 12);
	q[0] = id >> 8; q[1] = id & 0xff; q[2] = 1; q[5] = 1;
	p = q + 12;
	for (const char* l = name; *l; ) {
		const char* dot = strchr(l, '.');
		int ll = dot ? (int)(dot - l) : (int)strlen(l);
		if (ll == 0 || ll > 63) return false;
		*p++ = (unsigned char)ll; memcpy(p, l, ll); p += ll; l += ll;
		if (*l == '.') l++;
	}
	*p++ = 0; *p++ = 0; *p++ = 1; *p++ = 0; *p++ = 1;
	for (int srv = 0; srv < nns4; srv++) {
		if (!route(ns4[srv], 53, &u.c)) continue;
		u.len = (unsigned short)(p - q);
		u.timeout_ms = 2500;
		memcpy(u.data, q, p - q);
		dosmemput(&u, sizeof u, __tb);
		__dpmi_regs r;
		memset(&r, 0, sizeof r);
		r.x.es = __tb >> 4; r.x.di = __tb & 15;
		kernel(&r, 18);
		if (r.x.ax != 0 || r.x.cx < 12) continue;
		int alen = r.x.cx;
		dosmemget(__tb + offsetof(typeof(u), data), alen, ans);
		if (ans[0] != q[0] || ans[1] != q[1]) continue;
		if ((ans[3] & 0x0f) == 3) return false;   // no such name
		if ((ans[3] & 0x0f) != 0) continue;
		int qd = ans[4] << 8 | ans[5], an = ans[6] << 8 | ans[7], off = 12;
		for (int i = 0; i < qd && off < alen; i++) {
			while (off < alen && ans[off] && (ans[off] & 0xc0) != 0xc0) off += ans[off] + 1;
			off += (off < alen && (ans[off] & 0xc0) == 0xc0) ? 2 : 1;
			off += 4;
		}
		for (int i = 0; i < an && off + 10 <= alen; i++) {
			while (off < alen && ans[off] && (ans[off] & 0xc0) != 0xc0) off += ans[off] + 1;
			off += (off < alen && (ans[off] & 0xc0) == 0xc0) ? 2 : 1;
			if (off + 10 > alen) break;
			int type = ans[off] << 8 | ans[off + 1], rdlen = ans[off + 8] << 8 | ans[off + 9];
			off += 10;
			if (off + rdlen > alen) break;
			if (type == 1 && rdlen == 4) { memcpy(out, ans + off, 4); return true; }
			off += rdlen;                // CNAMEs: the A records follow
		}
		return false;
	}
	return false;
}

Sock* new_sock()
{
	Sock* s = (Sock*)calloc(1, sizeof(Sock));
	if (!s) seterr("out of memory");
	return s;
}

} // namespace

int SDLNet_Init(void) { return 0; }
void SDLNet_Quit(void) {}
const char* SDLNet_GetError(void) { return err[0] ? err : "no error"; }

int SDLNet_ResolveHost(IPaddress* address, const char* host, Uint16 port)
{
	address->port = (Uint16)((port >> 8) | (port << 8));
	if (!host) { address->host = INADDR_ANY; return 0; }
	unsigned char a[4];
	if (!pton4(host, a)) {
		if (!config()) { address->host = INADDR_NONE; return -1; }
		if (!dns_a(host, a)) {
			seterr("can't find %s (DNS)", host);
			address->host = INADDR_NONE;
			return -1;
		}
	}
	memcpy(&address->host, a, 4);            // network order in memory
	return 0;
}

TCPsocket SDLNet_TCP_Open(IPaddress* ip)
{
	if (!config()) return 0;
	Uint16 port = (Uint16)((ip->port >> 8) | (ip->port << 8));
	__dpmi_regs r;
	if (ip->host == INADDR_ANY) {            // listen
		dosmemput(my4, 4, __tb);
		memset(&r, 0, sizeof r);
		r.x.cx = port;
		r.x.es = __tb >> 4; r.x.di = __tb & 15;
		kernel(&r, 19);
		if (r.x.ax != 0) {
			char p[8]; snprintf(p, sizeof p, "%u", port);
			seterr(r.x.ax == 1 ? "can't listen on port %s (vmdos's remote prompt has it, or too many)" :
			       "can't listen on port %s (no memory)", p);
			return 0;
		}
		Sock* s = new_sock();
		if (!s) return 0;
		s->listener = true;
		s->port = port;
		s->h = -1;
		return (TCPsocket)s;
	}
	KCfg c;
	unsigned char d[4];
	memcpy(d, &ip->host, 4);
	if (!route(d, port, &c)) return 0;
	dosmemput(&c, sizeof c, __tb);
	memset(&r, 0, sizeof r);
	r.x.es = __tb >> 4; r.x.di = __tb & 15;
	kernel(&r, 13);
	if (r.x.ax == 0xffff) { seterr("no free connection in vmdos"); return 0; }
	int h = r.x.ax, st;
	unsigned long t0 = now_ticks();
	while ((st = k_status(h, 0)) == 0) {     // connect() blocks, as SDL_net's
		if (now_ticks() - t0 > 20 * 18) break;
		__dpmi_yield();
	}
	if (st != 1) {
		seterr(st == 3 ? "connection refused" : st == 0 ? "no answer" : "connection failed");
		memset(&r, 0, sizeof r);
		r.x.dx = h;
		kernel(&r, 14);
		return 0;
	}
	Sock* s = new_sock();
	if (!s) return 0;
	s->h = h;
	s->peer = *ip;
	return (TCPsocket)s;
}

TCPsocket SDLNet_TCP_Accept(TCPsocket server)
{
	Sock* l = (Sock*)server;
	if (!l || !l->listener) return 0;
	__dpmi_regs r;
	memset(&r, 0, sizeof r);
	r.x.cx = l->port;
	r.x.es = __tb >> 4; r.x.di = __tb & 15;
	kernel(&r, 20);
	if (r.x.ax == 0xffff) return 0;
	Sock* s = new_sock();
	if (!s) {
		int h = r.x.ax;
		memset(&r, 0, sizeof r); r.x.dx = h; kernel(&r, 14);
		return 0;
	}
	s->h = r.x.ax;
	dosmemget(__tb, 4, &s->peer.host);
	s->peer.port = (Uint16)((r.x.dx >> 8) | (r.x.dx << 8));
	return (TCPsocket)s;
}

IPaddress* SDLNet_TCP_GetPeerAddress(TCPsocket sock)
{
	Sock* s = (Sock*)sock;
	return s && !s->listener ? &s->peer : 0;
}

int SDLNet_TCP_Send(TCPsocket sock, const void* data, int len)
{
	Sock* s = (Sock*)sock;
	if (!s || s->listener) return -1;
	const char* p = (const char*)data;
	int done = 0;
	unsigned room = _go32_info_block.size_of_transfer_buffer;
	unsigned long t0 = now_ticks();
	while (done < len) {
		unsigned n = (unsigned)(len - done) < room ? (unsigned)(len - done) : room;
		dosmemput(p + done, n, __tb);
		__dpmi_regs r;
		memset(&r, 0, sizeof r);
		r.x.dx = s->h;
		r.x.ds = __tb >> 4; r.x.si = __tb & 15;
		r.x.cx = n;
		kernel(&r, 15);
		if (r.x.ax == 0xffff) { seterr("the connection is gone"); return done ? done : -1; }
		done += r.x.ax;
		if (r.x.ax < n) {                    // vmdos's buffer is full for now
			if (now_ticks() - t0 > 10 * 18) break;
			__dpmi_yield();
		}
	}
	return done;
}

int SDLNet_TCP_Recv(TCPsocket sock, void* data, int maxlen)
{
	Sock* s = (Sock*)sock;
	if (!s || s->listener || maxlen <= 0) return -1;
	unsigned room = _go32_info_block.size_of_transfer_buffer;
	for (;;) {
		__dpmi_regs r;
		memset(&r, 0, sizeof r);
		r.x.dx = s->h;
		r.x.es = __tb >> 4; r.x.di = __tb & 15;
		r.x.cx = (unsigned)maxlen < room ? maxlen : room;
		kernel(&r, 16);
		if (r.x.cx > 0) { dosmemget(__tb, r.x.cx, data); return r.x.cx; }
		if (r.x.ax >= 2) return 0;           // closed (2), reset (3), gone (4)
		__dpmi_yield();                      // SDL_net's blocks; misc_util asks only when ready
	}
}

void SDLNet_TCP_Close(TCPsocket sock)
{
	Sock* s = (Sock*)sock;
	if (!s) return;
	__dpmi_regs r;
	memset(&r, 0, sizeof r);
	if (s->listener) { r.x.cx = s->port; kernel(&r, 21); }
	else { r.x.dx = s->h; kernel(&r, 14); }
	free(s);
}

SDLNet_SocketSet SDLNet_AllocSocketSet(int maxsockets)
{
	SDLNet_SocketSet set = (SDLNet_SocketSet)calloc(1, sizeof *set);
	if (!set) return 0;
	set->s = (Sock**)calloc(maxsockets > 0 ? maxsockets : 1, sizeof(Sock*));
	if (!set->s) { free(set); return 0; }
	set->max = maxsockets;
	return set;
}

int SDLNet_AddSocket(SDLNet_SocketSet set, SDLNet_GenericSocket sock)
{
	if (!set || !sock || set->n >= set->max) return -1;
	set->s[set->n++] = (Sock*)sock;
	return set->n;
}

int SDLNet_DelSocket(SDLNet_SocketSet set, SDLNet_GenericSocket sock)
{
	if (!set) return -1;
	for (int i = 0; i < set->n; i++)
		if (set->s[i] == (Sock*)sock) {
			set->s[i] = set->s[--set->n];
			return set->n;
		}
	return -1;
}

// Ready: data waiting, or the other side closed it (a read then gives 0)
int SDLNet_CheckSockets(SDLNet_SocketSet set, Uint32 timeout)
{
	if (!set) return -1;
	unsigned long t0 = now_ticks();
	for (;;) {
		int n = 0;
		for (int i = 0; i < set->n; i++) {
			Sock* s = set->s[i];
			unsigned waiting = 0;
			s->ready = 0;
			if (s->listener) continue;
			int st = k_status(s->h, &waiting);
			if (waiting > 0 || st >= 2) { s->ready = 1; n++; }
		}
		if (n || !timeout || (now_ticks() - t0) * 55 >= timeout) return n;
		__dpmi_yield();
	}
}

void SDLNet_FreeSocketSet(SDLNet_SocketSet set)
{
	if (!set) return;
	free(set->s);
	free(set);
}

#endif
