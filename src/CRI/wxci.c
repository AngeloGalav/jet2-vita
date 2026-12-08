// CompileFlags: /O2 /Gy
/* CRI wxCi: wxci.obj of the CRI ADX library (file reads through the Xbox
   file API). A handle is a 0x150 byte slot of a table of 40 at 0x273780; a
   request reads nsct sectors of secsize bytes either with overlapped I/O or,
   when wxci_rdmode is set, with a blocking read. Errors go through the
   registered error function. Written from the disassembly; messages carry
   the original error codes. */
#include <xtl.h>
#include "cri.h"

typedef __int64 Sint64;

typedef struct {
	Uint8 used;
	Sint8 stat;
	Sint8 pad_0x02[2];
	void *buf;
	Sint32 unused_0x08;
	Sint32 secsize;
	Sint32 size;
	Sint32 nsect;
	Sint32 pos;
	Sint32 lastbytes;
	Sint32 nreq;
	char name[256];
	Sint32 incache;
	HANDLE hfile;
	OVERLAPPED ov;
	Sint32 off;
	Sint32 len;
	Sint32 started;
	Sint32 busy;
} WXCI;

extern WXCI wxci_obj[40];
extern char wxci_buf[256];
extern char wxci_err_str[256];
extern Sint64 wxci_ticksPerMs;
extern void (*wxg_ci_err_func)();
extern void *wxg_ci_err_obj;
extern Sint32 wxci_rdmode;
extern Sint32 (*wxci_get_fsize)(const char *fname);
extern HANDLE (*wxci_get_finfo)(const char *fname, Sint32 *size);
extern Sint32 wxci_svrflg;
extern void *wxci_vtable[26];
extern void __stdcall wxci_trans_comp(DWORD status, DWORD nbytes, OVERLAPPED *ov);

extern Sint32 wxCrsForceUnlock(void);
extern void wxCrsRestoreLock(Sint32 level);
extern void wxCrsLock(void);
extern void wxCrsUnlock(void);
extern void HostLogLine(const char *line);   // host/log.cpp

extern void *memset(void *, int, unsigned int);
#pragma intrinsic(memset)

static const char *const volatile wxci_build = "\nWXCI/XB Ver.1.15 Build:Dec 10 2001 17:51:36\n";

// Address: 0x00140110
// Status: matching
void cvfssetbuf(char *s)
{
	if (s == 0) {
		wxci_buf[0] = 0;
		return;
	}
	lstrcpyA(wxci_buf, s);
}

// Address: 0x00140130
// Symbol: _wxci_wait
// Status: matching
// Busy-waits until the performance counter has advanced past the limit.
void wxci_wait(void)
{
	Sint32 level;
	Sint64 t0;
	Sint64 t1;
	level = wxCrsForceUnlock();
	QueryPerformanceCounter((LARGE_INTEGER *)&t0);
	do {
		level += wxCrsForceUnlock();
		QueryPerformanceCounter((LARGE_INTEGER *)&t1);
	} while (t1 - t0 <= wxci_ticksPerMs);
	wxCrsRestoreLock(level);
}

// Address: 0x00140190
// Status: matching
void wxci_call_errfn(void *code, const char *msg)
{
	if (wxg_ci_err_func != 0)
		wxg_ci_err_func(wxg_ci_err_obj, msg, code);
}

// Address: 0x001401B0
// Status: matching
// Overlapped read completion routine; the handle rides in OVERLAPPED.hEvent.
void __stdcall wxci_trans_comp(DWORD status, DWORD nbytes, OVERLAPPED *ov)
{
	WXCI *h = (WXCI *)ov->hEvent;
	if (nbytes == 0) {
		if (wxg_ci_err_func != 0)
			wxg_ci_err_func(wxg_ci_err_obj, "E0109251:read error occurs.", 0);
		h->stat = 3;
	}
	h->busy = 0;
}

// Address: 0x001401F0
// Status: matching
// Returns 1 while any open handle has stat 2 or a read in
// flight. The slot pointer h is what anchors the strength-reduced cursor on
// busy and keeps 2 in dl; indexing the table directly anchors it on stat.
Sint32 wxci_is_requested(void)
{
	WXCI *h;
	Sint32 i;
	for (i = 0; i < 40; i++) {
		h = &wxci_obj[i];
		if (h->used == 1 && (h->stat == 2 || h->busy == 1))
			return 1;
	}
	return 0;
}

// Address: 0x00140230
// Status: matching
void wxCiEntryErrFunc(void (*func)(), void *obj)
{
	wxg_ci_err_func = func;
	wxg_ci_err_obj = obj;
}

// Address: 0x00140250
// Status: matching
WXCI *wxci_alloc(void)
{
	WXCI *found = 0;
	Sint32 i;
	for (i = 0; i < 40; i++) {
		if (wxci_obj[i].used == 0) {
			found = &wxci_obj[i];
			break;
		}
	}
	return found;
}

// Address: 0x00140290
// Status: matching
void wxci_reset_hn(WXCI *h)
{
	h->nsect = (h->size + 0x7ff) / 0x800;
	h->secsize = 0x800;
	h->pos = 0;
	h->buf = 0;
	h->nreq = 0;
	h->lastbytes = 0;
	h->stat = 0;
	h->used = 1;
	h->started = 0;
	h->busy = 0;
	memset(&h->ov, 0, sizeof(OVERLAPPED));
	h->ov.hEvent = h;
}

// Address: 0x001402F0
// Status: matching
// Clamps the position to [0, nsect] in two conditional assignments on the
// field (min/max style); through a local the first store was dropped.
Sint32 wxCiSeek(WXCI *h, Sint32 off, Sint32 mode)
{
	if (h == 0) {
		if (wxg_ci_err_func != 0)
			wxg_ci_err_func(wxg_ci_err_obj, "E0092912:handl is null.", h);
		return 0;
	}
	wxCrsLock();
	if (mode == 0)
		h->pos = off;
	else if (mode == 2)
		h->pos = h->nsect + off;
	else if (mode == 1)
		h->pos += off;
	h->pos = (h->pos < h->nsect) ? h->pos : h->nsect;
	h->pos = (h->pos <= 0) ? 0 : h->pos;
	wxCrsUnlock();
	return h->pos;
}

// Address: 0x00140380
// Status: matching
Sint32 wxCiTell(WXCI *h)
{
	if (h == 0) {
		if (wxg_ci_err_func != 0)
			wxg_ci_err_func(wxg_ci_err_obj, "E0092912:handl is null.", 0);
		return 0;
	}
	return h->pos;
}

// Address: 0x001403B0
// Status: matching
// The offset is computed before the byte count (the other order swaps their
// registers, ebp and edi).
Sint32 wxCiReqRd(WXCI *h, Sint32 nsct, void *buf)
{
	Sint32 n;
	Sint32 c;
	Sint32 pos;
	Sint32 off;
	Sint32 bytes;
	if (h == 0) {
		if (wxg_ci_err_func != 0)
			wxg_ci_err_func(wxg_ci_err_obj, "E0092912:handl is null.", h);
		return 0;
	}
	if (nsct < 0) {
		if (wxg_ci_err_func != 0)
			wxg_ci_err_func(wxg_ci_err_obj, "E0092913:nsct < 0.(wxCiReqRd)", h);
		return 0;
	}
	if (buf == 0) {
		if (wxg_ci_err_func != 0)
			wxg_ci_err_func(wxg_ci_err_obj, "E0092914:buf is null.(wxCiReqRd)", h);
		return 0;
	}
	if (nsct == 0) {
		h->stat = 1;
		return 0;
	}
	wxCrsLock();
	if (wxci_is_requested() == 1) {
		wxCrsUnlock();
		return 0;
	}
	h->buf = buf;
	pos = h->pos;
	n = h->nsect - pos;
	h->lastbytes = 0;
	if (nsct < n)
		n = nsct;
	h->nreq = n;
	c = n;
	if (n >= 0x200)
		c = 0x200;
	off = h->secsize * pos;
	bytes = h->secsize * c;
	h->nreq = c;
	if (bytes == 0) {
		h->stat = 1;
		wxCrsUnlock();
		return 0;
	}
	h->off = off;
	h->len = bytes;
	h->stat = 2;
	h->started = 1;
	h->busy = 0;
	wxCrsUnlock();
	if (wxci_rdmode == 0) {
		if (bytes % 0x800 != 0 || bytes < 0) {
			wxci_call_errfn(0, "E0109151:illegal read size.");
			return 0;
		}
		if (off % 0x800 != 0) {
			wxci_call_errfn(0, "E0109152:illegal seek position.");
			return 0;
		}
		if (((size_t)buf & 3) != 0) {
			wxci_call_errfn(0, "E0109153:illegal buffer alignment.");
			return 0;
		}
	}
	return h->nreq;
}

// Address: 0x00140540
// Status: matching
void wxci_wait_trans_comp(WXCI *h)
{
	Sint32 i;
	for (i = 0; i < 25000; i++) {
		if (h->busy == 0)
			return;
		if (wxci_rdmode == 0)
			SleepEx(0, 1);
		else
			h->busy = 0;
		wxci_wait();
	}
	if (wxg_ci_err_func != 0)
		wxg_ci_err_func(wxg_ci_err_obj, "E0109232:Timeout. (Waiting for transmission)", 0);
}

// Address: 0x001405B0
// Status: matching
Sint32 wxCiGetStat(WXCI *h)
{
	if (h == 0) {
		if (wxg_ci_err_func != 0)
			wxg_ci_err_func(wxg_ci_err_obj, "E0092912:handl is null.", 0);
		return 0;
	}
	return h->stat;
}

// Address: 0x001405E0
// Status: matching
Sint32 wxCiGetSctLen(WXCI *h)
{
	if (h == 0) {
		if (wxg_ci_err_func != 0)
			wxg_ci_err_func(wxg_ci_err_obj, "E0040301:handl is null.", 0);
		return 0;
	}
	return h->secsize;
}

// Address: 0x00140610
// Status: matching
void wxCiSetSctLen(WXCI *h, Sint32 size)
{
	Sint32 old;
	Sint32 bytes;
	if (h == 0) {
		if (wxg_ci_err_func != 0)
			wxg_ci_err_func(wxg_ci_err_obj, "E0040302:handl is null.", h);
		return;
	}
	if (h->secsize % 32 != 0) {
		if (wxg_ci_err_func != 0)
			wxg_ci_err_func(wxg_ci_err_obj, "E0040303:invalidate size.", 0);
		return;
	}
	old = h->secsize;
	bytes = h->pos * old;
	h->secsize = size;
	h->nsect = (h->size + size - 1) / size;
	h->pos = bytes / size;
	h->lastbytes = h->nreq * size;
}

// Address: 0x001406A0
// Status: matching
Sint32 wxCiGetNumTr(WXCI *h)
{
	if (h == 0) {
		if (wxg_ci_err_func != 0)
			wxg_ci_err_func(wxg_ci_err_obj, "E0092912:handl is null.", 0);
		return 0;
	}
	return h->lastbytes;
}

// Address: 0x001406D0
// Status: matching
HANDLE wxCiOpen_child(const char *fname)
{
	Sint32 level;
	HANDLE hf;
	level = wxCrsForceUnlock();
	if (wxci_rdmode == 0)
		hf = CreateFile(fname, 0x80000000, 1, 0, 3, 0x70000000, 0);
	else
		hf = CreateFile(fname, 0x80000000, 1, 0, 3, 0x10000000, 0);
	if (hf == (HANDLE)-1) {
		// Port: the lock is taken back here too (above, it was left released) and the file named in the log
		wxCrsRestoreLock(level);
		wsprintf(wxci_err_str, "E0092911:can not open '%s'.(wxCiOpen)", fname);
		HostLogLine(wxci_err_str);
		if (wxg_ci_err_func != 0)
			wxg_ci_err_func(wxg_ci_err_obj, wxci_err_str, 0);
		return 0;
	}
	wxCrsRestoreLock(level);
	return hf;
}

// Address: 0x00140760
// Status: matching
Uint32 wxci_filesize_lower(const char *fname)
{
	Sint32 level;
	HANDLE hf;
	WIN32_FIND_DATA fd;
	Uint32 size;
	level = wxCrsForceUnlock();
	hf = FindFirstFile(fname, &fd);
	if (hf == (HANDLE)-1) {
		// Port: as in the open above
		wxCrsRestoreLock(level);
		wsprintf(wxci_err_str, "E0040201:can not open '%s'.(wxCiGetFileSize)", fname);
		HostLogLine(wxci_err_str);
		if (wxg_ci_err_func != 0)
			wxg_ci_err_func(wxg_ci_err_obj, wxci_err_str, 0);
		return 0;
	}
	CloseHandle(hf);
	size = fd.nFileSizeLow;
	wxCrsRestoreLock(level);
	return size;
}

// Address: 0x001407E0
// Status: matching
Sint32 wxci_start_trans(WXCI *h)
{
	Sint32 r;
	DWORD nread;
	wxCrsLock();
	h->started = 0;
	h->busy = 1;
	wxCrsUnlock();
	if (wxci_rdmode == 0) {
		h->ov.Offset = h->off;
		r = ReadFileEx(h->hfile, h->buf, h->len, &h->ov, wxci_trans_comp);
	} else {
		SetFilePointer(h->hfile, h->off, 0, 0);
		r = ReadFile(h->hfile, h->buf, h->len, &nread, 0);
		if (r == 0 && wxg_ci_err_func != 0)
			wxg_ci_err_func(wxg_ci_err_obj, "E0111262:read error occurs.", r);
	}
	if (r == 0) {
		wxCrsLock();
		h->started = 1;
		h->busy = 0;
		wxCrsUnlock();
	}
	return r;
}

// Address: 0x001408C0
// Status: matching
Sint32 wxci_getfilesize32(const char *fname)
{
	Sint32 r;
	if (wxci_get_fsize != 0) {
		r = wxci_get_fsize(fname);
		if (r >= 0)
			return r;
		wsprintf(wxci_err_str, "E0109261:'%s' is not in cache.(wxCiGetFileSize)", fname);
		if (wxg_ci_err_func != 0)
			wxg_ci_err_func(wxg_ci_err_obj, wxci_err_str, 0);
	}
	return wxci_filesize_lower(fname);
}

// Address: 0x00140920
// Status: matching
Sint32 wxCiGetFileSize(const char *fname)
{
	char path[256];
	if (fname == 0) {
		if (wxg_ci_err_func != 0)
			wxg_ci_err_func(wxg_ci_err_obj, "E0092901:fname is null.(wxCiGetFileSize)", fname);
		return 0;
	}
	lstrcpyA(path, wxci_buf);
	lstrcatA(path, fname);
	return wxci_getfilesize32(path);
}

// Address: 0x00140990
// Symbol: _wxCiOpen
// Status: matching
WXCI *wxCiOpen(const char *fname, Sint32 unused, Sint32 rw)
{
	char path[256];
	Sint32 size;
	WXCI *h;
	HANDLE hf;
	if (fname == 0) {
		if (wxg_ci_err_func != 0)
			wxg_ci_err_func(wxg_ci_err_obj, "E0092908:fname is null.(wxCiOpen)", fname);
		return 0;
	}
	if (rw != 0) {
		if (wxg_ci_err_func != 0)
			wxg_ci_err_func(wxg_ci_err_obj, "E0092909:rw is illigal.(wxCiOpen)", 0);
		return 0;
	}
	h = wxci_alloc();
	if (h == 0) {
		if (wxg_ci_err_func != 0)
			wxg_ci_err_func(wxg_ci_err_obj, "E0092910:not enough handle resource.(wxCiOpen)", h);
		return 0;
	}
	lstrcpyA(path, wxci_buf);
	lstrcatA(path, fname);
	lstrcpyA(h->name, path);
	if (wxci_get_finfo != 0) {
		hf = wxci_get_finfo(path, &size);
		if (hf == 0) {
			wsprintf(wxci_err_str, "E0109141:'%s' is not in cache.(wxCiOpen)", path);
			wxci_call_errfn(hf, wxci_err_str);
		} else {
			h->incache = 1;
			goto opened;
		}
	}
	hf = wxCiOpen_child(path);
	size = wxci_getfilesize32(h->name);
	if (hf == 0) {
		memset(h, 0, sizeof(WXCI));
		return 0;
	}
opened:
	h->hfile = hf;
	h->size = size;
	wxci_reset_hn(h);
	return h;
}

// Address: 0x00140AF0
// Status: matching
void wxCiStopTr(WXCI *h)
{
	if (h == 0) {
		if (wxg_ci_err_func != 0)
			wxg_ci_err_func(wxg_ci_err_obj, "E0092912:handl is null.", h);
		return;
	}
	if (h->stat == 0)
		return;
	if (h->stat == 2)
		wxci_wait_trans_comp(h);
	wxCrsLock();
	h->started = 0;
	h->busy = 0;
	h->stat = 0;
	wxCrsUnlock();
}

// Address: 0x00140B50
// Status: matching
void *wxCiGetInterface(void)
{
	(void)wxci_build;
	memset(wxci_buf, 0, sizeof(wxci_buf));
	QueryPerformanceFrequency((LARGE_INTEGER *)&wxci_ticksPerMs);
	wxci_ticksPerMs = wxci_ticksPerMs / 1000;
	return wxci_vtable;
}

// Address: 0x00140BA0
// Status: matching
void wxCiExecHndl(WXCI *h)
{
	wxCrsLock();
	if (wxci_svrflg != 0) {
		wxCrsUnlock();
		return;
	}
	wxci_svrflg = 1;
	wxCrsUnlock();
	if (h->stat == 2) {
		if (h->started == 1)
			wxci_start_trans(h);
		if (h->busy == 1) {
			if (wxci_rdmode == 0)
				SleepEx(0, 1);
			else
				h->busy = 0;
			if (h->busy == 0) {
				h->lastbytes = h->secsize * h->nreq;
				h->pos += h->nreq;
				h->stat = 1;
			}
		}
	}
	wxci_svrflg = 0;
}

// Address: 0x00140C30
// Status: matching
void wxCiExecServer(void)
{
	Sint32 i;
	for (i = 0; i < 40; i++) {
		if (wxci_obj[i].used != 0)
			wxCiExecHndl(&wxci_obj[i]);
	}
}

// Address: 0x00140C60
// Status: matching
void wxCiClose(WXCI *h)
{
	HANDLE hf;
	Sint32 level;
	if (h == 0)
		return;
	wxCiStopTr(h);
	if (h->incache == 0) {
		hf = h->hfile;
		if (hf != 0) {
			level = wxCrsForceUnlock();
			CloseHandle(hf);
			wxCrsRestoreLock(level);
		}
	}
	if (h->used == 1) {
		h->used = 0;
		memset(h, 0, sizeof(WXCI));
	}
}











extern unsigned char wxci_tmp_MAYBE[0x40];




// Address: 0x0022DB98
// Layout: stand-in (a table of void pointers cast from functions where the device interface struct belongs)
void *wxci_vtable[26] = {
	(void *)wxCiExecServer, (void *)wxCiEntryErrFunc, (void *)wxCiGetFileSize, 0,
	(void *)wxCiOpen, (void *)wxCiClose, (void *)wxCiSeek, (void *)wxCiTell,
	(void *)wxCiReqRd, 0, (void *)wxCiStopTr, (void *)wxCiGetStat,
	(void *)wxCiGetSctLen, (void *)wxCiSetSctLen, (void *)wxCiGetNumTr, 0,
	0, 0, 0, 0,
	0, 0, 0, 0,
	0, 0
};

// Address: 0x002615C0
Sint32 wxci_rdmode = 0;

// Address: 0x002615C4
void (*wxg_ci_err_func)() = {0};

// Address: 0x002615C8
void * wxg_ci_err_obj = 0;

// Address: 0x002615CC
HANDLE (*wxci_get_hndl)(const char *fname) = {0};

// Address: 0x002615D0
Sint32 (*wxci_get_fsize)(const char *fname) = {0};

// Address: 0x002615D4
HANDLE (*wxci_get_finfo)(const char *fname, Sint32 *size) = {0};

// Address: 0x002615D8
Sint32 wxci_svrflg = 0;
