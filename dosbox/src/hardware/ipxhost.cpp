/* DOSBox's IPX on the PC's own IPX driver (MS-DOS build; see ipxhost.h).
 *
 * The driver is found as DOS programs find it (INT 2Fh AX=7A00h) and
 * called at its far entry point in real mode, with a stack of our own.
 * For each socket a game in DOSBox opens, the same socket is opened on the
 * driver, with LISTENS listen ECBs (no ESR) in DOS memory; IPXHOST_Poll,
 * from DOSBox's timer, picks up the ones that completed, in the order they
 * were posted, and posts them again. Sends go from a few ECBs of their own.
 * The driver fills in the source address itself (its node: under vmdos the
 * card's MAC, or the IPXNET registration's in CONNECT mode), and that is
 * the address DOSBox gives its games, so their answers come back.
 *
 * Every socket is closed on the driver before DOSBox exits (atexit too):
 * a listen ECB left behind would have the driver write into memory DOS has
 * given to someone else.
 */
#include "dosbox.h"

#if C_IPX && defined(__DJGPP__)

#include <string.h>
#include <stdlib.h>
#include <dpmi.h>
#include <go32.h>
#include <sys/farptr.h>
#include <sys/movedata.h>
#include "ipxhost.h"

namespace {

const int LISTENS = 8;            // listen ECBs per socket
const int SENDS = 4;              // send ECBs
const int MAXSOCK = 24;           // sockets on the driver at once
const unsigned SLOT = 48 + 1504;  // an ECB (42 bytes, rounded) and its buffer
const unsigned PKTMAX = 1500;     // the largest IPX packet on Ethernet
const unsigned STACK = 2048;      // the real-mode stack the driver runs on

// the ECB
const unsigned E_LINK = 0, E_ESR = 4, E_INUSE = 8, E_CC = 9, E_SOCK = 10, E_IMM = 28,
               E_FRAGN = 34, E_FRAG = 36;

struct Block { Bit16u seg; int sel; };

struct Sock {
	bool used;
	Bit16u num;                   // host order
	Block mem;                    // LISTENS slots
	Bit32u seq[LISTENS];          // when each was posted (for the order)
	bool posted[LISTENS];
};

bool active;
Bit16u entry_seg, entry_off;
Block common;                     // stack, a scratch area, the send slots
Sock socks[MAXSOCK];
Bit32u post_seq;
int send_next;

inline Bit32u lin(Bit16u seg, unsigned off) { return ((Bit32u)seg << 4) + off; }

bool dos_alloc(unsigned bytes, Block* b)
{
	int sel;
	int seg = __dpmi_allocate_dos_memory((int)((bytes + 15) >> 4), &sel);
	if (seg == -1) return false;
	b->seg = (Bit16u)seg; b->sel = sel;
	// zeroed, so no ECB looks busy
	for (unsigned i = 0; i < bytes; i++) _farpokeb(_dos_ds, lin(b->seg, i), 0);
	return true;
}

void dos_free(Block* b)
{
	if (b->seg) __dpmi_free_dos_memory(b->sel);
	b->seg = 0; b->sel = 0;
}

// BX and the rest set by the caller; ES:SI -> seg:off
void ipx_call(__dpmi_regs* r)
{
	r->x.cs = entry_seg; r->x.ip = entry_off;
	r->x.ss = common.seg; r->x.sp = STACK - 2;
	r->x.flags = 0;
	__dpmi_simulate_real_mode_procedure_retf(r);
}

void ecb_setup(Bit16u seg, unsigned off, Bit16u sock_be, unsigned buf_off, unsigned len)
{
	Bit32u e = lin(seg, off);
	for (unsigned i = 0; i < 42; i++) _farpokeb(_dos_ds, e + i, 0);
	_farpokew(_dos_ds, e + E_SOCK, sock_be);
	_farpokew(_dos_ds, e + E_FRAGN, 1);
	_farpokew(_dos_ds, e + E_FRAG, (Bit16u)buf_off);
	_farpokew(_dos_ds, e + E_FRAG + 2, seg);
	_farpokew(_dos_ds, e + E_FRAG + 4, (Bit16u)len);
}

inline Bit16u be16(Bit16u v) { return (Bit16u)((v >> 8) | (v << 8)); }

void post_listen(Sock& s, int i)
{
	unsigned off = i * SLOT;
	ecb_setup(s.mem.seg, off, be16(s.num), off + 48, PKTMAX);
	__dpmi_regs r;
	memset(&r, 0, sizeof r);
	r.x.bx = 4;
	r.x.es = s.mem.seg; r.x.si = (Bit16u)off;
	ipx_call(&r);
	s.posted[i] = r.h.al == 0;
	s.seq[i] = post_seq++;
}

void relinquish()
{
	__dpmi_regs r;
	memset(&r, 0, sizeof r);
	r.x.bx = 0x0a;
	ipx_call(&r);
}

Sock* find(Bit16u num)
{
	for (int i = 0; i < MAXSOCK; i++) if (socks[i].used && socks[i].num == num) return &socks[i];
	return 0;
}

void close_sock(Sock& s)
{
	__dpmi_regs r;
	// cancel each listen (a driver that doesn't on close), then close
	for (int i = 0; i < LISTENS; i++) {
		if (!s.posted[i]) continue;
		if (_farpeekb(_dos_ds, lin(s.mem.seg, i * SLOT + E_INUSE)) == 0) continue;
		memset(&r, 0, sizeof r);
		r.x.bx = 6;
		r.x.es = s.mem.seg; r.x.si = (Bit16u)(i * SLOT);
		ipx_call(&r);
	}
	memset(&r, 0, sizeof r);
	r.x.bx = 1;
	r.x.dx = be16(s.num);
	ipx_call(&r);
	// anything still in use stays with the driver: keep that memory
	bool busy = false;
	for (int i = 0; i < LISTENS; i++)
		if (s.posted[i] && _farpeekb(_dos_ds, lin(s.mem.seg, i * SLOT + E_INUSE)) != 0) busy = true;
	if (!busy) dos_free(&s.mem);
	s.used = false;
}

void at_exit() { IPXHOST_Shutdown(); }

} // namespace

bool IPXHOST_Init(void)
{
	if (active) return true;
	__dpmi_regs r;
	memset(&r, 0, sizeof r);
	r.x.ax = 0x7a00;
	__dpmi_int(0x2f, &r);
	if (r.h.al != 0xff) return false;
	entry_seg = r.x.es; entry_off = r.x.di;
	if (!entry_seg && !entry_off) return false;
	if (!dos_alloc(STACK + 16 + SENDS * SLOT, &common)) return false;
	memset(socks, 0, sizeof socks);
	send_next = 0;
	active = true;
	static bool registered;
	if (!registered) { atexit(at_exit); registered = true; }
	return true;
}

void IPXHOST_Shutdown(void)
{
	if (!active) return;
	for (int i = 0; i < MAXSOCK; i++) if (socks[i].used) close_sock(socks[i]);
	// sends still under way keep their memory
	bool busy = false;
	for (int i = 0; i < SENDS; i++)
		if (_farpeekb(_dos_ds, lin(common.seg, STACK + 16 + i * SLOT + E_INUSE)) != 0) busy = true;
	if (!busy) dos_free(&common);
	active = false;
}

bool IPXHOST_Active(void) { return active; }

int IPXHOST_OpenCount(void)
{
	int n = 0;
	for (int i = 0; i < MAXSOCK; i++) if (socks[i].used) n++;
	return n;
}

bool IPXHOST_GetAddress(Bit8u addr[10])
{
	if (!active) return false;
	__dpmi_regs r;
	memset(&r, 0, sizeof r);
	r.x.bx = 9;
	r.x.es = common.seg; r.x.si = (Bit16u)STACK;
	ipx_call(&r);
	dosmemget(lin(common.seg, STACK), 10, addr);
	return true;
}

Bit8u IPXHOST_Open(Bit16u sock)
{
	if (!active) return 0xff;
	if (find(sock)) return 0;
	Sock* s = 0;
	for (int i = 0; i < MAXSOCK; i++) if (!socks[i].used) { s = &socks[i]; break; }
	if (!s) return 0xfe;
	__dpmi_regs r;
	memset(&r, 0, sizeof r);
	r.x.bx = 0;
	r.h.al = 0;                   // short-lived
	r.x.dx = be16(sock);
	ipx_call(&r);
	// FFh: open already (left over from an earlier run, say): use it
	if (r.h.al != 0 && r.h.al != 0xff) return r.h.al;
	memset(s, 0, sizeof *s);
	if (!dos_alloc(LISTENS * SLOT, &s->mem)) {
		memset(&r, 0, sizeof r);
		r.x.bx = 1; r.x.dx = be16(sock);
		ipx_call(&r);
		return 0xfe;
	}
	s->used = true;
	s->num = sock;
	for (int i = 0; i < LISTENS; i++) post_listen(*s, i);
	return 0;
}

void IPXHOST_Close(Bit16u sock)
{
	if (!active) return;
	Sock* s = find(sock);
	if (s) close_sock(*s);
}

bool IPXHOST_Send(const Bit8u* pkt, Bit16u len, const Bit8u imm[6])
{
	if (!active || len < 30 || len > PKTMAX) return false;
	// a free send ECB (VMIPX sends at once; another driver may take a while)
	int slot = -1;
	for (int tries = 0; tries < 2000 && slot < 0; tries++) {
		for (int k = 0; k < SENDS; k++) {
			int i = (send_next + k) % SENDS;
			if (_farpeekb(_dos_ds, lin(common.seg, STACK + 16 + i * SLOT + E_INUSE)) == 0) { slot = i; break; }
		}
		if (slot < 0) relinquish();
	}
	if (slot < 0) return false;
	send_next = (slot + 1) % SENDS;
	unsigned off = STACK + 16 + slot * SLOT;
	Bit16u sock_be = (Bit16u)(pkt[28] | (pkt[29] << 8));   // the source socket, as it is in the header
	ecb_setup(common.seg, off, sock_be, off + 48, len);
	dosmemput(imm, 6, lin(common.seg, off + E_IMM));
	dosmemput(pkt, len, lin(common.seg, off + 48));
	__dpmi_regs r;
	memset(&r, 0, sizeof r);
	r.x.bx = 3;
	r.x.es = common.seg; r.x.si = (Bit16u)off;
	ipx_call(&r);
	// done already (VMIPX): its completion code; else take it as sent
	if (_farpeekb(_dos_ds, lin(common.seg, off + E_INUSE)) == 0)
		return _farpeekb(_dos_ds, lin(common.seg, off + E_CC)) == 0;
	return true;
}

void IPXHOST_Poll(void (*deliver)(Bit8u* pkt, Bit16s len))
{
	if (!active) return;
	static Bit8u buf[PKTMAX];
	for (int n = 0; n < MAXSOCK; n++) {
		Sock& s = socks[n];
		if (!s.used) continue;
		// the completed ones, oldest first
		for (;;) {
			int best = -1;
			for (int i = 0; i < LISTENS; i++) {
				if (!s.posted[i]) continue;
				if (_farpeekb(_dos_ds, lin(s.mem.seg, i * SLOT + E_INUSE)) != 0) continue;
				if (best < 0 || (Bit32s)(s.seq[i] - s.seq[best]) < 0) best = i;
			}
			if (best < 0) break;
			unsigned off = best * SLOT;
			Bit8u cc = _farpeekb(_dos_ds, lin(s.mem.seg, off + E_CC));
			if (cc == 0) {
				Bit32u b = lin(s.mem.seg, off + 48);
				unsigned len = ((unsigned)_farpeekb(_dos_ds, b + 2) << 8) | _farpeekb(_dos_ds, b + 3);
				if (len > PKTMAX) len = PKTMAX;
				if (len >= 30) {
					dosmemget(b, len, buf);
					post_listen(s, best);
					deliver(buf, (Bit16s)len);   // queued for the game's ECBs; no game code runs here
					continue;
				}
			}
			post_listen(s, best);
		}
	}
	// a listen the driver refused (it was full): try again now and then
	static unsigned polls;
	if (++polls % 512) return;
	for (int n = 0; n < MAXSOCK; n++) {
		Sock& s = socks[n];
		if (!s.used) continue;
		for (int i = 0; i < LISTENS; i++) if (!s.posted[i]) post_listen(s, i);
	}
}

#endif
