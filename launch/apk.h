// The Android app with the player's game in it, made by the launcher on any system with nothing installed: android.apk,
// the app as released (tools/android.py), copied with the game folder added as assets/game and signed again. The game
// reads those files from where they are in the package (host/posix/kernel.cpp), so one file is all a phone needs.
//
// An .apk is a zip with a block of signatures before its directory (APK Signature Scheme v2, all that Android 7 and
// newer ask for). The signature is ECDSA on P-256 over SHA-256, done here in plain arithmetic. The key is the player's
// own, android.key beside the launcher, made the first time: Android updates an installed app only with one signed by
// the same key and certificate, so both are the same each time.
// The key is in the app too (KEY), so the app can update itself: it puts its own game and key in a newer android.apk.
#pragma once
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <algorithm>
#include <array>
#include <atomic>
#include <filesystem>
#include <functional>
#include <string>
#include <vector>
#include "../host/sha256.h"

namespace apk {
typedef std::vector<uint8_t> Bytes;
typedef Sha256Hash Hash;

inline Hash HashOf(const Bytes & data) {
	Sha256 s;
	s.Add(data.data(), data.size());
	return s.End();
}

// ---- P-256: numbers of 256 bits, the least word first, always below their modulus. Slow and simple: a package has two
// signatures. (Nothing here hides its timing: the player's own computer signs for the player.)
typedef std::array<uint32_t, 8> Num;
static const Num P = { 0xffffffff, 0xffffffff, 0xffffffff, 0, 0, 0, 1, 0xffffffff };
static const Num N = { 0xfc632551, 0xf3b9cac2, 0xa7179e84, 0xbce6faad, 0xffffffff, 0xffffffff, 0, 0xffffffff };
static const Num GX = { 0xd898c296, 0xf4a13945, 0x2deb33a0, 0x77037d81, 0x63a440f2, 0xf8bce6e5, 0xe12c4247, 0x6b17d1f2 };
static const Num GY = { 0x37bf51f5, 0xcbb64068, 0x6b315ece, 0x2bce3357, 0x7c0f9e16, 0x8ee7eb4a, 0xfe1a7f9b, 0x4fe342e2 };

inline bool Zero(const Num & a) { return a == Num{}; }
inline bool Below(const Num & a, const Num & b) {
	for (int i = 7; i >= 0; i--) if (a[i] != b[i]) return a[i] < b[i];
	return false;
}
inline Num Minus(const Num & a, const Num & b) {   // (of 2^256)
	Num r;
	uint64_t borrow = 0;
	for (int i = 0; i < 8; i++) {
		uint64_t d = (uint64_t)a[i] - b[i] - borrow;
		r[i] = (uint32_t)d, borrow = d >> 63;
	}
	return r;
}
inline Num Add(const Num & a, const Num & b, const Num & m) {
	Num r;
	uint64_t carry = 0;
	for (int i = 0; i < 8; i++) carry += (uint64_t)a[i] + b[i], r[i] = (uint32_t)carry, carry >>= 32;
	return carry || !Below(r, m) ? Minus(r, m) : r;
}
inline Num Sub(const Num & a, const Num & b, const Num & m) { return Below(a, b) ? Add(a, Minus(m, b), m) : Minus(a, b); }
inline Num Mul(const Num & a, const Num & b, const Num & m) {
	Num r = {};
	for (int i = 255; i >= 0; i--) {
		r = Add(r, r, m);
		if (a[i / 32] >> (i % 32) & 1) r = Add(r, b, m);
	}
	return r;
}
inline Num Inverse(const Num & a, const Num & m) {   // a^(m-2), m being prime
	Num power = Minus(m, Num{ 2 }), r = { 1 };
	for (int i = 255; i >= 0; i--) {
		r = Mul(r, r, m);
		if (power[i / 32] >> (i % 32) & 1) r = Mul(r, a, m);
	}
	return r;
}
struct Point { Num x, y, z; };   // x / z^2, y / z^3; z 0: none
inline Point Twice(const Point & p) {
	if (Zero(p.z)) return p;
	Num zz = Mul(p.z, p.z, P), yy = Mul(p.y, p.y, P), s = Mul(p.x, yy, P);
	s = Add(s, s, P), s = Add(s, s, P);
	Num m = Mul(Sub(p.x, zz, P), Add(p.x, zz, P), P);
	m = Add(Add(m, m, P), m, P);
	Point r;
	r.x = Sub(Mul(m, m, P), Add(s, s, P), P);
	Num y4 = Mul(yy, yy, P);
	for (int i = 0; i < 3; i++) y4 = Add(y4, y4, P);
	r.y = Sub(Mul(m, Sub(s, r.x, P), P), y4, P);
	r.z = Mul(p.y, p.z, P);
	r.z = Add(r.z, r.z, P);
	return r;
}
inline Point Sum(const Point & p, const Point & q) {
	if (Zero(p.z)) return q;
	if (Zero(q.z)) return p;
	Num pz = Mul(p.z, p.z, P), qz = Mul(q.z, q.z, P);
	Num u = Mul(p.x, qz, P), h = Sub(Mul(q.x, pz, P), u, P);
	Num s = Mul(p.y, Mul(qz, q.z, P), P), r = Sub(Mul(q.y, Mul(pz, p.z, P), P), s, P);
	if (Zero(h)) return Zero(r) ? Twice(p) : Point{};
	Num hh = Mul(h, h, P), hhh = Mul(hh, h, P), v = Mul(u, hh, P);
	Point o;
	o.x = Sub(Sub(Mul(r, r, P), hhh, P), Add(v, v, P), P);
	o.y = Sub(Mul(r, Sub(v, o.x, P), P), Mul(s, hhh, P), P);
	o.z = Mul(h, Mul(p.z, q.z, P), P);
	return o;
}
// k times the curve's base point, as x and y
inline void Times(const Num & k, Num & x, Num & y) {
	Point r = {}, g = { GX, GY, { 1 } };
	for (int i = 255; i >= 0; i--) {
		r = Twice(r);
		if (k[i / 32] >> (i % 32) & 1) r = Sum(r, g);
	}
	Num z = Inverse(r.z, P), zz = Mul(z, z, P);
	x = Mul(r.x, zz, P), y = Mul(r.y, Mul(zz, z, P), P);
}
inline Num FromBytes(const Hash & b, const Num & m) {
	Num r;
	for (int i = 0; i < 8; i++) r[7 - i] = (uint32_t)b[i * 4] << 24 | (uint32_t)b[i * 4 + 1] << 16 | (uint32_t)b[i * 4 + 2] << 8 | b[i * 4 + 3];
	return Below(r, m) ? r : Minus(r, m);
}
inline Bytes ToBytes(const Num & n) {
	Bytes out;
	for (int i = 7; i >= 0; i--) for (int s = 24; s >= 0; s -= 8) out.push_back((uint8_t)(n[i] >> s));
	return out;
}

// ---- DER, what certificates and signatures are written in
inline Bytes Join(std::initializer_list<Bytes> parts) {
	Bytes out;
	for (auto & p : parts) out.insert(out.end(), p.begin(), p.end());
	return out;
}
inline Bytes Der(uint8_t tag, const Bytes & body) {
	Bytes out = { tag };
	if (body.size() >= 256) out.insert(out.end(), { 0x82, (uint8_t)(body.size() >> 8), (uint8_t)body.size() });
	else if (body.size() >= 128) out.insert(out.end(), { 0x81, (uint8_t)body.size() });
	else out.push_back((uint8_t)body.size());
	out.insert(out.end(), body.begin(), body.end());
	return out;
}
inline Bytes DerNumber(const Num & n) {
	Bytes b = ToBytes(n);
	size_t skip = 0;
	while (skip < 31 && !b[skip]) skip++;
	b.erase(b.begin(), b.begin() + skip);
	if (b[0] & 0x80) b.insert(b.begin(), 0);
	return Der(0x02, b);
}
inline Bytes TextBytes(const char * text) { return Bytes(text, text + strlen(text)); }

struct Key {
	Hash secret;
	Num d;
	Bytes spki, certificate;   // the public key, and the certificate that says it is Jet2's, signed by itself

	// (the number only this signature may use comes from the key and what is signed: the same each time, as RFC 6979's is)
	Bytes Sign(const Bytes & data) const {
		Hash digest = HashOf(data);
		Num e = FromBytes(digest, N);
		for (uint8_t attempt = 0;; attempt++) {
			Sha256 h;
			h.Add(secret.data(), 32), h.Add(digest.data(), 32), h.Add(&attempt, 1);
			Num k = FromBytes(h.End(), N), x, y;
			if (Zero(k)) continue;
			Times(k, x, y);
			Num r = Below(x, N) ? x : Minus(x, N);
			Num s = Mul(Inverse(k, N), Add(e, Mul(r, d, N), N), N);
			if (!Zero(r) && !Zero(s)) return Der(0x30, Join({ DerNumber(r), DerNumber(s) }));
		}
	}
	explicit Key(const Hash & bytes) : secret(bytes), d(FromBytes(bytes, N)) {
		Num x, y;
		Times(d, x, y);
		const Bytes ecKey = { 0x06, 7, 0x2a, 0x86, 0x48, 0xce, 0x3d, 2, 1 }, p256 = { 0x06, 8, 0x2a, 0x86, 0x48, 0xce, 0x3d, 3, 1, 7 };
		const Bytes algorithm = Der(0x30, { 0x06, 8, 0x2a, 0x86, 0x48, 0xce, 0x3d, 4, 3, 2 });   // ecdsa-with-SHA256
		spki = Der(0x30, Join({ Der(0x30, Join({ ecKey, p256 })), Der(0x03, Join({ { 0, 4 }, ToBytes(x), ToBytes(y) })) }));
		Bytes name = Der(0x30, Der(0x31, Der(0x30, Join({ { 0x06, 3, 0x55, 4, 3 }, Der(0x0c, TextBytes("Jet2")) }))));
		Bytes valid = Der(0x30, Join({ Der(0x17, TextBytes("250101000000Z")), Der(0x18, TextBytes("20990101000000Z")) }));
		Bytes body = Der(0x30, Join({ Der(0xa0, { 2, 1, 2 }), { 2, 1, 1 }, algorithm, name, valid, name, spki }));
		certificate = Der(0x30, Join({ body, algorithm, Der(0x03, Join({ { 0 }, Sign(body) })) }));
	}
};

// ---- the package
inline void Put(Bytes & out, uint64_t value, int bytes) {
	for (int i = 0; i < bytes; i++) out.push_back((uint8_t)(value >> (8 * i)));
}
inline uint64_t Get(const uint8_t * p, int bytes) {
	uint64_t v = 0;
	for (int i = 0; i < bytes; i++) v |= (uint64_t)p[i] << (8 * i);
	return v;
}
inline Bytes Sized(const Bytes & data) {   // with its length before it
	Bytes out;
	Put(out, data.size(), 4);
	out.insert(out.end(), data.begin(), data.end());
	return out;
}
inline uint32_t Crc(const Bytes & data) {
	static const std::array<uint32_t, 256> table = [] {
		std::array<uint32_t, 256> t;
		for (uint32_t i = 0; i < 256; i++) {
			uint32_t c = i;
			for (int k = 0; k < 8; k++) c = c & 1 ? 0xedb88320 ^ c >> 1 : c >> 1;
			t[i] = c;
		}
		return t;
	}();
	uint32_t c = 0xffffffff;
	for (uint8_t b : data) c = table[(c ^ b) & 255] ^ c >> 8;
	return ~c;
}
inline FILE * Open(const std::filesystem::path & path, const char * mode) {
#ifdef _WIN32
	return _wfopen(path.c_str(), std::wstring(mode, mode + strlen(mode)).c_str());
#else
	return fopen(path.c_str(), mode);
#endif
}
inline bool ReadAll(const std::filesystem::path & path, Bytes & out) {
	std::error_code error;
	uint64_t size = std::filesystem::file_size(path, error);
	FILE * f = error ? nullptr : Open(path, "rb");
	if (!f) return false;
	out.resize((size_t)size);
	bool ok = fread(out.data(), 1, out.size(), f) == out.size();
	fclose(f);
	return ok;
}
// A file to put in the app: size bytes of from, starting at at
struct File { std::string name; std::filesystem::path from; uint64_t at, size; };
static const char * const KEY = "assets/android.key", * const GAME = "assets/game/";
inline bool Read(const File & file, Bytes & out) {
	FILE * f = Open(file.from, "rb");
	if (!f) return false;
	out.resize((size_t)file.size);
#ifdef _WIN32
	bool ok = !_fseeki64(f, (long long)file.at, SEEK_SET);
#else
	bool ok = !fseeko(f, (off_t)file.at, SEEK_SET);
#endif
	ok = ok && fread(out.data(), 1, out.size(), f) == out.size();
	fclose(f);
	return ok;
}

// The game and the key an app has in it, where they are in the app
inline std::vector<File> Added(const std::filesystem::path & app) {
	std::vector<File> files;
	std::error_code error;
	uint64_t size = std::filesystem::file_size(app, error);
	Bytes end, list;
	if (error || size < 22 || !Read({ "", app, size - 22, 22 }, end) || Get(&end[0], 4) != 0x06054b50) return files;
	if (!Read({ "", app, Get(&end[16], 4), Get(&end[12], 4) }, list)) return files;
	for (size_t at = 0; at + 46 <= list.size() && Get(&list[at], 4) == 0x02014b50;) {
		const uint8_t * e = &list[at];
		size_t length = (size_t)Get(e + 28, 2), next = at + 46 + length + (size_t)Get(e + 30, 2) + (size_t)Get(e + 32, 2);
		if (next > list.size()) return {};
		std::string name((const char *)e + 46, length);
		if (name == KEY || !name.compare(0, strlen(GAME), GAME)) {
			uint64_t header = Get(e + 42, 4);
			Bytes own;
			if (Get(e + 10, 2) != 0 || !Read({ "", app, header, 30 }, own)) return {};
			files.push_back({ name, app, header + 30 + Get(&own[26], 2) + Get(&own[28], 2), Get(e + 24, 4) });
		}
		at = next;
	}
	return files;
}

// The digests of a part of the file, a megabyte at a time, as the signature wants them
struct Chunks {
	Bytes & digests;
	uint32_t & count;
	Bytes held;
	void Add(const uint8_t * p, size_t bytes) {
		while (bytes) {
			size_t n = (std::min)(bytes, ((size_t)1 << 20) - held.size());
			held.insert(held.end(), p, p + n);
			p += n, bytes -= n;
			if (held.size() == (size_t)1 << 20) End();
		}
	}
	void End() {
		if (held.empty()) return;
		Bytes head = { 0xa5 };
		Put(head, held.size(), 4);
		Sha256 s;
		s.Add(head.data(), head.size()), s.Add(held.data(), held.size());
		Hash h = s.End();
		digests.insert(digests.end(), h.begin(), h.end());
		count++;
		held.clear();
	}
};

// base (an android.apk) with the files in it, signed, written to f. What went wrong, or none. progress: tenths of a percent.
inline const wchar_t * Write(const Bytes & app, std::vector<File> files, FILE * f, const Hash & secret, const std::atomic<bool> & stop,
                             const std::function<void(int)> & progress) {
	const wchar_t * const bad = L"android.apk, beside the launcher, is damaged. Unpack the whole release again.";
	if (app.size() < 22) return bad;
	// the app's directory, and its old signature before that, which goes
	const uint8_t * end = &app[app.size() - 22];
	if (Get(end, 4) != 0x06054b50) return bad;
	uint64_t entries = Get(end + 10, 2), listSize = Get(end + 12, 4), listAt = Get(end + 16, 4), contents = listAt;
	if (listAt + listSize > app.size() - 22 || listAt < 32) return bad;
	if (!memcmp(&app[listAt - 16], "APK Sig Block 42", 16)) {
		uint64_t block = Get(&app[listAt - 24], 8) + 8;
		if (block > listAt) return bad;
		contents = listAt - block;
	}
	Bytes list(app.begin() + listAt, app.begin() + listAt + listSize);

	uint64_t total = 1, done = 0;
	for (const File & file : files) total += file.size;
	std::sort(files.begin(), files.end(), [](const File & a, const File & b) { return a.name < b.name; });
	Bytes digests;
	uint32_t count = 0;
	Chunks chunks{ digests, count };
	uint64_t at = 0;
	const wchar_t * failed = nullptr;
	auto write = [&](const uint8_t * p, size_t bytes, bool sign) {
		if (!failed && fwrite(p, 1, bytes, f) != bytes) failed = L"Could not write the Android app. The disk may be full.";
		if (sign) chunks.Add(p, bytes);
		at += bytes;
	};
	write(app.data(), (size_t)contents, true);
	Bytes data;
	for (size_t i = 0; !failed && i < files.size(); i++) {
		if (stop) failed = L"";
		else if (!Read(files[i], data)) failed = L"Could not read the game's files. Unpack your disc image again.";
		// (a package of 4 GB or more is one Android does not install)
		else if (at + data.size() + 1024 + list.size() > 0xff000000u) failed = L"The game folder is too large for an Android app. It should hold only the game's files.";
		if (failed) break;
		const std::string & name = files[i].name;
		Bytes common;   // what the file's header and its line of the directory share: stored, of 1980
		Put(common, 10, 2), Put(common, 0, 2), Put(common, 0, 2), Put(common, 0, 2), Put(common, 0x21, 2);
		Put(common, Crc(data), 4), Put(common, data.size(), 4), Put(common, data.size(), 4), Put(common, name.size(), 2), Put(common, 0, 2);
		Bytes header;
		Put(header, 0x04034b50, 4);
		header.insert(header.end(), common.begin(), common.end());
		header.insert(header.end(), name.begin(), name.end());
		Put(list, 0x02014b50, 4), Put(list, 10, 2);
		list.insert(list.end(), common.begin(), common.end());
		Put(list, 0, 2), Put(list, 0, 2), Put(list, 0, 2), Put(list, 0, 4), Put(list, at, 4);
		list.insert(list.end(), name.begin(), name.end());
		write(header.data(), header.size(), true);
		write(data.data(), data.size(), true);
		done += data.size();
		if (progress) progress((int)(done * 1000 / total));
	}
	if (!failed) {
		chunks.End();
		// the end, which the signature takes as saying that the directory is where the signature is
		auto ending = [&](uint64_t where) {
			Bytes e;
			Put(e, 0x06054b50, 4), Put(e, 0, 4), Put(e, entries + files.size(), 2), Put(e, entries + files.size(), 2);
			Put(e, list.size(), 4), Put(e, where, 4), Put(e, 0, 2);
			return e;
		};
		chunks.Add(list.data(), list.size()), chunks.End();
		Bytes last = ending(at);
		chunks.Add(last.data(), last.size()), chunks.End();
		Bytes head = { 0x5a };
		Put(head, count, 4);
		Hash digest = HashOf(Join({ head, digests }));

		const uint32_t ECDSA_SHA256 = 0x0201;
		Key key(secret);
		Bytes kind;
		Put(kind, ECDSA_SHA256, 4);
		Bytes said = Join({ Sized(Sized(Join({ kind, Sized(Bytes(digest.begin(), digest.end())) }))), Sized(Sized(key.certificate)), Sized({}) });
		Bytes signer = Join({ Sized(said), Sized(Sized(Join({ kind, Sized(key.Sign(said)) }))), Sized(key.spki) });
		Bytes value = Sized(Sized(signer)), block;
		uint64_t size = 8 + 4 + value.size() + 8 + 16;
		Put(block, size, 8), Put(block, 4 + value.size(), 8), Put(block, 0x7109871a, 4);
		block.insert(block.end(), value.begin(), value.end());
		Put(block, size, 8);
		for (char c : std::string("APK Sig Block 42")) block.push_back((uint8_t)c);
		write(block.data(), block.size(), false);
		last = ending(at);
		write(list.data(), list.size(), false);
		write(last.data(), last.size(), false);
	}
	return failed;
}

// The app of the computer's launcher: base with the game folder and the key's file in it, as out
inline const wchar_t * Make(const std::filesystem::path & base, const std::filesystem::path & game, const std::filesystem::path & key,
                            const std::filesystem::path & out, const Hash & secret, const std::atomic<bool> & stop, const std::function<void(int)> & progress) {
	namespace fs = std::filesystem;
	std::error_code error;
	Bytes app;
	if (!ReadAll(base, app)) return L"android.apk, beside the launcher, is damaged. Unpack the whole release again.";
	std::vector<File> files;
	for (fs::recursive_directory_iterator i(game, error), last; !error && i != last; i.increment(error)) {
		if (i->path().filename().string()[0] == '.' || !i->is_regular_file(error)) continue;
		files.push_back({ GAME + fs::relative(i->path(), game, error).generic_string(), i->path(), 0, i->file_size(error) });
	}
	if (error || files.empty()) return L"Could not read the game's files. Unpack your disc image again.";
	files.push_back({ KEY, key, 0, secret.size() });
	fs::path partial = out;
	partial += ".partial";
	FILE * f = Open(partial, "wb");
	if (!f) return L"Could not write the Android app. Move this folder somewhere you can write to, such as Documents.";
	const wchar_t * failed = Write(app, files, f, secret, stop, progress);
	if (fclose(f) && !failed) failed = L"Could not write the Android app. The disk may be full.";
	if (!failed) {
		fs::remove(out, error);
		fs::rename(partial, out, error);
		if (error) failed = L"Could not replace the Android app made before. Close whatever is using it and try again.";
	}
	if (failed) fs::remove(partial, error);
	return failed;
}
}
