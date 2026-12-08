/*
 *  Long file names for programs inside DOSBox: the Windows 95 INT 21h
 *  AX=71xxh calls, as DOSLFN or Windows 9x give them on a real DOS.
 *
 *  DOSBox's local drives already know each host file's long name and give
 *  it an 8.3 alias (LONGNA~1.TXT) in their drive cache. A long path is
 *  turned into that 8.3 path one directory at a time, and then the usual
 *  DOS calls do the work. Only what 8.3 names can't say goes to the host
 *  directly: creating a file or directory, or renaming to, a long name.
 *  Drives that aren't local (Z:, disk and CD images) answer the same calls
 *  with their 8.3 names, as Windows does on a drive without long names.
 *
 *  [dos] lfn=true (the default) turns it on; lfn=false gives programs the
 *  old "not supported" (AX=7100h) answer.
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation; either version 2 of the License, or
 *  (at your option) any later version.
 */

#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <ctype.h>
#include <errno.h>
#include <string>
#include <vector>
#include <sys/types.h>
#include <sys/stat.h>
#include <unistd.h>

#include "dosbox.h"
#include "mem.h"
#include "regs.h"
#include "callback.h"
#include "dos_inc.h"
#include "drives.h"
#include "support.h"
#include "cross.h"
#ifdef __DJGPP__
#include <fcntl.h>                          /* _USE_LFN */
#endif

bool dos_lfn_enabled = true;

/* On: lfn=true, and (on DOS) the host has long names itself, from DOSLFN
   or Windows. Without them a long name can't be made on the host, and
   programs are better off told so (AX=7100h) and using 8.3. */
static bool LFN_Active(void) {
	if (!dos_lfn_enabled) return false;
#ifdef __DJGPP__
	if (!_USE_LFN) return false;
#endif
	return true;
}

#define LFN_PATH 260                        /* MAX_PATH */
#define LFN_FINDDATA_SIZE 318               /* WIN32_FIND_DATA, ANSI */

/* ------------------------------------------------------------ names */

static bool LFN_SameName(const char* a, const char* b) {
	for (;; a++, b++) {
		int ca = toupper((unsigned char)*a), cb = toupper((unsigned char)*b);
		if (ca != cb) return false;
		if (!ca) return true;
	}
}

static bool LFN_HasWild(const char* s) {
	return strpbrk(s, "*?") != 0;
}

/* A plain DOS name: what DOSBox's own calls create as is. 8.3, upper
   case, and only the characters DOS_MakeName lets through. */
static bool LFN_IsPlain83(const char* name) {
	size_t len = strlen(name);
	if (!len || len > 12) return false;
	if (!strcmp(name, ".") || !strcmp(name, "..")) return true;
	const char* dot = strchr(name, '.');
	if (dot) {
		if (strchr(dot + 1, '.')) return false;
		if (dot == name || (size_t)(dot - name) > 8 || strlen(dot + 1) > 3) return false;
	} else if (len > 8) return false;
	for (const char* p = name; *p; p++) {
		unsigned char c = (unsigned char)*p;
		if (c >= 'A' && c <= 'Z') continue;
		if (c >= '0' && c <= '9') continue;
		if (c >= 0x80) continue;
		if (strchr("$#@()!%{}`~_-.'&^", c)) continue;
		return false;                       // lower case, space, + , ; = [ ] ...
	}
	return true;
}

/* Win32 wildcards: * is any run of characters, dots too; ? is one. */
static bool LFN_WildMatchRaw(const char* p, const char* s) {
	while (*p) {
		if (*p == '*') {
			while (*p == '*') p++;
			if (!*p) return true;
			for (; *s; s++) if (LFN_WildMatchRaw(p, s)) return true;
			return LFN_WildMatchRaw(p, s);
		}
		if (!*s) return false;
		if (*p != '?' && toupper((unsigned char)*p) != toupper((unsigned char)*s)) return false;
		p++; s++;
	}
	return !*s;
}

static bool LFN_WildMatch(const char* pattern, const char* name) {
	if (!strcmp(pattern, "*") || !strcmp(pattern, "*.*")) return true;
	if (LFN_WildMatchRaw(pattern, name)) return true;
	// "NAME.*" also finds NAME, and "*." a name with no extension
	size_t pl = strlen(pattern);
	if (!strchr(name, '.')) {
		if (pl >= 2 && pattern[pl - 2] == '.' && pattern[pl - 1] == '*') {
			std::string p(pattern, pl - 2);
			return LFN_WildMatchRaw(p.c_str(), name);
		}
		if (pl >= 1 && pattern[pl - 1] == '.') {
			std::string p(pattern, pl - 1);
			return LFN_WildMatchRaw(p.c_str(), name);
		}
	}
	return false;
}

/* ------------------------------------------------------- directories */

struct LFN_Entry {
	std::string shortname;
	std::string longname;
	bool isDir;
	bool haveInfo;                          // the rest: from a non-local find
	Bit8u attr;
	Bit32u size;
	Bit16u date, time;
};

static localDrive* LFN_Local(Bit8u drive) {
	if (drive >= DOS_DRIVES || !Drives[drive]) return 0;
	return dynamic_cast<localDrive*>(Drives[drive]);
}

/* basedir + an 8.3 DOS path, in the host's form, unexpanded: what the
   drive cache takes */
static std::string LFN_HostPath(localDrive* ld, const std::string& dospath) {
	char buf[CROSS_LEN];
	safe_strncpy(buf, ld->GetBaseDir(), CROSS_LEN);
	size_t room = CROSS_LEN - 1 - strlen(buf);
	strncat(buf, dospath.c_str(), room);
	CROSS_FILENAME(buf);
	return buf;
}

/* The same, expanded to the host's real (long) names */
static std::string LFN_HostExpanded(localDrive* ld, const std::string& dospath) {
	std::string unexp = LFN_HostPath(ld, dospath);
	return ld->dirCache.GetExpandName(unexp.c_str());
}

static std::string LFN_Join(const std::string& dir, const std::string& name) {
	if (dir.empty()) return name;
	if (name.empty()) return dir;
	return dir + "\\" + name;
}

/* Every entry of an (8.3) directory of a drive */
static bool LFN_ListDir(Bit8u drive, const std::string& shortdir, std::vector<LFN_Entry>& out) {
	out.clear();
	localDrive* ld = LFN_Local(drive);
	if (ld) {
		std::vector<DOS_Drive_Cache::LongNameEntry> list;
		if (!ld->dirCache.ListLongNames(LFN_HostPath(ld, shortdir).c_str(), list)) return false;
		out.reserve(list.size());
		for (size_t i = 0; i < list.size(); i++) {
			if (shortdir.empty() && (list[i].longname == "." || list[i].longname == "..")) continue;
			LFN_Entry e;
			e.shortname = list[i].shortname;
			e.longname = list[i].longname;
			e.isDir = list[i].isDir;
			e.haveInfo = false;
			e.attr = 0; e.size = 0; e.date = e.time = 0;
			out.push_back(e);
		}
		return true;
	}
	// not a local drive: an 8.3 find, on DOSBox's own DTA
	std::string search = std::string(1, (char)('A' + drive)) + ":\\" + LFN_Join(shortdir, "*.*");
	if (search.size() >= DOS_PATHLENGTH) return false;
	char sbuf[DOS_PATHLENGTH];
	strcpy(sbuf, search.c_str());
	RealPt save_dta = dos.dta();
	dos.dta(dos.tables.tempdta);
	DOS_DTA dta(dos.dta());
	Bit16u err = dos.errorcode;
	bool more = DOS_FindFirst(sbuf, 0x37, false);
	while (more) {
		char name[DOS_NAMELENGTH_ASCII]; Bit32u size; Bit16u date, time; Bit8u attr;
		dta.GetResult(name, size, date, time, attr);
		if (!(shortdir.empty() && (!strcmp(name, ".") || !strcmp(name, "..")))) {
			LFN_Entry e;
			e.shortname = name; e.longname = name;
			e.isDir = (attr & DOS_ATTR_DIRECTORY) != 0;
			e.haveInfo = true;
			e.attr = attr; e.size = size; e.date = date; e.time = time;
			out.push_back(e);
		}
		more = DOS_FindNext();
	}
	dos.dta(save_dta);
	dos.errorcode = err;
	return true;
}

/* An entry by its long name, else by its 8.3 alias */
static int LFN_FindEntry(const std::vector<LFN_Entry>& list, const char* name) {
	for (size_t i = 0; i < list.size(); i++)
		if (LFN_SameName(list[i].longname.c_str(), name)) return (int)i;
	for (size_t i = 0; i < list.size(); i++)
		if (LFN_SameName(list[i].shortname.c_str(), name)) return (int)i;
	return -1;
}

/* ------------------------------------------------------------- paths */

struct LFN_Path {
	Bit8u drive;
	std::string parent_short;               // the directory it's in: 8.3, no drive, no leading '\'
	std::string parent_long;
	std::string last;                       // the last part, as the program gave it
	bool root;                              // the path is a root directory
	bool found;                             // the last part exists ...
	bool isDir;
	std::string last_short, last_long;      // ... as these
	LFN_Entry info;

	std::string Short() const {             // 8.3, no drive
		if (root) return "";
		return LFN_Join(parent_short, found ? last_short : last);
	}
	std::string ShortDos() const {          // X:\8.3
		return std::string(1, (char)('A' + drive)) + ":\\" + Short();
	}
	std::string Long() const {
		if (root) return "";
		return LFN_Join(parent_long, found ? last_long : last);
	}
};

static void LFN_Split(const char* s, std::vector<std::string>& parts) {
	std::string cur;
	for (; *s; s++) {
		if (*s == '\\' || *s == '/') { parts.push_back(cur); cur.clear(); }
		else cur += *s;
	}
	parts.push_back(cur);
}

/* Turn a long (or 8.3, or mixed) path into the 8.3 one. Every directory
   on the way must exist; the last part needn't (wild: it may hold * ?). */
static bool LFN_Resolve(const char* in, LFN_Path& out, bool wild = false) {
	const char* p = in;
	while (*p == ' ') p++;
	if (!*p) { DOS_SetError(DOSERR_PATH_NOT_FOUND); return false; }
	out.drive = DOS_GetDefaultDrive();
	if (p[0] && p[1] == ':') {
		out.drive = (Bit8u)((p[0] | 0x20) - 'a');
		p += 2;
	}
	if (out.drive >= DOS_DRIVES || !Drives[out.drive]) {
		DOS_SetError(DOSERR_PATH_NOT_FOUND);
		return false;
	}

	std::vector<std::string> parts;
	if (*p != '\\' && *p != '/' && Drives[out.drive]->curdir[0])
		LFN_Split(Drives[out.drive]->curdir, parts);
	size_t from_program = parts.size();
	LFN_Split(p, parts);

	// the directories so far, 8.3 and long
	std::vector<std::string> shorts, longs;
	std::vector<LFN_Entry> list;
	std::string last;
	bool have_last = false;
	size_t last_index = parts.size();
	// the last part that names something (empties and a trailing '\' don't)
	while (last_index > from_program && parts[last_index - 1].empty()) last_index--;

	for (size_t i = 0; i < parts.size(); i++) {
		std::string part = parts[i];
		if (part.empty()) continue;
		bool is_last = (i + 1 == last_index);
		if (part != "." && part != "..") {
			// Windows drops trailing spaces and dots
			size_t e = part.find_last_not_of(" .");
			if (e == std::string::npos) {
				// only dots: ... is up two, .... up three (as DOS_MakeName)
				size_t ups = part.size() - 1;
				if (part.find_first_not_of('.') != std::string::npos) { DOS_SetError(DOSERR_PATH_NOT_FOUND); return false; }
				while (ups-- && !shorts.empty()) { shorts.pop_back(); longs.pop_back(); }
				continue;
			}
			part.erase(e + 1);
		}
		if (part == ".") continue;
		if (part == "..") {
			if (!shorts.empty()) { shorts.pop_back(); longs.pop_back(); }
			continue;
		}
		if (is_last) { last = part; have_last = true; break; }
		if (LFN_HasWild(part.c_str())) { DOS_SetError(DOSERR_PATH_NOT_FOUND); return false; }
		std::string dir;
		for (size_t k = 0; k < shorts.size(); k++) dir = LFN_Join(dir, shorts[k]);
		if (!LFN_ListDir(out.drive, dir, list)) { DOS_SetError(DOSERR_PATH_NOT_FOUND); return false; }
		int n = LFN_FindEntry(list, part.c_str());
		if (n < 0 || !list[n].isDir) { DOS_SetError(DOSERR_PATH_NOT_FOUND); return false; }
		shorts.push_back(list[n].shortname);
		longs.push_back(list[n].longname);
	}

	out.root = false;
	out.found = false;
	out.isDir = false;
	out.last_short.clear(); out.last_long.clear();
	out.info = LFN_Entry();
	if (!have_last) {
		// a directory given with . or .. or a trailing '\': the last one found
		if (shorts.empty()) {
			out.root = true; out.found = true; out.isDir = true;
			out.parent_short.clear(); out.parent_long.clear();
			return true;
		}
		out.last_short = shorts.back(); out.last_long = longs.back();
		out.last = longs.back();
		shorts.pop_back(); longs.pop_back();
		out.found = true; out.isDir = true;
	} else {
		out.last = last;
	}
	out.parent_short.clear(); out.parent_long.clear();
	for (size_t k = 0; k < shorts.size(); k++) {
		out.parent_short = LFN_Join(out.parent_short, shorts[k]);
		out.parent_long = LFN_Join(out.parent_long, longs[k]);
	}
	if (out.parent_short.size() + 2 + 13 > DOS_PATHLENGTH) {
		DOS_SetError(DOSERR_PATH_NOT_FOUND);
		return false;
	}
	if (have_last && !(wild && LFN_HasWild(last.c_str()))) {
		if (!LFN_ListDir(out.drive, out.parent_short, list)) { DOS_SetError(DOSERR_PATH_NOT_FOUND); return false; }
		int n = LFN_FindEntry(list, last.c_str());
		if (n >= 0) {
			out.found = true;
			out.isDir = list[n].isDir;
			out.last_short = list[n].shortname;
			out.last_long = list[n].longname;
			out.info = list[n];
		}
	}
	return true;
}

/* A new file or directory with a name 8.3 can't hold: made on the host
   with its long name. The drive cache then gives it its alias. */
static bool LFN_NeedsHost(const LFN_Path& path) {
	return !path.found && !LFN_IsPlain83(path.last.c_str());
}

static bool LFN_ValidLongName(const std::string& name) {
	if (name.empty() || name.size() > 255) return false;
	for (size_t i = 0; i < name.size(); i++) {
		unsigned char c = (unsigned char)name[i];
		if (c < 0x20 || strchr("\"*/:<>?\\|", c)) return false;
	}
	return true;
}

static bool LFN_RefindLast(LFN_Path& path) {
	std::vector<LFN_Entry> list;
	if (!LFN_ListDir(path.drive, path.parent_short, list)) return false;
	int n = LFN_FindEntry(list, path.last.c_str());
	if (n < 0) return false;
	path.found = true;
	path.isDir = list[n].isDir;
	path.last_short = list[n].shortname;
	path.last_long = list[n].longname;
	path.info = list[n];
	return true;
}

static bool LFN_HostCreate(LFN_Path& path, bool directory) {
	localDrive* ld = LFN_Local(path.drive);
	if (!ld || !LFN_ValidLongName(path.last)) {
		DOS_SetError(ld ? DOSERR_PATH_NOT_FOUND : DOSERR_ACCESS_DENIED);
		return false;
	}
	if (ld->isRemote() && ld->isRemovable()) {     // a mounted CD-ROM directory
		DOS_SetError(DOSERR_ACCESS_DENIED);
		return false;
	}
	std::string dir = LFN_HostExpanded(ld, path.parent_short);
	if (dir.empty() || dir[dir.size() - 1] != CROSS_FILESPLIT) dir += CROSS_FILESPLIT;
	std::string host = dir + path.last;
	std::string cachename = LFN_HostPath(ld, LFN_Join(path.parent_short, path.last));
	if (directory) {
#if defined (WIN32)
		int r = mkdir(host.c_str());
#else
		int r = mkdir(host.c_str(), 0775);
#endif
		if (r != 0) { DOS_SetError(DOSERR_ACCESS_DENIED); return false; }
		ld->dirCache.CacheOut(cachename.c_str(), true);
	} else {
		FILE* f = fopen(host.c_str(), "wb");
		if (!f) { DOS_SetError(DOSERR_ACCESS_DENIED); return false; }
		fclose(f);
		ld->dirCache.AddEntry(cachename.c_str(), true);
	}
	if (!LFN_RefindLast(path)) {
		ld->dirCache.CacheOut(cachename.c_str(), true);
		if (!LFN_RefindLast(path)) { DOS_SetError(DOSERR_ACCESS_DENIED); return false; }
	}
	return true;
}

/* The long form of a drive's current (8.3) directory */
static std::string LFN_LongCurDir(Bit8u drive) {
	std::vector<std::string> parts;
	LFN_Split(Drives[drive]->curdir, parts);
	std::string shortdir, longdir;
	std::vector<LFN_Entry> list;
	for (size_t i = 0; i < parts.size(); i++) {
		if (parts[i].empty()) continue;
		std::string name = parts[i];
		if (LFN_ListDir(drive, shortdir, list)) {
			for (size_t k = 0; k < list.size(); k++)
				if (list[k].shortname == parts[i]) { name = list[k].longname; break; }
		}
		shortdir = LFN_Join(shortdir, parts[i]);
		longdir = LFN_Join(longdir, name);
	}
	return longdir;
}

/* ------------------------------------------------------------- times */

static const Bit64u FT_PER_SECOND = 10000000;

static Bit64u LFN_DaysFrom1601(int y, int m, int d) {
	// days from 1601-01-01 to y-m-d (proleptic Gregorian)
	static const int cum[12] = { 0,31,59,90,120,151,181,212,243,273,304,334 };
	if (m < 1) m = 1;
	if (m > 12) m = 12;
	if (d < 1) d = 1;
	int yy = y - 1601;
	Bit64u days = (Bit64u)yy * 365 + yy / 4 - yy / 100 + yy / 400;
	days += cum[m - 1] + d - 1;
	bool leap = (y % 4 == 0 && y % 100 != 0) || y % 400 == 0;
	if (leap && m > 2) days++;
	return days;
}

static Bit64u LFN_DosToFileTime(Bit16u date, Bit16u time, Bit8u centis = 0) {
	int y = 1980 + (date >> 9), m = (date >> 5) & 15, d = date & 31;
	int hh = time >> 11, mm = (time >> 5) & 63, ss = (time & 31) * 2;
	Bit64u secs = LFN_DaysFrom1601(y, m, d) * 86400 + hh * 3600 + mm * 60 + ss;
	return secs * FT_PER_SECOND + (Bit64u)centis * 100000;
}

static void LFN_FileTimeToDos(Bit64u ft, Bit16u& date, Bit16u& time, Bit8u& centis) {
	Bit64u secs = ft / FT_PER_SECOND;
	centis = (Bit8u)(((ft % (2 * FT_PER_SECOND)) / 100000) % 200);
	Bit64u days = secs / 86400;
	Bitu rem = (Bitu)(secs % 86400);
	int y = 1601;
	for (;;) {
		bool leap = (y % 4 == 0 && y % 100 != 0) || y % 400 == 0;
		Bit64u n = leap ? 366 : 365;
		if (days < n) break;
		days -= n; y++;
	}
	static const int len[12] = { 31,28,31,30,31,30,31,31,30,31,30,31 };
	bool leap = (y % 4 == 0 && y % 100 != 0) || y % 400 == 0;
	int m = 0;
	for (; m < 12; m++) {
		Bit64u l = len[m] + ((m == 1 && leap) ? 1 : 0);
		if (days < l) break;
		days -= l;
	}
	if (y < 1980) { y = 1980; m = 0; days = 0; rem = 0; }
	if (y > 2107) { y = 2107; m = 11; days = 30; rem = 86399; }
	date = (Bit16u)(((y - 1980) << 9) | ((m + 1) << 5) | (days + 1));
	time = (Bit16u)(((rem / 3600) << 11) | (((rem / 60) % 60) << 5) | ((rem % 60) / 2));
}

static void LFN_WriteQword(PhysPt where, Bit64u v) {
	mem_writed(where, (Bit32u)v);
	mem_writed(where + 4, (Bit32u)(v >> 32));
}

/* -------------------------------------------------------------- find */

struct LFN_Search {
	bool used;
	Bit8u drive;
	std::string dir;                        // 8.3
	std::vector<LFN_Entry> results;
	size_t next;
};

#define LFN_MAX_SEARCHES 64
static LFN_Search lfn_search[LFN_MAX_SEARCHES];
static Bitu lfn_search_age = 0;

static void LFN_FillInfo(Bit8u drive, const std::string& dir, LFN_Entry& e) {
	if (e.haveInfo) return;
	e.haveInfo = true;
	e.attr = e.isDir ? DOS_ATTR_DIRECTORY : DOS_ATTR_ARCHIVE;
	e.size = 0;
	e.date = 0x21; e.time = 0;              // 1980-01-01
	FileStat_Block st;
	std::string name = LFN_Join(dir, e.shortname);
	if (name.size() < DOS_PATHLENGTH) {
		char buf[DOS_PATHLENGTH];
		strcpy(buf, name.c_str());
		if (Drives[drive] && Drives[drive]->FileStat(buf, &st)) {
			e.date = st.date; e.time = st.time;
			if (!e.isDir) e.size = st.size;
		}
	}
}

static bool LFN_AttrOK(Bit8u attr, Bit8u allowed, Bit8u required) {
	if (attr & ~allowed & (DOS_ATTR_HIDDEN | DOS_ATTR_SYSTEM | DOS_ATTR_DIRECTORY)) return false;
	if ((attr & required) != required) return false;
	return true;
}

static void LFN_WriteFindData(PhysPt rec, LFN_Search& s, LFN_Entry& e, bool dos_times) {
	LFN_FillInfo(s.drive, s.dir, e);
	Bit8u zero[LFN_FINDDATA_SIZE];
	memset(zero, 0, sizeof zero);
	MEM_BlockWrite(rec, zero, sizeof zero);
	mem_writed(rec + 0x00, e.attr);
	if (dos_times) {
		for (int i = 0; i < 3; i++) {
			mem_writew(rec + 0x04 + i * 8, e.time);
			mem_writew(rec + 0x06 + i * 8, e.date);
		}
	} else {
		Bit64u ft = LFN_DosToFileTime(e.date, e.time);
		LFN_WriteQword(rec + 0x04, ft);
		LFN_WriteQword(rec + 0x0c, ft);
		LFN_WriteQword(rec + 0x14, ft);
	}
	mem_writed(rec + 0x1c, 0);
	mem_writed(rec + 0x20, e.size);
	std::string lname = e.longname.substr(0, LFN_PATH - 1);
	MEM_BlockWrite(rec + 0x2c, lname.c_str(), lname.size() + 1);
	// the 8.3 alias, when the long name isn't the same
	if (e.shortname != e.longname)
		MEM_BlockWrite(rec + 0x130, e.shortname.c_str(), e.shortname.size() + 1);
}

static bool LFN_FindFirst(const char* spec, Bit8u allowed, Bit8u required, PhysPt rec, bool dos_times, Bit16u& handle) {
	LFN_Path path;
	std::string dir, pattern;
	// DIR\. and DIR\.. find those entries of DIR, as on DOS (stat() asks)
	std::string sp(spec);
	size_t cut = sp.find_last_of("\\/:");
	std::string tail = sp.substr(cut == std::string::npos ? 0 : cut + 1);
	if (tail == "." || tail == "..") {
		std::string head = (cut == std::string::npos) ? std::string(".") : sp.substr(0, cut + 1);
		if (!LFN_Resolve(head.c_str(), path)) return false;
		if (!path.found || !path.isDir) { DOS_SetError(DOSERR_PATH_NOT_FOUND); return false; }
		dir = path.Short();
		pattern = tail;
	} else {
		if (!LFN_Resolve(spec, path, true)) return false;
		if (path.root) {                    // "C:\" finds nothing, as on DOS
			DOS_SetError(DOSERR_NO_MORE_FILES);
			return false;
		}
		dir = path.parent_short;
		pattern = path.last;
	}
	std::vector<LFN_Entry> list;
	if (!LFN_ListDir(path.drive, dir, list)) {
		DOS_SetError(DOSERR_PATH_NOT_FOUND);
		return false;
	}
	// a free search, else the oldest
	int slot = -1;
	for (int i = 0; i < LFN_MAX_SEARCHES; i++) if (!lfn_search[i].used) { slot = i; break; }
	if (slot < 0) {
		slot = (int)(lfn_search_age++ % LFN_MAX_SEARCHES);
		LOG(LOG_FILES, LOG_NORMAL)("LFN: too many open searches, reusing %d", slot);
	}
	LFN_Search& s = lfn_search[slot];
	s.used = true;
	s.drive = path.drive;
	s.dir = dir;
	s.results.clear();
	s.next = 0;
	bool wild = LFN_HasWild(pattern.c_str());
	for (size_t i = 0; i < list.size(); i++) {
		LFN_Entry& e = list[i];
		bool match = wild ? (LFN_WildMatch(pattern.c_str(), e.longname.c_str()) || LFN_WildMatch(pattern.c_str(), e.shortname.c_str()))
		                  : (LFN_SameName(pattern.c_str(), e.longname.c_str()) || LFN_SameName(pattern.c_str(), e.shortname.c_str()));
		if (!match) continue;
		Bit8u attr = e.haveInfo ? e.attr : (Bit8u)(e.isDir ? DOS_ATTR_DIRECTORY : DOS_ATTR_ARCHIVE);
		if (!LFN_AttrOK(attr, allowed, required)) continue;
		s.results.push_back(e);
		if (!wild) break;
	}
	if (s.results.empty()) {
		s.used = false;
		DOS_SetError(wild ? DOSERR_NO_MORE_FILES : DOSERR_FILE_NOT_FOUND);
		return false;
	}
	LFN_WriteFindData(rec, s, s.results[0], dos_times);
	s.next = 1;
	handle = (Bit16u)(slot + 1);
	return true;
}

static bool LFN_FindNext(Bit16u handle, PhysPt rec, bool dos_times) {
	if (handle < 1 || handle > LFN_MAX_SEARCHES || !lfn_search[handle - 1].used) {
		DOS_SetError(DOSERR_INVALID_HANDLE);
		return false;
	}
	LFN_Search& s = lfn_search[handle - 1];
	if (s.next >= s.results.size()) {
		DOS_SetError(DOSERR_NO_MORE_FILES);
		return false;
	}
	LFN_WriteFindData(rec, s, s.results[s.next++], dos_times);
	return true;
}

static bool LFN_FindClose(Bit16u handle) {
	if (handle < 1 || handle > LFN_MAX_SEARCHES || !lfn_search[handle - 1].used) {
		DOS_SetError(DOSERR_INVALID_HANDLE);
		return false;
	}
	lfn_search[handle - 1].used = false;
	lfn_search[handle - 1].results.clear();
	return true;
}

/* ------------------------------------------------------------- calls */

static bool LFN_MakeDir(const char* name) {
	LFN_Path path;
	if (!LFN_Resolve(name, path)) return false;
	if (path.root || path.found) { DOS_SetError(DOSERR_ACCESS_DENIED); return false; }
	if (LFN_NeedsHost(path)) return LFN_HostCreate(path, true);
	return DOS_MakeDir(path.ShortDos().c_str());
}

static bool LFN_RemoveDir(const char* name) {
	LFN_Path path;
	if (!LFN_Resolve(name, path)) return false;
	if (path.root) { DOS_SetError(DOSERR_ACCESS_DENIED); return false; }
	if (!path.found || !path.isDir) { DOS_SetError(DOSERR_PATH_NOT_FOUND); return false; }
	return DOS_RemoveDir(path.ShortDos().c_str());
}

static bool LFN_ChangeDir(const char* name) {
	LFN_Path path;
	if (!LFN_Resolve(name, path)) return false;
	if (!path.found || !path.isDir) { DOS_SetError(DOSERR_PATH_NOT_FOUND); return false; }
	return DOS_ChangeDir(path.ShortDos().c_str());
}

static bool LFN_Unlink(const char* name, bool wildcards, Bit8u allowed, Bit8u required) {
	LFN_Path path;
	if (!LFN_Resolve(name, path, wildcards)) return false;
	if (wildcards && LFN_HasWild(path.last.c_str())) {
		std::vector<LFN_Entry> list;
		if (!LFN_ListDir(path.drive, path.parent_short, list)) { DOS_SetError(DOSERR_PATH_NOT_FOUND); return false; }
		bool any = false;
		for (size_t i = 0; i < list.size(); i++) {
			LFN_Entry& e = list[i];
			if (e.isDir) continue;
			if (!LFN_WildMatch(path.last.c_str(), e.longname.c_str()) && !LFN_WildMatch(path.last.c_str(), e.shortname.c_str())) continue;
			Bit8u attr = e.haveInfo ? e.attr : (Bit8u)DOS_ATTR_ARCHIVE;
			if (!LFN_AttrOK(attr, allowed, required)) continue;
			std::string full = std::string(1, (char)('A' + path.drive)) + ":\\" + LFN_Join(path.parent_short, e.shortname);
			if (DOS_UnlinkFile(full.c_str())) any = true;
		}
		if (!any) { DOS_SetError(DOSERR_FILE_NOT_FOUND); return false; }
		return true;
	}
	if (!path.found || path.isDir) { DOS_SetError(DOSERR_FILE_NOT_FOUND); return false; }
	return DOS_UnlinkFile(path.ShortDos().c_str());
}

static bool LFN_Rename(const char* oldname, const char* newname) {
	LFN_Path from, to;
	if (!LFN_Resolve(oldname, from)) return false;
	if (from.root || !from.found) { DOS_SetError(DOSERR_FILE_NOT_FOUND); return false; }
	if (!LFN_Resolve(newname, to)) return false;
	if (from.drive != to.drive) { DOS_SetError(DOSERR_NOT_SAME_DEVICE); return false; }
	if (to.root) { DOS_SetError(DOSERR_ACCESS_DENIED); return false; }
	bool same = to.found && to.parent_short == from.parent_short && to.last_short == from.last_short;
	if (to.found && !same) { DOS_SetError(DOSERR_ACCESS_DENIED); return false; }
	if (same && to.last == from.last_long) return true;      // nothing to do
	if (!same && !LFN_NeedsHost(to)) {
		return DOS_Rename(from.ShortDos().c_str(), to.ShortDos().c_str());
	}
	// to a long name, or another case of the same one: on the host
	localDrive* ld = LFN_Local(from.drive);
	if (!ld || !LFN_ValidLongName(to.last) || (ld->isRemote() && ld->isRemovable())) {
		DOS_SetError(DOSERR_ACCESS_DENIED);
		return false;
	}
	std::string src = LFN_HostExpanded(ld, from.Short());
	std::string dir = LFN_HostExpanded(ld, to.parent_short);
	if (dir.empty() || dir[dir.size() - 1] != CROSS_FILESPLIT) dir += CROSS_FILESPLIT;
	std::string dst = dir + to.last;
	if (rename(src.c_str(), dst.c_str()) != 0) {
		DOS_SetError(DOSERR_ACCESS_DENIED);
		return false;
	}
	ld->dirCache.CacheOut(LFN_HostPath(ld, from.Short()).c_str(), true);
	ld->dirCache.CacheOut(LFN_HostPath(ld, LFN_Join(to.parent_short, to.last)).c_str(), true);
	return true;
}

static bool LFN_Attributes(const char* name, Bit8u action) {
	LFN_Path path;
	if (!LFN_Resolve(name, path)) return false;
	if (path.root) {
		if (action == 0) { reg_cx = DOS_ATTR_DIRECTORY; return true; }
		DOS_SetError(DOSERR_ACCESS_DENIED);
		return false;
	}
	if (!path.found) { DOS_SetError(DOSERR_FILE_NOT_FOUND); return false; }
	std::string full = path.ShortDos();
	switch (action) {
	case 0: {                               // get attributes
		Bit16u attr = 0;
		if (!DOS_GetFileAttr(full.c_str(), &attr)) return false;
		reg_cx = attr;
		return true;
	}
	case 1:                                 // set attributes (DOSBox keeps none)
		return DOS_SetFileAttr(full.c_str(), reg_cx);
	case 3: case 5: case 7:                 // set a time: not kept either
		return true;
	case 2: case 4: case 6: case 8: {       // physical size, or a time
		LFN_FillInfo(path.drive, path.parent_short, path.info);
		if (action == 2) {
			reg_ax = (Bit16u)path.info.size;
			reg_dx = (Bit16u)(path.info.size >> 16);
		} else {
			reg_di = path.info.date;
			if (action != 6) reg_cx = path.info.time;
			if (action == 8) reg_si = 0;
		}
		return true;
	}
	}
	DOS_SetError(DOSERR_FUNCTION_NUMBER_INVALID);
	return false;
}

static bool LFN_ExtendedOpen(const char* name, Bit16u mode, Bit16u attr, Bit16u action, Bit16u& handle, Bit16u& taken) {
	// devices (NUL, CON, ...): as DOS opens them
	if (DOS_FindDevice(name) != DOS_DEVICES)
		return DOS_OpenFileExtended(name, mode, attr, action, &handle, &taken);
	LFN_Path path;
	if (!LFN_Resolve(name, path)) return false;
	if (path.root || (path.found && path.isDir)) { DOS_SetError(DOSERR_ACCESS_DENIED); return false; }
	if (path.found || !LFN_NeedsHost(path))
		return DOS_OpenFileExtended(path.ShortDos().c_str(), mode, attr, action, &handle, &taken);
	// a new long name
	if ((action & 0xf0) == 0) { DOS_SetError(DOSERR_FILE_NOT_FOUND); return false; }
	if (((action & 0x0f) > 2) || ((action & 0xf0) > 0x10)) { DOS_SetError(DOSERR_FUNCTION_NUMBER_INVALID); return false; }
	if (!LFN_HostCreate(path, false)) return false;
	if (!DOS_OpenFile(path.ShortDos().c_str(), (Bit8u)(mode & 0xff), &handle)) return false;
	taken = 2;
	return true;
}

/* 7160h: the full path, 8.3 (CL=1) or long (CL=0, 2) */
static bool LFN_TrueName(const char* name, Bit8u form, std::string& result) {
	LFN_Path path;
	if (!LFN_Resolve(name, path, true)) return false;
	std::string head = std::string(1, (char)('A' + path.drive)) + ":\\";
	if (form == 1) {
		if (!path.found && !LFN_IsPlain83(path.last.c_str()) && !LFN_HasWild(path.last.c_str())) {
			std::string up = path.last;
			upcase(up);
			if (!LFN_IsPlain83(up.c_str())) { DOS_SetError(DOSERR_FILE_NOT_FOUND); return false; }
			result = head + LFN_Join(path.parent_short, up);
			return true;
		}
		std::string s = path.Short();
		if (!path.found) upcase(s);
		result = head + s;
	} else {
		result = head + path.Long();
	}
	if (result.size() >= LFN_PATH) { DOS_SetError(DOSERR_PATH_NOT_FOUND); return false; }
	return true;
}

/* 71A8h: an 8.3 name made from a long one (no ~N: that's the caller's) */
static void LFN_GenerateShort(const char* longname, bool fcb, char* out) {
	std::string base, ext;
	const char* dot = strrchr(longname, '.');
	if (dot == longname) dot = 0;
	for (const char* p = longname; *p && p != dot; p++) {
		unsigned char c = (unsigned char)toupper((unsigned char)*p);
		if (c == ' ' || c == '.') continue;
		if (strchr("+,;=[]", c)) c = '_';
		if (base.size() < 8) base += (char)c;
	}
	if (dot) for (const char* p = dot + 1; *p; p++) {
		unsigned char c = (unsigned char)toupper((unsigned char)*p);
		if (c == ' ' || c == '.') continue;
		if (strchr("+,;=[]", c)) c = '_';
		if (ext.size() < 3) ext += (char)c;
	}
	if (fcb) {
		memset(out, ' ', 11);
		memcpy(out, base.c_str(), base.size());
		memcpy(out + 8, ext.c_str(), ext.size());
		out[11] = 0;
	} else {
		strcpy(out, base.c_str());
		if (!ext.empty()) { strcat(out, "."); strcat(out, ext.c_str()); }
	}
}

static void LFN_Fail(void) {
	reg_ax = dos.errorcode;
	CALLBACK_SCF(true);
}

static void LFN_OK(void) {
	CALLBACK_SCF(false);
}

/* INT 21h AH=71h. Returns false for what isn't handled here (AX=7100h). */
bool DOS_LFN_Handler(void) {
	if (!LFN_Active()) return false;
	char name1[LFN_PATH + 1];
	char name2[LFN_PATH + 1];
	switch (reg_al) {
	case 0x0d:                              /* reset drive */
		LFN_OK();
		return true;
	case 0x39:                              /* make directory */
		MEM_StrCopy(SegPhys(ds) + reg_dx, name1, LFN_PATH);
		if (LFN_MakeDir(name1)) LFN_OK(); else LFN_Fail();
		return true;
	case 0x3a:                              /* remove directory */
		MEM_StrCopy(SegPhys(ds) + reg_dx, name1, LFN_PATH);
		if (LFN_RemoveDir(name1)) LFN_OK(); else LFN_Fail();
		return true;
	case 0x3b:                              /* change directory */
		MEM_StrCopy(SegPhys(ds) + reg_dx, name1, LFN_PATH);
		if (LFN_ChangeDir(name1)) LFN_OK(); else LFN_Fail();
		return true;
	case 0x41:                              /* delete file */
		MEM_StrCopy(SegPhys(ds) + reg_dx, name1, LFN_PATH);
		if (LFN_Unlink(name1, reg_si == 1, reg_cl, reg_ch)) LFN_OK(); else LFN_Fail();
		return true;
	case 0x43:                              /* attributes, size, times */
		MEM_StrCopy(SegPhys(ds) + reg_dx, name1, LFN_PATH);
		if (LFN_Attributes(name1, reg_bl)) LFN_OK(); else LFN_Fail();
		return true;
	case 0x47: {                            /* current directory */
		Bit8u drive = reg_dl ? (Bit8u)(reg_dl - 1) : DOS_GetDefaultDrive();
		if (drive >= DOS_DRIVES || !Drives[drive]) {
			DOS_SetError(DOSERR_INVALID_DRIVE);
			LFN_Fail();
			return true;
		}
		std::string dir = LFN_LongCurDir(drive).substr(0, LFN_PATH - 4);
		MEM_BlockWrite(SegPhys(ds) + reg_si, dir.c_str(), dir.size() + 1);
		reg_ax = 0x0100;
		LFN_OK();
		return true;
	}
	case 0x4e: {                            /* find first */
		MEM_StrCopy(SegPhys(ds) + reg_dx, name1, LFN_PATH);
		Bit16u handle;
		if (LFN_FindFirst(name1, reg_cl, reg_ch, SegPhys(es) + reg_di, reg_si == 1, handle)) {
			reg_ax = handle;
			reg_cx = 0;
			LFN_OK();
		} else LFN_Fail();
		return true;
	}
	case 0x4f:                              /* find next */
		if (LFN_FindNext(reg_bx, SegPhys(es) + reg_di, reg_si == 1)) {
			reg_cx = 0;
			LFN_OK();
		} else LFN_Fail();
		return true;
	case 0xa1:                              /* find close */
		if (LFN_FindClose(reg_bx)) LFN_OK(); else LFN_Fail();
		return true;
	case 0x56:                              /* rename */
		MEM_StrCopy(SegPhys(ds) + reg_dx, name1, LFN_PATH);
		MEM_StrCopy(SegPhys(es) + reg_di, name2, LFN_PATH);
		if (LFN_Rename(name1, name2)) LFN_OK(); else LFN_Fail();
		return true;
	case 0x60: {                            /* true name */
		MEM_StrCopy(SegPhys(ds) + reg_si, name1, LFN_PATH);
		std::string result;
		if (reg_cl > 2) { DOS_SetError(DOSERR_FUNCTION_NUMBER_INVALID); LFN_Fail(); return true; }
		if (LFN_TrueName(name1, reg_cl, result)) {
			MEM_BlockWrite(SegPhys(es) + reg_di, result.c_str(), result.size() + 1);
			LFN_OK();
		} else LFN_Fail();
		return true;
	}
	case 0x6c: {                            /* extended open / create */
		MEM_StrCopy(SegPhys(ds) + reg_si, name1, LFN_PATH);
		Bit16u handle = 0, taken = 0;
		if (LFN_ExtendedOpen(name1, reg_bx, reg_cx, reg_dx, handle, taken)) {
			reg_ax = handle;
			reg_cx = taken;
			LFN_OK();
		} else LFN_Fail();
		return true;
	}
	case 0xa0: {                            /* volume information */
		MEM_StrCopy(SegPhys(ds) + reg_dx, name1, LFN_PATH);
		Bit8u drive = DOS_GetDefaultDrive();
		if (name1[0] && name1[1] == ':') drive = (Bit8u)((name1[0] | 0x20) - 'a');
		if (drive >= DOS_DRIVES || !Drives[drive]) {
			DOS_SetError(DOSERR_INVALID_DRIVE);
			LFN_Fail();
			return true;
		}
		if (reg_cx >= 4) MEM_BlockWrite(SegPhys(es) + reg_di, "FAT", 4);
		reg_bx = 0x4002;                    // long names, case kept (not unicode)
		reg_cx = 255;                       // longest name
		reg_dx = LFN_PATH;                  // longest path
		reg_ax = 0;
		LFN_OK();
		return true;
	}
	case 0xa6: {                            /* file information by handle */
		Bit8u handle = RealHandle(reg_bx);
		if (handle >= DOS_FILES || !Files[handle] || !Files[handle]->IsOpen()) {
			DOS_SetError(DOSERR_INVALID_HANDLE);
			LFN_Fail();
			return true;
		}
		Bit16u time = 0, date = 0x21;
		DOS_GetFileDate(reg_bx, &time, &date);
		Bit32u cur = 0, end = 0;
		Files[handle]->Seek(&cur, DOS_SEEK_CUR);
		Files[handle]->Seek(&end, DOS_SEEK_END);
		Files[handle]->Seek(&cur, DOS_SEEK_SET);
		PhysPt b = SegPhys(ds) + reg_dx;
		Bit8u zero[52];
		memset(zero, 0, sizeof zero);
		MEM_BlockWrite(b, zero, sizeof zero);
		Bit64u ft = LFN_DosToFileTime(date, time);
		mem_writed(b + 0x00, DOS_ATTR_ARCHIVE);
		LFN_WriteQword(b + 0x04, ft);
		LFN_WriteQword(b + 0x0c, ft);
		LFN_WriteQword(b + 0x14, ft);
		mem_writed(b + 0x1c, 0x4f4c5442 + Files[handle]->GetDrive());   // volume serial
		mem_writed(b + 0x20, 0);
		mem_writed(b + 0x24, end);
		mem_writed(b + 0x28, 1);            // links
		mem_writed(b + 0x30, handle);       // a file id
		LFN_OK();
		return true;
	}
	case 0xa7:                              /* file time <-> DOS time */
		if (reg_bl == 0) {
			PhysPt b = SegPhys(ds) + reg_si;
			Bit64u ft = (Bit64u)mem_readd(b) | ((Bit64u)mem_readd(b + 4) << 32);
			Bit16u date, time; Bit8u centis;
			LFN_FileTimeToDos(ft, date, time, centis);
			reg_cx = time; reg_dx = date; reg_bh = centis;
			LFN_OK();
		} else if (reg_bl == 1) {
			Bit8u centis = reg_bh > 199 ? 199 : reg_bh;
			LFN_WriteQword(SegPhys(es) + reg_di, LFN_DosToFileTime(reg_dx, reg_cx, centis));
			LFN_OK();
		} else {
			DOS_SetError(DOSERR_FUNCTION_NUMBER_INVALID);
			LFN_Fail();
		}
		return true;
	case 0xa8: {                            /* generate short name */
		MEM_StrCopy(SegPhys(ds) + reg_si, name1, LFN_PATH);
		char out[16];
		LFN_GenerateShort(name1, reg_dh == 0, out);
		MEM_BlockWrite(SegPhys(es) + reg_di, out, strlen(out) + 1);
		LFN_OK();
		return true;
	}
	}
	return false;                           /* 7142h, 71A9h, 71AAh, ...: not supported */
}

/* For DOSBox's shell: a long or mixed path to X:\8.3 */
bool DOS_LFN_ToShort(const char* name, char* out, size_t size) {
	if (!LFN_Active()) return false;
	LFN_Path path;
	Bit16u err = dos.errorcode;
	bool ok = LFN_Resolve(name, path) && path.found;
	dos.errorcode = err;
	if (!ok) return false;
	std::string s = path.ShortDos();
	if (s.size() >= size) return false;
	strcpy(out, s.c_str());
	return true;
}

/* For DOSBox's shell: the 8.3 and long names of an 8.3 directory's
   entries (local drives) */
bool DOS_LFN_LongNames(Bit8u drive, const char* shortdir, std::vector<std::pair<std::string, std::string> >& out) {
	out.clear();
	if (!LFN_Active() || !LFN_Local(drive)) return false;
	std::vector<LFN_Entry> list;
	Bit16u err = dos.errorcode;
	bool ok = LFN_ListDir(drive, shortdir ? shortdir : "", list);
	dos.errorcode = err;
	if (!ok) return false;
	for (size_t i = 0; i < list.size(); i++)
		if (list[i].shortname != list[i].longname)
			out.push_back(std::make_pair(list[i].shortname, list[i].longname));
	return true;
}

/* For DOSBox's shell (MKDIR, RMDIR, REN, DEL, COPY): the same as the
   INT 21h calls, on long or 8.3 names */
bool DOS_LFN_Active(void) {
	return LFN_Active();
}

bool DOS_LFN_MakeDir(const char* name) {
	return LFN_MakeDir(name);
}

bool DOS_LFN_RemoveDir(const char* name) {
	return LFN_RemoveDir(name);
}

bool DOS_LFN_Rename(const char* oldname, const char* newname) {
	return LFN_Rename(oldname, newname);
}

bool DOS_LFN_Delete(const char* name) {
	return LFN_Unlink(name, true, 0xff, 0);
}

/* A file to write: X:\8.3 of it, made (empty) on the host first when its
   name is a new long one */
bool DOS_LFN_PrepareCreate(const char* name, char* out, size_t size) {
	LFN_Path path;
	if (!LFN_Resolve(name, path)) return false;
	if (path.root || (path.found && path.isDir)) { DOS_SetError(DOSERR_ACCESS_DENIED); return false; }
	if (!path.found && LFN_NeedsHost(path) && !LFN_HostCreate(path, false)) return false;
	std::string s = path.ShortDos();
	if (s.size() >= size) { DOS_SetError(DOSERR_PATH_NOT_FOUND); return false; }
	strcpy(out, s.c_str());
	return true;
}
