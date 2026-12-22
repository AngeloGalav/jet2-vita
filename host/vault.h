#pragma once
// What a player has of the world's server without being in the world (host/netwire.h's LINK and SAVE): a session of
// its own with the server, made, asked and closed by whoever wants something of it. The launcher's Link page makes the
// code that makes another device this player, and takes one; the game's host/sync.cpp keeps the story's save the same
// on every device of the player's. Both compile this file, and the game's own session with the world (host/online.cpp)
// is none of its business: nobody has to be online, or ever to have been.
//
// A session waits for its answers where it is called, a few seconds at the most: it is a thread's of its own to call.
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <bcrypt.h>
#ifndef _WIN32
#include <sys/select.h>
#endif
#include <stdio.h>
#include <chrono>
#include <string>
#include <vector>
#include "netwire.h"

namespace vault {

using namespace wire;

inline double Clock() {
	static const auto start = std::chrono::steady_clock::now();
	return std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
}

struct Session {
	SOCKET socket = INVALID_SOCKET;
	sockaddr_in server = {};
	Link link;

	~Session() { Close(); }
	void Close() {
		if (socket != INVALID_SOCKET) closesocket(socket);
		socket = INVALID_SOCKET;
	}

	// A packet from the server within so long: its kind, the whole of it in packet; 0: none
	int Receive(uint8_t * packet, size_t & size, double seconds) {
		double until = Clock() + seconds;
		for (;;) {
			double left = until - Clock();
			if (left < 0) left = 0;
			fd_set set;
			FD_ZERO(&set);
			FD_SET(socket, &set);
			timeval timeout = {};
			timeout.tv_sec = (long)left;
			timeout.tv_usec = (int)((left - (long)left) * 1e6);
			if (select((int)socket + 1, &set, nullptr, nullptr, &timeout) <= 0) return 0;
			sockaddr_in from = {};
			socklen_t fromSize = sizeof from;
			int got = (int)recvfrom(socket, (char *)packet, MAX_PACKET, 0, (sockaddr *)&from, &fromSize);
			if (got <= 0) {
				if (Clock() >= until) return 0;
				continue;
			}
			if (from.sin_addr.s_addr != server.sin_addr.s_addr || from.sin_port != server.sin_port) continue;
			size = (size_t)got;
			int kind = Kind(packet, size);
			if (kind) return kind;
		}
	}

	// The server at address[:port], whose key is the one named when one is: true once the session's key is made
	bool Open(const std::string & address, const std::string & key, double seconds = 4) {
		static bool started;
		if (!started) {
			WSADATA data;
			if (WSAStartup(MAKEWORD(2, 2), &data)) return false;
			started = true;
		}
		std::string host = address;
		int port = DEFAULT_PORT;
		size_t colon = address.rfind(':');
		if (colon != std::string::npos) {
			host = address.substr(0, colon);
			port = atoi(address.c_str() + colon + 1);
		}
		addrinfo hints = {}, * found = nullptr;
		hints.ai_family = AF_INET;
		hints.ai_socktype = SOCK_DGRAM;
		if (host.empty() || port <= 0 || port > 65535 || getaddrinfo(host.c_str(), nullptr, &hints, &found) || !found) {
			if (found) freeaddrinfo(found);
			return false;
		}
		server = *(sockaddr_in *)found->ai_addr;
		server.sin_port = htons((u_short)port);
		freeaddrinfo(found);
		Close();
		socket = ::socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
		if (socket == INVALID_SOCKET) return false;
		uint8_t secret[32], game[32], pinned[32];
		BCryptGenRandom(nullptr, secret, 32, BCRYPT_USE_SYSTEM_PREFERRED_RNG);
		crypto_x25519_public_key(game, secret);
		bool pin = !key.empty();
		if (pin && !FromHex(key, pinned, 32)) return false;
		link = Link();
		double until = Clock() + seconds;
		while (Clock() < until) {
			uint8_t hello[HELLO_SIZE] = {};
			Header(hello, HELLO, 0);
			memcpy(hello + HEADER, game, 32);
			sendto(socket, (const char *)hello, (int)sizeof hello, 0, (const sockaddr *)&server, sizeof server);
			uint8_t packet[MAX_PACKET];
			size_t size = 0;
			double again = Clock() + 0.5;
			while (Clock() < again) {
				if (Receive(packet, size, again - Clock()) != WELCOME || size < HEADER + 80) continue;
				const uint8_t * lasting = packet + HEADER, * fresh = packet + HEADER + 32, * proof = packet + HEADER + 64;
				if (pin && crypto_verify32(pinned, lasting)) return false;   // not the server this game knows
				uint8_t a[32], b[32], expected[16];
				crypto_x25519(a, secret, lasting);
				crypto_x25519(b, secret, fresh);
				link.session = SessionOf(packet);
				SessionKey(lasting, fresh, game, a, b, link.key);
				crypto_wipe(a, 32);
				crypto_wipe(b, 32);
				WelcomeProof(link.key, link.session, expected);
				if (crypto_verify16(expected, proof)) continue;   // not an answer to this HELLO
				crypto_wipe(secret, 32);
				return true;
			}
		}
		return false;
	}

	void Send(Type type, const Writer & w) {
		if (w.full || socket == INVALID_SOCKET) return;
		uint8_t packet[MAX_PACKET];
		size_t size = Seal(link, packet, type, w.data, w.size);
		sendto(socket, (const char *)packet, (int)size, 0, (const sockaddr *)&server, sizeof server);
	}

	// The next packet of a kind within so long, opened: its body. False: none came
	bool Wait(Type type, std::vector<uint8_t> & body, double seconds) {
		double until = Clock() + seconds;
		while (Clock() < until) {
			uint8_t packet[MAX_PACKET];
			size_t size = 0, bodySize = 0;
			int kind = Receive(packet, size, until - Clock());
			if (!kind) return false;
			if (kind != type || SessionOf(packet) != link.session || !Open(link, packet, size, bodySize)) continue;
			body.assign(packet + HEADER, packet + HEADER + bodySize);
			return true;
		}
		return false;
	}

	// Asked until it is answered, a few times: the answer the question takes (answered says whether a body is one)
	template <class Answered> bool Ask(Type type, const Writer & w, Answered answered, double seconds = 4) {
		double until = Clock() + seconds;
		while (Clock() < until) {
			Send(type, w);
			double again = Clock() + 0.6;
			std::vector<uint8_t> body;
			while (Clock() < again && Wait(type, body, again - Clock())) {
				Reader r{ body.data(), body.size() };
				if (answered(r)) return true;
			}
		}
		return false;
	}

private:
	static bool Open(Link & l, uint8_t * packet, size_t size, size_t & bodySize) { return wire::Open(l, packet, size, bodySize); }
};

// ---- the secret that is the player (save/online.key) ----
// The one of a save folder; made there, when it has none and one is to be made
inline bool ReadSecret(const std::wstring & path, uint8_t secret[32], bool make) {
	if (FILE * f = _wfopen(path.c_str(), L"rb")) {
		bool ok = fread(secret, 1, 32, f) == 32;
		fclose(f);
		if (ok) return true;
	}
	if (!make) return false;
	BCryptGenRandom(nullptr, secret, 32, BCRYPT_USE_SYSTEM_PREFERRED_RNG);
	FILE * f = _wfopen(path.c_str(), L"wb");
	if (!f) return false;
	bool ok = fwrite(secret, 1, 32, f) == 32;
	return (fclose(f) == 0) && ok;
}

// Another device's secret is this one's from now on: the one it had is kept beside it, online.key.old
inline bool KeepSecret(const std::wstring & path, const uint8_t secret[32]) {
	std::wstring fresh = path + L".new";
	FILE * f = _wfopen(fresh.c_str(), L"wb");
	if (!f) return false;
	bool ok = fwrite(secret, 1, 32, f) == 32;
	ok = (fclose(f) == 0) && ok;
	if (!ok) return false;
	if (GetFileAttributesW(path.c_str()) != INVALID_FILE_ATTRIBUTES) {
		CopyFileW(path.c_str(), (path + L".old").c_str(), FALSE);
		DeleteFileW(path.c_str());
	}
	DeleteFileW((path.substr(0, path.size() - 3) + L"last").c_str());   // (which of the other player's characters was played last: host/online.cpp)
	return MoveFileExW(fresh.c_str(), path.c_str(), 0) != 0;
}

// ---- linking (netwire.h's LINK) ----
// A code for this player, and how many seconds it is good for. 1: there it is; 0: the server did not answer
inline int LinkMake(Session & session, const uint8_t secret[32], std::string & code, int & seconds) {
	Writer w;
	w.u8(LINK_MAKE);
	w.bytes(secret, 32);
	bool ok = session.Ask(LINK, w, [&](Reader & r) {
		if (r.u8() != LINK_MAKE) return false;
		code = r.str();
		seconds = r.u16();
		return r.ok && code.size() == LINK_CODE && LinkCode(code) == code;
	});
	crypto_wipe(w.data, sizeof w.data);
	return ok ? 1 : 0;
}

// The player a code is of. 1: their secret; -1: the server has no such code; 0: it did not answer
inline int LinkTake(Session & session, const std::string & code, uint8_t secret[32]) {
	Writer w;
	w.u8(LINK_TAKE);
	w.str(LinkCode(code));
	int result = 0;
	session.Ask(LINK, w, [&](Reader & r) {
		if (r.u8() != LINK_TAKE) return false;
		bool found = r.u8() != 0;
		if (found) r.bytes(secret, 32);
		if (!r.ok) return false;
		result = found ? 1 : -1;
		return true;
	});
	return result;
}

}  // namespace vault
