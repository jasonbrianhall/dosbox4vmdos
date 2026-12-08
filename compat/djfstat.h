/* A quick stat() for DOSBox's local drives on DJGPP: one DOS find (LFN
   714Eh and its close, or 4Eh) gives what DOSBox looks at -- file or
   directory, size, date -- where DJGPP's stat() makes a dozen DOS calls.
   Anything it can't find (a root directory, a device) goes to the real
   stat(). Include after <sys/stat.h>; stat(path, &st) then comes here. */
#ifndef DOSBOX_DJFSTAT_H
#define DOSBOX_DJFSTAT_H
#ifdef __DJGPP__

#include <sys/stat.h>
#include <string.h>
#include <time.h>
#include <fcntl.h>
#include <dpmi.h>
#include <go32.h>
#include <sys/movedata.h>

static inline int dj_fast_stat(const char* path, struct stat* st)
{
	size_t len = strlen(path);
	// roots, wildcards, and paths too long for the transfer buffer: the real one
	if (len < 2 || len > 300 || strpbrk(path, "*?") ||
	    (path[len - 1] == '\\' || path[len - 1] == '/') ||
	    (len == 2 && path[1] == ':'))
		return stat(path, st);
	const unsigned NAME = 0, REC = 512;          // in the transfer buffer
	unsigned long tb = __tb;
	dosmemput(path, len + 1, tb + NAME);
	__dpmi_regs r;
	unsigned attr, dtime, ddate;
	unsigned long size;
	if (_USE_LFN) {
		memset(&r, 0, sizeof r);
		r.x.ax = 0x714e;
		r.x.cx = 0x37;                              // everything but the label
		r.x.si = 1;                                 // DOS date and time
		r.x.ds = tb >> 4; r.x.dx = (tb & 15) + NAME;
		r.x.es = tb >> 4; r.x.di = (tb & 15) + REC;
		__dpmi_int(0x21, &r);
		if (r.x.flags & 1) {
			if (r.x.ax == 0x7100) goto sfn;         // no LFN after all
			return stat(path, st);
		}
		unsigned handle = r.x.ax;
		unsigned char rec[36];
		dosmemget(tb + REC, sizeof rec, rec);
		memset(&r, 0, sizeof r);
		r.x.ax = 0x71a1; r.x.bx = handle;
		__dpmi_int(0x21, &r);
		attr = rec[0];
		dtime = rec[20] | (rec[21] << 8);           // last written
		ddate = rec[22] | (rec[23] << 8);
		size = rec[32] | (rec[33] << 8) | ((unsigned long)rec[34] << 16) | ((unsigned long)rec[35] << 24);
	} else {
sfn:
		{
			// our own DTA (DOSBox's DOS calls never use the program's)
			memset(&r, 0, sizeof r);
			r.h.ah = 0x2f;
			__dpmi_int(0x21, &r);
			unsigned old_es = r.x.es, old_bx = r.x.bx;
			memset(&r, 0, sizeof r);
			r.h.ah = 0x1a;
			r.x.ds = tb >> 4; r.x.dx = (tb & 15) + REC;
			__dpmi_int(0x21, &r);
			memset(&r, 0, sizeof r);
			r.h.ah = 0x4e;
			r.x.cx = 0x37;
			r.x.ds = tb >> 4; r.x.dx = (tb & 15) + NAME;
			__dpmi_int(0x21, &r);
			bool fail = (r.x.flags & 1) != 0;
			unsigned char dta[30];
			if (!fail) dosmemget(tb + REC, sizeof dta, dta);
			memset(&r, 0, sizeof r);
			r.h.ah = 0x1a;
			r.x.ds = old_es; r.x.dx = old_bx;
			__dpmi_int(0x21, &r);
			if (fail) return stat(path, st);
			attr = dta[21];
			dtime = dta[22] | (dta[23] << 8);
			ddate = dta[24] | (dta[25] << 8);
			size = dta[26] | (dta[27] << 8) | ((unsigned long)dta[28] << 16) | ((unsigned long)dta[29] << 24);
		}
	}
	memset(st, 0, sizeof *st);
	st->st_mode = (attr & 0x10) ? (S_IFDIR | 0755) : (S_IFREG | ((attr & 0x01) ? 0444 : 0644));
	st->st_nlink = 1;
	st->st_size = (off_t)size;
	struct tm t;
	memset(&t, 0, sizeof t);
	t.tm_year = ((ddate >> 9) & 0x7f) + 80;
	t.tm_mon  = ((ddate >> 5) & 0x0f) - 1;
	t.tm_mday = ddate & 0x1f;
	t.tm_hour = (dtime >> 11) & 0x1f;
	t.tm_min  = (dtime >> 5) & 0x3f;
	t.tm_sec  = (dtime & 0x1f) * 2;
	t.tm_isdst = -1;
	st->st_mtime = st->st_atime = st->st_ctime = mktime(&t);
	return 0;
}

#define stat(p, s) dj_fast_stat(p, s)

#endif
#endif
