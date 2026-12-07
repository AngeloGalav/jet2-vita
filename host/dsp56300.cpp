// The DSP56300 interpreter of the global processor (dsp56300.h). The instruction encodings are those of
// Jet2Decomp/tools/dsp56k.py, whose tables reproduce the assembled firmware; only the forms the GP's programs use are
// decoded, and any other word is logged once and ends the call.
#include "dsp56300.h"
#include <string.h>
#include "host.h"

namespace {

enum Kind : uint8_t {
	K_BAD, K_PAR, K_NOP, K_RTS, K_INCDEC, K_ENDDO, K_ANDORI, K_ALUIMM, K_MPYI, K_LUA, K_LUAEA, K_IMMREG, K_REGREG,
	K_MOVEPIMM, K_MOVEPREG, K_MOVEPMEM, K_CMPU, K_SHIFTI, K_SHIFTR, K_LSHIFTI, K_DO, K_REP, K_JMP, K_JMPEA, K_BRA,
	K_BRBIT, K_JBIT, K_BITOP, K_MOVERN,
};

enum Move : uint8_t { M_NONE, M_IF, M_EAL, M_RR, M_IMM, M_MEM, M_AA, M_XY };

constexpr int CC_ALWAYS = 16;
constexpr uint32_t SENTINEL = 0xFFFFFF;  // the return address Call pushes

inline int32_t Sext24(uint32_t v) { return (int32_t)(v << 8) >> 8; }
inline int64_t Sext56(int64_t v) { return (int64_t)((uint64_t)v << 8) >> 8; }
inline int64_t Sext48(int64_t v) { return (int64_t)((uint64_t)v << 16) >> 16; }
inline int64_t FromReg(uint32_t v) { return (int64_t)Sext24(v) * (1LL << 24); }  // a 24-bit word in A1, A0 zero

const int XY_MODE[4] = { 4, 1, 2, 3 };
const int MPY_PAIRS[8][2] = { { 4, 4 }, { 6, 6 }, { 5, 4 }, { 7, 6 }, { 4, 7 }, { 6, 4 }, { 5, 6 }, { 7, 5 } };
const int SSS[8] = { -1, -1, 12, 13, 4, 6, 5, 7 };  // a1 b1 x0 y0 x1 y1
const int XD[4] = { 4, 5, 14, 15 }, YD[4] = { 6, 7, 14, 15 }, JJ[4] = { 4, 6, 5, 7 };

// SR bits
constexpr uint32_t C = 1, V = 2, Z = 4, N = 8, U = 16, E = 32, L = 64, LF = 1 << 15, SM = 1 << 20, RM = 1 << 21;

}  // namespace

Dsp56300::Dsp56300() { Reset(); }

void Dsp56300::Reset() {
	memset(x, 0, sizeof x);
	memset(y, 0, sizeof y);
	memset(p, 0, sizeof p);
	x0 = x1 = y0 = y1 = 0;
	acc[0] = acc[1] = 0;
	for (int i = 0; i < 8; i++) r[i] = n[i] = 0, m[i] = 0xFFFFFF;
	sr = 0xC00300;
	omr = sp = la = lc = vba = sc = sz = ep = 0;
	interrupts = 0;
	dmaNext = dmaStart = dmaControl = dmaConfig = 0;
	failed = false;
	CodeChanged();
}

void Dsp56300::CodeChanged() {
	memset(decoded, 0, sizeof decoded);
}

void Dsp56300::Unknown(uint32_t at, const char * why) {
	static int logged;
	if (logged++ < 8) HostLog("dsp: %s at p:$%04X (%06X)", why, at, at < PSIZE ? p[at] : 0);
	failed = true;
}

// ---------------------------------------------------------------- registers and memory

uint32_t Dsp56300::Limit(int64_t a) {
	// the accumulator read as a 24-bit word: scaled as the mode says, limited when it does not fit
	int scaling = sr >> 10 & 3;
	int64_t v = scaling == 1 ? a >> 1 : scaling == 2 ? a * 2 : a;
	if (Sext48(v) != v) {
		sr |= L;
		return v < 0 ? 0x800000 : 0x7FFFFF;
	}
	return (uint32_t)(v >> 24) & 0xFFFFFF;
}

uint32_t Dsp56300::ReadReg(int code) {
	if ((unsigned)(code - 8) >= 8 && code < 0x3B) return g[code];
	switch (code) {
	case 4: return x0;
	case 5: return x1;
	case 6: return y0;
	case 7: return y1;
	case 8: case 9: return (uint32_t)acc[code - 8] & 0xFFFFFF;
	case 10: case 11: return (uint32_t)Sext24((uint32_t)(acc[code - 10] >> 48) & 0xFF) & 0xFFFFFF;
	case 12: case 13: return (uint32_t)(acc[code - 12] >> 24) & 0xFFFFFF;
	case 14: case 15: return Limit(acc[code - 14]);
	case 0x2A: return ep;
	case 0x30: return vba;
	case 0x31: return sc;
	case 0x38: return sz;
	case 0x39: return sr;
	case 0x3A: return omr;
	case 0x3B: return sp;
	case 0x3C: {
		uint32_t v = ssh[sp & 15];
		sp = (sp - 1) & 15;
		return v;
	}
	case 0x3D: return ssl[sp & 15];
	case 0x3E: return la;
	case 0x3F: return lc;
	}
	if (code >= 0x10 && code < 0x18) return r[code & 7];
	if (code >= 0x18 && code < 0x20) return n[code & 7];
	if (code >= 0x20 && code < 0x28) return m[code & 7];
	Unknown(pc, "read of an unknown register");
	return 0;
}

void Dsp56300::WriteReg(int code, uint32_t v) {
	v &= 0xFFFFFF;
	if ((unsigned)(code - 8) >= 8 && code < 0x3B) { g[code] = v; return; }
	switch (code) {
	case 4: x0 = v; return;
	case 5: x1 = v; return;
	case 6: y0 = v; return;
	case 7: y1 = v; return;
	case 8: case 9: acc[code - 8] = (acc[code - 8] & ~0xFFFFFFLL) | v; return;
	case 10: case 11: acc[code - 10] = Sext56((acc[code - 10] & 0xFFFFFFFFFFFFLL) | (int64_t)(v & 0xFF) << 48); return;
	case 12: case 13: acc[code - 12] = Sext56((acc[code - 12] & ~(0xFFFFFFLL << 24)) | (int64_t)v << 24); return;
	case 14: case 15: acc[code - 14] = FromReg(v); return;
	case 0x2A: ep = v; return;
	case 0x30: vba = v; return;
	case 0x31: sc = v; return;
	case 0x38: sz = v; return;
	case 0x39: sr = v; return;
	case 0x3A: omr = v; return;
	case 0x3B: sp = v & 15; return;
	case 0x3C: sp = (sp + 1) & 15; ssh[sp] = v; return;
	case 0x3D: ssl[sp & 15] = v; return;
	case 0x3E: la = v; return;
	case 0x3F: lc = v; return;
	}
	if (code >= 0x10 && code < 0x18) { r[code & 7] = v; return; }
	if (code >= 0x18 && code < 0x20) { n[code & 7] = v; return; }
	if (code >= 0x20 && code < 0x28) { m[code & 7] = v; return; }
	Unknown(pc, "write of an unknown register");
}

uint32_t Dsp56300::ReadMem(int space, uint32_t addr) {
	if (space == 0) {
		if (addr < 0xC00) return x[addr];
		if (addr < 0x1000) return x[addr + 0x800];  // the mix bins, seen here too
		if (addr < XSIZE) return x[addr];
		if (addr >= 0xFFFF80) return ReadPeripheral(addr);
	} else if (space == 1) {
		if (addr < YSIZE) return y[addr];
	} else if (addr < PSIZE) {
		return p[addr];
	}
	Unknown(pc, "read outside memory");
	return 0;
}

void Dsp56300::WriteMem(int space, uint32_t addr, uint32_t v) {
	v &= 0xFFFFFF;
	if (space == 0) {
		if (addr < 0xC00) { x[addr] = v; return; }
		if (addr < 0x1000) { x[addr + 0x800] = v; return; }
		if (addr < XSIZE) { x[addr] = v; return; }
		if (addr >= 0xFFFF80) { WritePeripheral(addr, v); return; }
	} else if (space == 1) {
		if (addr < YSIZE) { y[addr] = v; return; }
	} else if (addr < PSIZE) {
		p[addr] = v;
		decoded[addr] = 0;
		if (addr) decoded[addr - 1] = 0;
		return;
	}
	Unknown(pc, "write outside memory");
}

uint32_t Dsp56300::ReadPeripheral(uint32_t addr) {
	switch (addr) {
	case 0xFFFFC5: return interrupts;
	case 0xFFFFD4: return dmaNext;
	case 0xFFFFD5: return dmaStart;
	case 0xFFFFD6: return dmaControl;
	case 0xFFFFD7: return dmaConfig;
	case 0xFFFFB3: return (uint32_t)executed & 0xFFFFFF;  // the timer counts cycles; one an instruction here
	}
	static int logged;
	if (logged++ < 4) HostLog("dsp: read of peripheral $%06X", addr);
	return 0;
}

void Dsp56300::WritePeripheral(uint32_t addr, uint32_t v) {
	switch (addr) {
	case 0xFFFFC5: interrupts &= ~v; return;  // a 1 clears its bit
	case 0xFFFFC4: return;                    // idle
	case 0xFFFFD4: dmaNext = v; return;
	case 0xFFFFD5: dmaStart = v; return;
	case 0xFFFFD7: dmaConfig = v; return;
	case 0xFFFFB0: case 0xFFFFB1: case 0xFFFFB2: return;  // timer setup
	case 0xFFFFD6:
		switch (v & 7) {
		case 1: dmaControl = (dmaControl | 0x10) & ~0x20; Dma(); break;  // start: runs the list to its end
		case 2: dmaControl = (dmaControl | 0x20) & ~0x10; break;          // stop
		case 3: dmaControl |= 0x08; break;                                // freeze
		case 4: dmaControl &= ~0x08; break;                               // unfreeze
		}
		return;
	}
	static int logged;
	if (logged++ < 4) HostLog("dsp: write of peripheral $%06X = %06X", addr, v);
}

// The DMA engine: a list of nodes of seven words in DSP memory (next, control, count, DSP address, scratch offset,
// scratch base, scratch size - 1). It runs the whole list at once, so a program that starts it and waits for its
// end, as the GP's programs do, sees what it would on the hardware.
void Dsp56300::Dma() {
	if (dmaControl & 0x08) return;
	auto space = [](uint32_t a, uint32_t & at) {
		if (a < 0x1800) { at = a; return 0; }
		if (a < 0x2000) { at = a - 0x1800; return 1; }
		if (a >= 0x2800 && a < 0x3800) { at = a - 0x2800; return 2; }
		at = a;
		return -1;
	};
	for (int guard = 0; !(dmaNext & 0x4000) && guard < 4096; guard++) {
		uint32_t nodeAt;
		int nodeSpace = space(dmaNext & 0x3FFF, nodeAt);
		if (nodeSpace < 0) { Unknown(pc, "DMA node outside memory"); break; }
		uint32_t w[7];
		for (int i = 0; i < 7; i++) w[i] = ReadMem(nodeSpace, nodeAt + i);
		dmaNext = w[0];
		uint32_t control = w[1], count = w[2], offset = w[4], base = w[5], size = w[6] + 1;
		bool interleave = control & 1, toScratch = control & 2, writeback = control >> 4 & 1;
		uint32_t buffer = control >> 5 & 15, format = control >> 10 & 7;
		uint32_t memAt;
		int memSpace = space(w[3], memAt);
		int item = format == 0 ? 1 : format == 1 ? 2 : 4;
		if (memSpace < 0 || (buffer != 14 && buffer != 15) || (format != 1 && format != 2 && format != 6)) {
			static int logged;
			if (logged++ < 4) HostLog("dsp: DMA control %06X to %06X not modelled", control, w[3]);
			continue;
		}
		uint32_t words = count, channels = 1;
		if (interleave && toScratch) {
			channels = (count & 15) + 1;
			words = (count >> 4) * channels;
		}
		auto scratchAt = [&](uint32_t i) -> uint8_t * {
			uint32_t byte = i * item;
			uint32_t at = buffer == 14 ? base + (offset + byte) % size : base + offset + byte;
			return at + item <= scratch.size() ? &scratch[at] : nullptr;
		};
		for (uint32_t i = 0; i < words; i++) {
			uint32_t memIndex = i;
			if (interleave && toScratch) memIndex = (i % channels) * (words / channels) + i / channels;
			uint8_t * s = scratchAt(i);
			if (!s) continue;
			if (toScratch) {
				uint32_t v = ReadMem(memSpace, memAt + memIndex);
				if (item == 2) { uint16_t h = (uint16_t)(v >> 8); memcpy(s, &h, 2); }
				else memcpy(s, &v, 4);
			} else {
				uint32_t v = 0;
				if (item == 2) { uint16_t h; memcpy(&h, s, 2); v = (uint32_t)h << 8; }
				else memcpy(&v, s, 4);
				WriteMem(memSpace, memAt + memIndex, v);
			}
		}
		if (buffer == 14) offset = (offset + words * item) % size;
		else offset += words * item;
		if (writeback) WriteMem(nodeSpace, nodeAt + 4, offset);
	}
	interrupts |= 0x80;
}

// ---------------------------------------------------------------- addressing

uint32_t Dsp56300::AddrAdd(int i, uint32_t base, int32_t d) {
	uint32_t mod = m[i];
	if (mod == 0xFFFFFF || mod >= 0x8000) return (base + d) & 0xFFFFFF;
	if (mod == 0) {  // reverse carry
		uint32_t rb = 0, rd = 0;
		for (int b = 0; b < 24; b++) rb |= (base >> b & 1) << (23 - b), rd |= ((uint32_t)d >> b & 1) << (23 - b);
		uint32_t s = (rb + rd) & 0xFFFFFF, out = 0;
		for (int b = 0; b < 24; b++) out |= (s >> b & 1) << (23 - b);
		return out;
	}
	uint32_t size = mod + 1, mask = 1;
	while (mask < size) mask <<= 1;
	uint32_t lower = base & ~(mask - 1);
	int64_t off = (int64_t)(base - lower) + d;
	off %= size;
	if (off < 0) off += size;
	return (lower + (uint32_t)off) & 0xFFFFFF;
}

uint32_t Dsp56300::Ea(int mode, int reg, uint32_t ext) {
	uint32_t a = r[reg];
	switch (mode) {
	case 0: r[reg] = AddrAdd(reg, a, -Sext24(n[reg])); return a;
	case 1: r[reg] = AddrAdd(reg, a, Sext24(n[reg])); return a;
	case 2: r[reg] = AddrAdd(reg, a, -1); return a;
	case 3: r[reg] = AddrAdd(reg, a, 1); return a;
	case 4: return a;
	case 5: return AddrAdd(reg, a, Sext24(n[reg]));
	case 6: return ext;
	default: r[reg] = AddrAdd(reg, a, -1); return r[reg];
	}
}

void Dsp56300::Push(uint32_t hi, uint32_t lo) {
	sp = (sp + 1) & 15;
	ssh[sp] = hi;
	ssl[sp] = lo;
}

void Dsp56300::Pop(uint32_t & hi, uint32_t & lo) {
	hi = ssh[sp];
	lo = ssl[sp];
	sp = (sp - 1) & 15;
}

bool Dsp56300::Cond(int cc) const {
	bool c = sr & C, v = sr & V, z = sr & Z, nn = sr & N, u = sr & U, e = sr & E, l = sr & L;
	switch (cc) {
	case 0: return !c;
	case 1: return !(nn ^ v);
	case 2: return !z;
	case 3: return !nn;
	case 4: return !(z || (!u && !e));
	case 5: return !e;
	case 6: return !l;
	case 7: return !(z || (nn ^ v));
	case 8: return c;
	case 9: return nn ^ v;
	case 10: return z;
	case 11: return nn;
	case 12: return z || (!u && !e);
	case 13: return e;
	case 14: return l;
	case 15: return z || (nn ^ v);
	}
	return true;
}

// ---------------------------------------------------------------- the data ALU

int64_t Dsp56300::Round(int64_t v) const {
	int scaling = sr >> 10 & 3;
	int pos = scaling == 1 ? 24 : scaling == 2 ? 22 : 23;
	int64_t half = 1LL << pos, mask = (half << 1) - 1;
	int64_t low = v & mask;
	v += half;
	if (!(sr & RM) && low == half) v &= ~(half << 1);  // convergent: a tie rounds to even
	v &= ~mask;
	return Sext56(v);
}

// The condition codes of a 56-bit result: E, U, N, Z from it, V and C as given (C only when setC).
void Dsp56300::Flags(int64_t v, bool v_, bool c, bool setC) {
	int scaling = sr >> 10 & 3;
	int top = scaling == 1 ? 48 : scaling == 2 ? 46 : 47;  // the highest bit of the result's 24-bit word
	int64_t ext = v >> top;                                  // bits 55..top: all equal when the extension is unused
	bool e = !(ext == 0 || ext == -1);
	bool u = ((v >> top) & 1) == ((v >> (top - 1)) & 1);
	sr &= ~(E | U | N | Z | V | (setC ? C : 0));
	if (e) sr |= E;
	if (u) sr |= U;
	if (v < 0) sr |= N;
	if (v == 0) sr |= Z;
	if (v_) sr |= V | L;
	if (setC && c) sr |= C;
}

// The data ALU operation of a parallel instruction (its low byte).
void Dsp56300::Alu(int b, bool & ok) {
	auto arith = [&](int d, int64_t dst, int64_t src, bool sub, bool carryIn = false) {
		const uint64_t M56 = (1ULL << 56) - 1;
		uint64_t ud = (uint64_t)dst & M56, us = (uint64_t)src & M56;
		uint64_t cin = carryIn ? 1 : 0;
		uint64_t raw = sub ? ud - us - cin : ud + us + cin;
		bool carry = sub ? (ud < us + cin) : (raw >> 56 & 1);
		int64_t wide = sub ? dst - src - (int64_t)cin : dst + src + (int64_t)cin;
		bool overflow = Sext56(wide) != wide;
		int64_t res = Sext56((int64_t)raw);
		if ((sr & SM) && Sext48(wide) != wide) {
			res = wide < 0 ? (int64_t)0xFFFF800000000000LL : 0x00007FFFFFFFFFFFLL;
			overflow = true;
		}
		Flags(res, overflow, carry, true);
		if (d >= 0) acc[d] = res;
		return res;
	};
	auto product = [&](int qqq) {
		int64_t s1 = Sext24(ReadReg(MPY_PAIRS[qqq][0])), s2 = Sext24(ReadReg(MPY_PAIRS[qqq][1]));
		return s1 * s2 * 2;
	};
	if (b >= 0x80) {
		int qqq = b >> 4 & 7, d = b >> 3 & 1, k = b & 7;
		int64_t prod = product(qqq);
		if (k & 4) prod = -prod;
		int64_t res;
		if (k & 2) {
			bool savedC = sr & C;
			res = arith(d, acc[d], prod, false);
			sr = (sr & ~C) | (savedC ? C : 0);
		} else {
			res = Sext56(prod);
			if ((sr & SM) && Sext48(res) != res) res = res < 0 ? (int64_t)0xFFFF800000000000LL : 0x00007FFFFFFFFFFFLL;
			Flags(res, false, false, false);
			acc[d] = res;
		}
		if (k & 1) {
			acc[d] = Round(acc[d]);
			Flags(acc[d], (sr & V) != 0, false, false);
		}
		return;
	}
	int jjj = b >> 4 & 7, d = b >> 3 & 1, k = b & 7, o = d ^ 1;
	int64_t & D = acc[d];
	auto src = [&](int j) -> int64_t {
		switch (j) {
		case 2: return Sext56((int64_t)Sext24(x1) * (1LL << 24) | x0);
		case 3: return Sext56((int64_t)Sext24(y1) * (1LL << 24) | y0);
		case 4: return FromReg(x0);
		case 5: return FromReg(y0);
		case 6: return FromReg(x1);
		default: return FromReg(y1);
		}
	};
	auto logic = [&](uint32_t v) {
		uint32_t a1 = (uint32_t)(D >> 24) & 0xFFFFFF;
		switch (k) {
		case 2: a1 |= v; break;
		case 3: a1 ^= v; break;
		case 6: a1 &= v; break;
		}
		D = Sext56((D & ~(0xFFFFFFLL << 24)) | (int64_t)a1 << 24);
		sr &= ~(N | Z | V);
		if (a1 & 0x800000) sr |= N;
		if (!a1) sr |= Z;
	};
	if (jjj == 0) {
		switch (k) {
		case 0: if (d) ok = false; return;  // move
		case 1: D = acc[o]; return;          // tfr
		case 2: arith(d, D >> 1, acc[o], false); return;  // addr
		case 3: Flags(D, false, false, false); return;    // tst
		case 5: arith(-1, D, acc[o], true); return;       // cmp
		case 6: arith(d, D >> 1, acc[o], true); return;   // subr
		case 7: arith(-1, D < 0 ? -D : D, acc[o] < 0 ? -acc[o] : acc[o], true); return;  // cmpm
		}
		ok = false;
		return;
	}
	if (jjj == 1) {
		switch (k) {
		case 0: arith(d, D, acc[o], false); return;  // add
		case 1: D = Round(D); Flags(D, false, false, false); return;  // rnd
		case 2: arith(d, D * 2, acc[o], false); return;  // addl
		case 3: D = 0; Flags(0, false, false, false); return;  // clr
		case 4: arith(d, D, acc[o], true); return;   // sub
		case 5: {  // max a,b (d=1) / maxm a,b
			int64_t a = acc[0], bb = acc[1];
			bool pass = d ? (bb - a <= 0) : ((bb < 0 ? -bb : bb) - (a < 0 ? -a : a) <= 0);
			if (pass) acc[1] = acc[0];
			sr = (sr & ~C) | (pass ? C : 0);
			return;
		}
		case 6: arith(d, D * 2, acc[o], true); return;  // subl
		case 7: {  // not
			uint32_t a1 = ~(uint32_t)(D >> 24) & 0xFFFFFF;
			D = Sext56((D & ~(0xFFFFFFLL << 24)) | (int64_t)a1 << 24);
			sr &= ~(N | Z | V);
			if (a1 & 0x800000) sr |= N;
			if (!a1) sr |= Z;
		}
			return;
		}
	}
	if (jjj < 4) {
		bool left = jjj == 3;
		switch (k) {
		case 0: arith(d, D, src(jjj), false); return;
		case 1: arith(d, D, src(jjj), false, sr & C); return;
		case 2:
			if (left) {
				bool c = D >> 55 & 1, v = ((D >> 55) ^ (D >> 54)) & 1;
				D = Sext56(D * 2);
				Flags(D, v, c, true);
			} else {
				bool c = D & 1;
				D >>= 1;
				Flags(D, false, c, true);
			}
			return;
		case 3: {  // lsl / lsr on A1
			uint32_t a1 = (uint32_t)(D >> 24) & 0xFFFFFF;
			bool c = left ? a1 >> 23 & 1 : a1 & 1;
			a1 = left ? (a1 << 1) & 0xFFFFFF : a1 >> 1;
			D = Sext56((D & ~(0xFFFFFFLL << 24)) | (int64_t)a1 << 24);
			sr &= ~(N | Z | V | C);
			if (a1 & 0x800000) sr |= N;
			if (!a1) sr |= Z;
			if (c) sr |= C;
			return;
		}
		case 4: arith(d, D, src(jjj), true); return;
		case 5: arith(d, D, src(jjj), true, sr & C); return;
		case 6:
			if (left) arith(d, 0, D, true);  // neg
			else {                            // abs
				bool savedC = sr & C;
				if (D < 0) arith(d, 0, D, true);
				else Flags(D, false, false, false);
				sr = (sr & ~C) | (savedC ? C : 0);
			}
			return;
		case 7: {  // rol / ror on A1 through C
			uint32_t a1 = (uint32_t)(D >> 24) & 0xFFFFFF;
			uint32_t cin = sr & C;
			bool c = left ? a1 >> 23 & 1 : a1 & 1;
			a1 = left ? ((a1 << 1) | cin) & 0xFFFFFF : (a1 >> 1) | (cin << 23);
			D = Sext56((D & ~(0xFFFFFFLL << 24)) | (int64_t)a1 << 24);
			sr &= ~(N | Z | V | C);
			if (a1 & 0x800000) sr |= N;
			if (!a1) sr |= Z;
			if (c) sr |= C;
			return;
		}
		}
	}
	uint32_t reg = jjj == 4 ? x0 : jjj == 5 ? y0 : jjj == 6 ? x1 : y1;
	switch (k) {
	case 0: arith(d, D, FromReg(reg), false); return;
	case 1: D = FromReg(reg); return;  // tfr
	case 2: case 3: case 6: logic(reg); return;
	case 4: arith(d, D, FromReg(reg), true); return;
	case 5: arith(-1, D, FromReg(reg), true); return;
	case 7: {
		int64_t s = FromReg(reg);
		arith(-1, D < 0 ? -D : D, s < 0 ? -s : s, true);
		return;
	}
	}
}

// ---------------------------------------------------------------- decoding

const Dsp56300::Op & Dsp56300::Decode(uint32_t at) {
	if (!decoded[at]) {
		Op op;
		if (!DecodeWord(at, op)) op.kind = K_BAD;
		ops[at] = op;
		decoded[at] = 1;
	}
	return ops[at];
}

bool Dsp56300::DecodeWord(uint32_t at, Op & op) {
	uint32_t w = p[at];
	uint32_t ext = at + 1 < PSIZE ? p[at + 1] : 0;
	auto bits = [w](int hi, int lo) { return (w >> lo) & ((1u << (hi - lo + 1)) - 1); };
	auto useExt = [&]() { op.ext = ext; op.len = 2; };
	auto rel = [&](int32_t disp) { return (uint32_t)(at + disp) & 0xFFFFFF; };
	op.len = 1;

	bool parallel = (w >> 20) != 0 || ((w >> 17) == 0b0000100 && !(w & 0x4000));
	if (parallel) {
		op.kind = K_PAR;
		op.alu = w & 0xFF;
		uint32_t hi = w >> 8;  // the 16 bits of the move
		if (hi == 0x2000) { op.mv = M_NONE; return true; }
		if ((hi & 0xFFE0) == 0x2040) { op.mv = M_EAL; op.f[0] = bits(12, 11); op.f[1] = bits(10, 8); return true; }
		if ((hi & 0xFFE0) == 0x2020) { op.mv = M_IF; op.f[0] = bits(11, 8); op.f[1] = bits(12, 12); return true; }
		if ((hi & 0xFC00) == 0x2000) {
			int e = bits(17, 13), d = bits(12, 8);
			if (e < 4 || d < 4) return false;
			op.mv = M_RR; op.f[0] = e; op.f[1] = d;
			return true;
		}
		if ((hi & 0xE000) == 0x2000) {
			int d = bits(20, 16);
			if (d < 4) return false;
			uint32_t v = bits(15, 8);
			bool left = d == 4 || d == 5 || d == 6 || d == 7 || d == 14 || d == 15;
			op.mv = M_IMM; op.f[1] = d; op.ext = left ? v << 16 : v;
			return true;
		}
		if ((hi & 0xC000) == 0x4000 && !(w & (1 << 19))) {  // 01dd?ddd: X or Y with a register
			int d = bits(21, 20) << 3 | bits(18, 16);
			int space = bits(19, 19);
			(void)space;
			if (d < 4) return false;
			if (bits(15, 8) == 0xF4) { op.mv = M_IMM; op.f[1] = d; useExt(); return true; }
		}
		if ((hi & 0xC000) == 0x4000) {
			int d = bits(21, 20) << 3 | bits(18, 16);
			int space = bits(19, 19);
			if (d < 4) {
				return false;  // L moves
			}
			bool read = w & (1 << 15);
			if (bits(14, 14)) {  // ea
				int mode = bits(13, 11), reg = bits(10, 8);
				if (mode == 6 && reg != 0) return false;
				op.mv = M_MEM; op.f[0] = space; op.f[1] = read; op.f[2] = mode; op.f[3] = reg; op.f[4] = d;
				if (mode == 6) useExt();
			} else {
				op.mv = M_AA; op.f[0] = space; op.f[1] = read; op.f[4] = d; op.ext = bits(13, 8);
			}
			return true;
		}
		if ((hi & 0x8000) && (w >> 22 & 2)) {  // 1?mmeeff ?rrMMRRR: XY
			op.mv = M_XY;
			op.f[0] = bits(15, 15);  // x read
			op.f[1] = XY_MODE[bits(12, 11)];
			op.f[2] = bits(10, 8);
			op.f[3] = XD[bits(19, 18)];
			op.f[4] = bits(22, 22);  // y read
			op.f[5] = XY_MODE[bits(21, 20)];
			op.f[6] = bits(14, 13) | (bits(10, 10) ? 0 : 4);
			op.f[7] = YD[bits(17, 16)];
			return true;
		}
		return false;
	}

	// instructions without a parallel move
	if (w == 0) { op.kind = K_NOP; return true; }
	if (w == 0x00000C) { op.kind = K_RTS; return true; }
	if ((w & 0xFFFFFC) == 0x000008) { op.kind = K_INCDEC; op.f[0] = w & 1; op.f[1] = w >> 1 & 1; return true; }
	if (w == 0x00008C) { op.kind = K_ENDDO; return true; }
	if ((w & 0xFF0000) == 0 && (bits(7, 2) == 0b101110 || bits(7, 2) == 0b111110)) {
		op.kind = K_ANDORI; op.f[0] = bits(15, 8); op.f[1] = bits(1, 0); op.f[2] = bits(6, 6);  // 1 ori
		return true;
	}
	if ((w & 0xFFC0F0) == 0x014080) {  // add/sub/cmp/and/or/eor #xx
		op.kind = K_ALUIMM; op.f[0] = bits(2, 0); op.f[1] = bits(3, 3); op.ext = bits(13, 8);
		return op.f[0] != 1 && op.f[0] != 7;
	}
	if ((w & 0xFFFFF0) == 0x0140C0) {
		op.kind = K_ALUIMM; op.f[0] = bits(2, 0); op.f[1] = bits(3, 3); op.f[2] = 1; useExt();
		return op.f[0] != 1 && op.f[0] != 7;
	}
	if ((w & 0xFFFFC3) == 0x0141C0) {
		op.kind = K_MPYI; op.f[0] = JJ[bits(5, 4)]; op.f[1] = bits(3, 3); op.f[2] = bits(2, 2); useExt();
		return true;
	}
	if ((w >> 14) == 0b0000010000) {  // lua (Rn+aa),D
		op.kind = K_LUA;
		int disp = bits(13, 11) << 4 | bits(7, 4);
		disp -= (disp & 0x40) << 1;
		op.ext = (uint32_t)disp;
		op.f[0] = bits(10, 8);
		op.f[1] = (bits(3, 3) ? 0x18 : 0x10) | bits(2, 0);
		return true;
	}
	if ((w & 0xFFE0E0) == 0x044000) {  // lua ea,D
		op.kind = K_LUAEA; op.f[0] = bits(12, 11); op.f[1] = bits(10, 8);
		int d = bits(4, 0);
		if (!(d >> 4)) return false;
		op.f[2] = (d & 8 ? 0x18 : 0x10) | (d & 7);
		return true;
	}
	if ((w & 0xFF00E0) == 0x0500A0) { op.kind = K_IMMREG; op.ext = bits(15, 8); op.f[0] = 0x20 | bits(4, 0); return true; }
	if ((w & 0xFFFFE0) == 0x05F420) { op.kind = K_IMMREG; useExt(); op.f[0] = 0x20 | bits(4, 0); return true; }
	if ((w & 0xFFC0E0) == 0x04C0A0) { op.kind = K_REGREG; op.f[0] = bits(13, 8); op.f[1] = 0x20 | bits(4, 0); return true; }
	if ((w & 0xFFC0E0) == 0x0440A0) { op.kind = K_REGREG; op.f[0] = 0x20 | bits(4, 0); op.f[1] = bits(13, 8); return true; }
	if ((w & 0xFE0000) == 0x080000 && (w & 0x4000)) {  // movep with a peripheral at $FFFFC0 + pp
		int s = bits(16, 16), pp = bits(5, 0);
		bool toPeripheral = bits(15, 15);
		op.f[0] = s; op.f[1] = pp; op.f[2] = toPeripheral;
		if (bits(7, 6) == 0) { op.kind = K_MOVEPREG; op.f[3] = bits(13, 8); return true; }
		if (bits(7, 7)) {
			int mode = bits(13, 11), reg = bits(10, 8);
			if (mode == 6 && reg == 4 && toPeripheral) { op.kind = K_MOVEPIMM; useExt(); return true; }
			if (mode == 6 && reg != 0) return false;
			op.kind = K_MOVEPMEM; op.f[3] = mode; op.f[4] = reg; op.f[5] = bits(6, 6);
			if (mode == 6) useExt();
			return true;
		}
		return false;
	}
	if ((w & 0xFFFFF0) == 0x0C1FF0) { op.kind = K_CMPU; op.f[0] = bits(3, 1); op.f[1] = bits(0, 0); return true; }
	if ((w & 0xFFFE00) == 0x0C1C00) {  // asr/asl #n,S,D
		op.kind = K_SHIFTI; op.f[0] = bits(6, 1); op.f[1] = bits(7, 7); op.f[2] = bits(0, 0); op.f[3] = bits(8, 8);
		return true;
	}
	if ((w & 0xFFFFC0) == 0x0C1E40) {  // asl/asr sss,S,D
		op.kind = K_SHIFTR; op.f[0] = SSS[bits(3, 1)]; op.f[1] = bits(4, 4); op.f[2] = bits(0, 0); op.f[3] = !bits(5, 5);
		return op.f[0] != (uint8_t)-1;
	}
	if ((w & 0xFFFF80) == 0x0C1E80) {  // lsl/lsr #n,D
		op.kind = K_LSHIFTI; op.f[0] = bits(5, 1); op.f[1] = bits(0, 0); op.f[2] = !bits(6, 6);
		return true;
	}
	if ((w >> 16) == 0x06) {  // do, dor, rep
		int form = bits(7, 4);
		if (bits(7, 7)) {  // #count: 1000 do, 1001 dor, 1010 rep
			uint32_t count = bits(15, 8) | bits(3, 0) << 8;
			op.f[4] = count & 0xFF; op.f[5] = count >> 8; op.f[0] = 0;
			if (form == 8 || form == 9) { op.kind = K_DO; op.f[1] = form == 9; useExt(); return true; }
			if (form == 10) { op.kind = K_REP; return true; }
			return false;
		}
		if (bits(15, 14) == 3 && (w & 0xCF) == 0) {  // register count
			op.f[0] = 1; op.f[3] = bits(13, 8);
			int t = bits(5, 4);
			if (t == 0 || t == 1) { op.kind = K_DO; op.f[1] = t == 1; useExt(); return true; }
			if (t == 2) { op.kind = K_REP; return true; }
		}
		return false;
	}
	if ((w & 0xFFF000) == 0x0C0000) { op.kind = K_JMP; op.f[0] = CC_ALWAYS; op.f[1] = 0; op.ext = bits(11, 0); return true; }
	if ((w & 0xFFF000) == 0x0D0000) { op.kind = K_JMP; op.f[0] = CC_ALWAYS; op.f[1] = 1; op.ext = bits(11, 0); return true; }
	if ((w & 0xFF0000) == 0x0E0000) { op.kind = K_JMP; op.f[0] = bits(15, 12); op.f[1] = 0; op.ext = bits(11, 0); return true; }
	if ((w & 0xFF0000) == 0x0F0000) { op.kind = K_JMP; op.f[0] = bits(15, 12); op.f[1] = 1; op.ext = bits(11, 0); return true; }
	if (w == 0x0AF080) { op.kind = K_JMP; op.f[0] = CC_ALWAYS; useExt(); return true; }
	if (w == 0x0BF080) { op.kind = K_JMP; op.f[0] = CC_ALWAYS; op.f[1] = 1; useExt(); return true; }
	if ((w & 0xFFFFF0) == 0x0AF0A0) { op.kind = K_JMP; op.f[0] = bits(3, 0); useExt(); return true; }
	if ((w & 0xFFFFF0) == 0x0BF0A0) { op.kind = K_JMP; op.f[0] = bits(3, 0); op.f[1] = 1; useExt(); return true; }
	if ((w & 0xFEC0FF) == 0x0AC080 || (w & 0xFEC0F0) == 0x0AC0A0) {  // jmp/jsr/jcc/jscc ea
		int mode = bits(13, 11), reg = bits(10, 8);
		if (mode == 6) return false;
		op.kind = K_JMPEA; op.f[0] = (w & 0x20) ? bits(3, 0) : CC_ALWAYS; op.f[1] = bits(16, 16); op.f[2] = mode; op.f[3] = reg;
		return true;
	}
	if ((w & 0xFF0020) == 0x050000) {  // rel9 branches
		int disp = bits(9, 6) << 5 | bits(4, 0);
		disp -= (disp & 0x100) << 1;
		int sel = bits(11, 10), cc = bits(15, 12);
		op.kind = K_BRA; op.ext = rel(disp);
		if (sel == 3 && cc == 0) { op.f[0] = CC_ALWAYS; op.f[1] = 0; return true; }  // bra
		if (sel == 2 && cc == 0) { op.f[0] = CC_ALWAYS; op.f[1] = 1; return true; }  // bsr
		if (sel == 1) { op.f[0] = cc; op.f[1] = 0; return true; }                   // bcc
		if (sel == 0) { op.f[0] = cc; op.f[1] = 1; return true; }                   // bscc
		return false;
	}
	if (w == 0x0D10C0 || w == 0x0D1080 || (w & 0xFFFFF0) == 0x0D1040 || (w & 0xFFFFF0) == 0x0D1000) {
		op.kind = K_BRA;
		op.len = 2;
		op.ext = rel(Sext24(ext));
		if (w == 0x0D10C0) op.f[0] = CC_ALWAYS, op.f[1] = 0;
		else if (w == 0x0D1080) op.f[0] = CC_ALWAYS, op.f[1] = 1;
		else op.f[0] = bits(3, 0), op.f[1] = !(w & 0x40);
		return true;
	}
	if ((w >> 16) == 0x0C && bits(15, 14) >= 2) {  // brclr / brset
		op.kind = K_BRBIT;
		op.f[2] = bits(4, 0);
		op.f[3] = bits(5, 5);
		op.len = 2;
		op.ext = rel(Sext24(ext));
		if (bits(15, 14) == 3 && bits(7, 6) == 2) { op.f[0] = 0; op.f[1] = bits(13, 8); return true; }   // register
		if (bits(15, 14) == 3 && !bits(7, 7)) { op.f[0] = 1; op.f[1] = bits(5 + 8, 8); op.f[4] = bits(6, 6); return true; }  // pp
		if (bits(15, 14) == 2 && !bits(7, 7)) {  // ea
			int mode = bits(13, 11);
			if (mode == 6) return false;
			op.f[0] = 2; op.f[5] = mode; op.f[6] = bits(10, 8); op.f[4] = bits(6, 6);
			return true;
		}
		if (bits(15, 14) == 2) { op.f[0] = 3; op.f[1] = bits(13, 8); op.f[4] = bits(6, 6); return true; }  // aa
		return false;
	}
	if ((w & 0xFF0000) == 0x020000 || (w & 0xFF0000) == 0x030000) {  // move x:(Rn+aa), y:(Rn+aa)
		if (!bits(7, 7)) return false;
		op.kind = K_MOVERN;
		int disp = bits(16, 11) << 1 | bits(6, 6);
		disp -= (disp & 0x40) << 1;
		op.ext = (uint32_t)disp;
		op.f[0] = bits(10, 8);
		op.f[1] = bits(3, 0);
		op.f[2] = bits(5, 5);  // y
		op.f[3] = bits(4, 4);  // read
		return op.f[1] >= 4;
	}
	if ((w & 0xFEF880) == 0x0A7080) {  // move x:(Rn+xxxx), y:(Rn+xxxx)
		op.kind = K_MOVERN;
		op.len = 2;
		op.ext = ext;
		op.f[0] = bits(10, 8);
		op.f[1] = bits(5, 0);
		op.f[2] = bits(16, 16);
		op.f[3] = bits(6, 6);
		return op.f[1] >= 4;
	}
	if ((w & 0xFE0000) == 0x0A0000) {  // bit operations and the jumps on a bit
		int group = bits(16, 16), form = bits(15, 14), low = bits(7, 5);
		op.f[2] = bits(4, 0);
		bool jump = low & 4 ? true : false;
		if (form == 3) {  // register: 0x0A: 000 jclr 001 jset 010 bclr 011 bset; 0x0B: 000 jsclr 001 jsset 010 bchg 011 btst
			op.f[0] = 0; op.f[1] = bits(13, 8);
			if (bits(7, 7)) return false;
			int kind = bits(6, 5);
			if (kind >= 2) { op.kind = K_BITOP; op.f[3] = group ? (kind == 2 ? 2 : 3) : (kind == 2 ? 0 : 1); return true; }
			op.kind = K_JBIT; op.f[3] = kind & 1; op.f[5] = group; useExt();
			return true;
		}
		op.f[4] = bits(6, 6);
		if (form == 0) { op.f[0] = 3; op.f[1] = bits(13, 8); }
		else if (form == 2) { op.f[0] = 1; op.f[1] = bits(13, 8); }
		else {
			int mode = bits(13, 11);
			if (mode == 6) return false;
			op.f[0] = 2; op.f[5] = mode; op.f[6] = bits(10, 8);
		}
		if (jump) { op.kind = K_JBIT; op.f[3] = bits(5, 5); op.f[7] = group; useExt(); return true; }
		op.kind = K_BITOP;
		op.f[3] = group ? (bits(5, 5) ? 3 : 2) : bits(5, 5);
		return true;
	}
	return false;
}

// ---------------------------------------------------------------- execution

bool Dsp56300::Call(uint32_t entry, uint64_t budget) {
	failed = false;
	Push(SENTINEL, sr);
	pc = entry;
	uint64_t stop = executed + budget;
	while (pc != SENTINEL && !failed) {
		if (executed > stop) {
			static int logged;
			if (logged++ < 4) HostLog("dsp: frame ran past %llu instructions at p:$%04X", (unsigned long long)budget, pc);
			failed = true;
			break;
		}
		if (pc >= PSIZE) { Unknown(pc, "pc outside P memory"); break; }
		uint32_t at = pc;
		if (!decoded[at]) Decode(at);
		const Op & op = ops[at];
		pc = at + op.len;
		bool sequential = true;
		uint32_t before = pc;
		// the commonest instructions here, the rest in Exec
		bool done = false;
		if (op.kind == K_PAR) {
			if (op.alu == 0) {
				if (op.mv == M_MEM) {
					int reg = op.f[3];
					uint32_t addr;
					if (m[reg] == 0xFFFFFF && op.f[2] >= 2 && op.f[2] <= 4) {
						addr = r[reg];
						if (op.f[2] != 4) r[reg] = (addr + (op.f[2] == 3 ? 1 : -1)) & 0xFFFFFF;
					} else {
						addr = Ea(op.f[2], reg, op.ext);
					}
					if (op.f[1]) SetReg(op.f[4], Mem(op.f[0], addr));
					else SetMem(op.f[0], addr, Reg(op.f[4]));
					done = true;
				} else if (op.mv == M_RR) {
					SetReg(op.f[1], Reg(op.f[0]));
					done = true;
				} else if (op.mv == M_IMM) {
					SetReg(op.f[1], op.ext);
					done = true;
				}
			} else if (op.mv == M_NONE) {
				bool ok = true;
				Alu(op.alu, ok);
				if (!ok) Unknown(at, "unknown data ALU operation");
				done = true;
			}
		} else if (op.kind == K_MOVERN) {
			int i = op.f[0];
			uint32_t addr = m[i] == 0xFFFFFF ? (r[i] + op.ext) & 0xFFFFFF : AddrAdd(i, r[i], Sext24(op.ext));
			if (op.f[3]) SetReg(op.f[1], Mem(op.f[2], addr));
			else SetMem(op.f[2], addr, Reg(op.f[1]));
			done = true;
		}
		if (!done) Exec(op, at);
		executed++;
		sequential = pc == before || op.kind == K_REP;
		// the end of a DO loop: its last word was executed and the program fell through it
		while (sequential && (sr & LF) && pc == la + 1) {
			if (lc <= 1) {
				uint32_t start2, savedSr;
				Pop(start2, savedSr);
				sr = (sr & ~LF) | (savedSr & LF);
				Pop(la, lc);
			} else {
				lc--;
				pc = ssh[sp];
				break;
			}
		}
	}
	if (failed) {
		// unwind to the frame Call pushed
		sp = 0;
		sr &= ~LF;
	}
	return !failed;
}

void Dsp56300::Exec(const Op & op, uint32_t at) {
	switch (op.kind) {
	case K_BAD:
		Unknown(at, "unknown instruction");
		return;
	case K_PAR: {
		if (op.alu == 0) {  // a move alone
			switch (op.mv) {
			case M_MEM: {
				uint32_t addr = Ea(op.f[2], op.f[3], op.ext);
				if (op.f[1]) WriteReg(op.f[4], ReadMem(op.f[0], addr));
				else WriteMem(op.f[0], addr, ReadReg(op.f[4]));
				return;
			}
			case M_RR: WriteReg(op.f[1], ReadReg(op.f[0])); return;
			case M_IMM: WriteReg(op.f[1], op.ext); return;
			default: break;
			}
		}
		// the move's sources are read before the data ALU operation, its destinations written after
		uint32_t v1 = 0, v2 = 0;
		int dst1 = -1, dst2 = -1;
		int memSpace1 = -1, memSpace2 = -1;
		uint32_t memAddr1 = 0, memAddr2 = 0;
		bool doAlu = true, updateCcr = true;
		switch (op.mv) {
		case M_NONE: break;
		case M_IF: doAlu = Cond(op.f[0]); updateCcr = op.f[1]; break;
		case M_EAL: Ea(op.f[0], op.f[1], 0); break;
		case M_RR: v1 = ReadReg(op.f[0]); dst1 = op.f[1]; break;
		case M_IMM: v1 = op.ext; dst1 = op.f[1]; break;
		case M_MEM:
		case M_AA: {
			uint32_t addr = op.mv == M_AA ? op.ext : Ea(op.f[2], op.f[3], op.ext);
			if (op.f[1]) { v1 = ReadMem(op.f[0], addr); dst1 = op.f[4]; }
			else { v1 = ReadReg(op.f[4]); memSpace1 = op.f[0]; memAddr1 = addr; }
			break;
		}
		case M_XY: {
			uint32_t xa = Ea(op.f[1], op.f[2], 0), ya = Ea(op.f[5], op.f[6], 0);
			if (op.f[0]) { v1 = ReadMem(0, xa); dst1 = op.f[3]; }
			else { v1 = ReadReg(op.f[3]); memSpace1 = 0; memAddr1 = xa; }
			if (op.f[4]) { v2 = ReadMem(1, ya); dst2 = op.f[7]; }
			else { v2 = ReadReg(op.f[7]); memSpace2 = 1; memAddr2 = ya; }
			break;
		}
		}
		if (doAlu) {
			uint32_t savedCcr = sr & 0xFF;
			bool ok = true;
			Alu(op.alu, ok);
			if (!ok) { Unknown(at, "unknown data ALU operation"); return; }
			if (!updateCcr) sr = (sr & ~0xFF) | savedCcr;
		}
		if (dst1 >= 0) WriteReg(dst1, v1);
		if (dst2 >= 0) WriteReg(dst2, v2);
		if (memSpace1 >= 0) WriteMem(memSpace1, memAddr1, v1);
		if (memSpace2 >= 0) WriteMem(memSpace2, memAddr2, v2);
		return;
	}
	case K_NOP: return;
	case K_RTS: {
		uint32_t hi, lo;
		Pop(hi, lo);
		pc = hi;
		return;
	}
	case K_INCDEC: {
		int d = op.f[0];
		int64_t one = 1;
		const uint64_t M56 = (1ULL << 56) - 1;
		int64_t wide = op.f[1] ? acc[d] - one : acc[d] + one;
		uint64_t ud = (uint64_t)acc[d] & M56;
		bool carry = op.f[1] ? ud < 1 : ((ud + 1) >> 56 & 1);
		acc[d] = Sext56(wide);
		Flags(acc[d], Sext56(wide) != wide, carry, true);
		return;
	}
	case K_ENDDO: {
		uint32_t a, b;
		Pop(a, b);
		sr = (sr & ~LF) | (b & LF);
		Pop(la, lc);
		return;
	}
	case K_ANDORI: {
		uint32_t imm = op.f[0];
		int shift = op.f[1] == 0 ? 8 : 0;
		uint32_t * reg = op.f[1] <= 1 ? &sr : &omr;
		if (op.f[1] == 3) shift = 8;
		if (op.f[2]) *reg |= imm << shift;
		else *reg &= ~((~imm & 0xFF) << shift);
		return;
	}
	case K_ALUIMM: {
		int d = op.f[1];
		uint32_t v = op.ext & 0xFFFFFF;
		int64_t s = op.f[2] ? FromReg(v) : (int64_t)v << 24;  // #xx is right-aligned in A1
		int64_t & D = acc[d];
		const uint64_t M56 = (1ULL << 56) - 1;
		switch (op.f[0]) {
		case 0: case 4: case 5: {
			bool sub = op.f[0] != 0;
			uint64_t ud = (uint64_t)D & M56, us = (uint64_t)s & M56;
			int64_t wide = sub ? D - s : D + s;
			bool carry = sub ? ud < us : ((ud + us) >> 56 & 1);
			int64_t res = Sext56(wide);
			bool overflow = res != wide;
			if ((sr & SM) && Sext48(wide) != wide) {
				res = wide < 0 ? (int64_t)0xFFFF800000000000LL : 0x00007FFFFFFFFFFFLL;
				overflow = true;
			}
			Flags(res, overflow, carry, true);
			if (op.f[0] != 5) D = res;
			return;
		}
		default: {
			uint32_t a1 = (uint32_t)(D >> 24) & 0xFFFFFF;
			if (op.f[0] == 6) a1 &= v;
			else if (op.f[0] == 2) a1 |= v;
			else a1 ^= v;
			D = Sext56((D & ~(0xFFFFFFLL << 24)) | (int64_t)a1 << 24);
			sr &= ~(N | Z | V);
			if (a1 & 0x800000) sr |= N;
			if (!a1) sr |= Z;
			return;
		}
		}
	}
	case K_MPYI: {
		int64_t prod = (int64_t)Sext24(op.ext) * Sext24(ReadReg(op.f[0])) * 2;
		if (op.f[2]) prod = -prod;
		acc[op.f[1]] = Sext56(prod);
		Flags(acc[op.f[1]], false, false, false);
		return;
	}
	case K_LUA: {
		int i = op.f[0];
		WriteReg(op.f[1], AddrAdd(i, r[i], (int32_t)op.ext));
		return;
	}
	case K_LUAEA: {
		int i = op.f[1];
		uint32_t saved = r[i];
		Ea(op.f[0], i, 0);
		uint32_t updated = r[i];
		r[i] = saved;
		WriteReg(op.f[2], updated);
		return;
	}
	case K_IMMREG: WriteReg(op.f[0], op.ext); return;
	case K_REGREG: WriteReg(op.f[1], ReadReg(op.f[0])); return;
	case K_MOVEPIMM: WriteMem(op.f[0], 0xFFFFC0 + op.f[1], op.ext); return;
	case K_MOVEPREG:
		if (op.f[2]) WriteMem(op.f[0], 0xFFFFC0 + op.f[1], ReadReg(op.f[3]));
		else WriteReg(op.f[3], ReadMem(op.f[0], 0xFFFFC0 + op.f[1]));
		return;
	case K_MOVEPMEM: {
		uint32_t addr = Ea(op.f[3], op.f[4], op.ext);
		if (op.f[2]) WriteMem(op.f[0], 0xFFFFC0 + op.f[1], ReadMem(op.f[5], addr));
		else WriteMem(op.f[5], addr, ReadMem(op.f[0], 0xFFFFC0 + op.f[1]));
		return;
	}
	case K_CMPU: {
		static const int src[8] = { -2, -1, -1, -1, 4, 6, 5, 7 };
		int d = op.f[1];
		int s = src[op.f[0]];
		uint64_t a = ((uint64_t)acc[d] >> 0) & 0xFFFFFFFFFFFFULL;
		uint64_t b = s == -2 ? ((uint64_t)acc[d ^ 1] & 0xFFFFFFFFFFFFULL) : s >= 0 ? (uint64_t)ReadReg(s) << 24 : 0;
		sr &= ~(N | Z | V | C);
		if (a == b) sr |= Z;
		if (a < b) sr |= C;
		return;
	}
	case K_SHIFTI:
	case K_SHIFTR: {
		int count = op.kind == K_SHIFTI ? op.f[0] : (int)(ReadReg(op.f[0]) & 0x3F);
		int64_t s = acc[op.f[1]];
		bool left = op.f[3];
		int64_t res;
		bool c = false, v = false;
		if (count == 0) res = s;
		else if (left) {
			if (count > 56) count = 56;
			c = ((uint64_t)s >> (56 - count)) & 1;
			int64_t top = s >> (55 - count);  // the bits shifted out and the new sign: all equal when no overflow
			v = !(top == 0 || top == -1);
			res = Sext56((int64_t)((uint64_t)s << count));
		} else {
			if (count > 56) count = 56;
			c = (s >> (count - 1)) & 1;
			res = s >> count;
		}
		acc[op.f[2]] = res;
		Flags(res, v, c, true);
		return;
	}
	case K_LSHIFTI: {
		int count = op.f[0];
		int64_t & D = acc[op.f[1]];
		uint32_t a1 = (uint32_t)(D >> 24) & 0xFFFFFF;
		bool c = false;
		if (count) {
			if (op.f[2]) { c = a1 >> (24 - count) & 1; a1 = (a1 << count) & 0xFFFFFF; }
			else { c = a1 >> (count - 1) & 1; a1 >>= count; }
		}
		D = Sext56((D & ~(0xFFFFFFLL << 24)) | (int64_t)a1 << 24);
		sr &= ~(N | Z | V | C);
		if (a1 & 0x800000) sr |= N;
		if (!a1) sr |= Z;
		if (c) sr |= C;
		return;
	}
	case K_DO: {
		uint32_t count = op.f[0] ? ReadReg(op.f[3]) : (uint32_t)(op.f[4] | op.f[5] << 8);
		uint32_t last = op.f[1] ? (at + Sext24(op.ext)) & 0xFFFFFF : op.ext;
		if (!count) {
			static int logged;
			if (logged++ < 2) HostLog("dsp: a loop of no iterations at p:$%04X skipped", at);
			pc = last + 1;
			return;
		}
		Push(la, lc);
		la = last;
		lc = count;
		Push(pc, sr);
		sr |= LF;
		return;
	}
	case K_REP: {
		uint32_t count = op.f[0] ? ReadReg(op.f[3]) : (uint32_t)(op.f[4] | op.f[5] << 8);
		uint32_t next = pc;
		if (next >= PSIZE) { Unknown(at, "rep at the end of memory"); return; }
		const Op & target = Decode(next);
		for (uint32_t i = 0; i < count && !failed; i++) {
			pc = next + target.len;
			Exec(target, next);
			executed++;
		}
		pc = next + target.len;
		return;
	}
	case K_JMP:
		if (op.f[0] == CC_ALWAYS || Cond(op.f[0])) {
			if (op.f[1]) Push(pc, sr);
			pc = op.ext & 0xFFFFFF;
		}
		return;
	case K_JMPEA: {
		if (op.f[0] == CC_ALWAYS || Cond(op.f[0])) {
			uint32_t target = Ea(op.f[2], op.f[3], 0);
			if (op.f[1]) Push(pc, sr);
			pc = target;
		}
		return;
	}
	case K_BRA:
		if (op.f[0] == CC_ALWAYS || Cond(op.f[0])) {
			if (op.f[1]) Push(pc, sr);
			pc = op.ext;
		}
		return;
	case K_BRBIT:
	case K_JBIT:
	case K_BITOP: {
		uint32_t value = 0;
		int where = op.f[0];
		uint32_t addr = 0;
		int space = op.f[4];
		if (where == 0) value = ReadReg(op.f[1]);
		else {
			addr = where == 1 ? 0xFFFFC0 + op.f[1] : where == 3 ? op.f[1] : Ea(op.f[5], op.f[6], 0);
			value = ReadMem(space, addr);
		}
		bool bit = value >> op.f[2] & 1;
		if (op.kind == K_BITOP) {
			sr = (sr & ~C) | (bit ? C : 0);
			uint32_t mask = 1u << op.f[2];
			uint32_t nv = value;
			switch (op.f[3]) {
			case 0: nv &= ~mask; break;
			case 1: nv |= mask; break;
			case 2: nv ^= mask; break;
			default: return;  // btst
			}
			if (where == 0) WriteReg(op.f[1], nv);
			else WriteMem(space, addr, nv);
			return;
		}
		bool want = op.f[3];
		if (bit == want) {
			if (op.kind == K_JBIT && (op.f[0] == 0 ? op.f[5] : op.f[7])) Push(pc, sr);
			pc = op.ext & 0xFFFFFF;
		}
		return;
	}
	case K_MOVERN: {
		int i = op.f[0];
		uint32_t addr = AddrAdd(i, r[i], Sext24(op.ext));
		int space = op.f[2];
		if (op.f[3]) WriteReg(op.f[1], ReadMem(space, addr));
		else WriteMem(space, addr, ReadReg(op.f[1]));
		return;
	}
	}
	Unknown(at, "unhandled instruction kind");
}
