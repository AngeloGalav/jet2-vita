// The host's port, opened in its router.
//
// A home router sends on only what answers something sent out through it: a player who has the host's code sends to
// the host's internet address and the router drops it. A game with no server of its own has one way round that needs
// nothing of its players: the host's game asks its router to send a port on to it, which most home routers do when
// asked from inside (UPnP's Internet Gateway Device, or NAT-PMP, Apple's and some others'). Both are tried, UPnP first:
//
//   UPnP: a search of the local network (SSDP, a UDP multicast) is answered by the router with the address of its
//   description, an XML document that names its WAN connection service and where that is spoken to; the mapping is
//   asked of it there (SOAP over HTTP: AddPortMapping), for as long as the router keeps it (a time is refused by many).
//   NAT-PMP: twelve bytes to the gateway's port 5351, for two hours, asked again each hour.
//
// The mapping is taken away when the game is no longer hosted. Only addresses of a private network are spoken to: what
// answers the search says where its description is, and that is not to be anywhere else.
#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <iphlpapi.h>
#include <winhttp.h>
#else
#include <windows.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <poll.h>
#include <unistd.h>
#include <errno.h>
#include "net.h"   // HostHttp
#endif
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <mutex>
#include <string>
#include <thread>
#include <vector>
#include "host.h"
#include "portmap.h"

#ifndef _WIN32
// Winsock's names, for the sockets of the other systems
typedef int SOCKET;
#define INVALID_SOCKET (-1)
#define closesocket close
#endif

namespace {

enum { NONE, UPNP, NATPMP };
struct Mapping {
	int state = -1;              // PortMapState's
	int kind = NONE;
	uint32_t lan = 0, gateway = 0, externalIp = 0;
	int port = 0, externalPort = 0;
	std::string control, service;   // UPnP's: where the router's WAN service is spoken to, and its type
	ULONGLONG renewAt = 0;       // NAT-PMP's: when to ask again
};
std::mutex s_lock;
Mapping s_map;
int s_generation;                // each Open and Close begins another: a thread of an older one leaves nothing

bool Private(uint32_t ip) {      // in the network's byte order
	uint32_t a = ntohl(ip);
	return a >> 24 == 10 || a >> 20 == 0xAC1 || a >> 16 == 0xC0A8 || a >> 16 == 0xA9FE;
}

// Whether something has come to the socket, waited for that long at most
bool Readable(SOCKET s, long long microseconds) {
#ifdef _WIN32
	fd_set set;
	FD_ZERO(&set);
	FD_SET(s, &set);
	timeval wait = { 0, (long)microseconds };
	return select(0, &set, nullptr, nullptr, &wait) > 0;
#else
	pollfd waited = { s, POLLIN, 0 };
	return poll(&waited, 1, (int)((microseconds + 999) / 1000)) > 0;
#endif
}

// ---- NAT-PMP (RFC 6886) ----

// The router: where this machine sends what is for the internet (in the network's byte order), 0 if it cannot be told
uint32_t Gateway() {
#ifdef _WIN32
	MIB_IPFORWARDROW row = {};
	if (GetBestRoute(htonl(0x08080808), 0, &row) != NO_ERROR) return 0;
	return row.dwForwardNextHop;
#elif defined(__linux__)
	// The kernel's table of routes, a line each: the interface, the destination, the gateway, the flags, two counts,
	// the metric and the mask, the numbers in hexadecimal but the metric, an address as its four bytes are in memory.
	// The route to everywhere (no destination, no mask) through a gateway (flag 2) of the lowest metric is the one.
	uint32_t gateway = 0;
	unsigned best = ~0u;
	if (FILE * routes = fopen("/proc/net/route", "r")) {
		char line[256];
		while (fgets(line, sizeof line, routes)) {
			unsigned destination, via, flags, metric, mask;
			if (sscanf(line, "%*s %x %x %x %*d %*d %u %x", &destination, &via, &flags, &metric, &mask) != 5) continue;
			if (destination || mask || !(flags & 2) || !via || metric >= best) continue;
			gateway = via;
			best = metric;
		}
		fclose(routes);
	}
	return gateway;
#else
	return 0;
#endif
}

// The mapping asked for a time (0: taken away)
bool NatPmp(uint32_t gateway, int port, int seconds, int & externalPort) {
	if (!gateway || !Private(gateway)) return false;
	SOCKET s = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
	if (s == INVALID_SOCKET) return false;
	sockaddr_in to = {};
	to.sin_family = AF_INET;
	to.sin_port = htons(5351);
	to.sin_addr.s_addr = gateway;
	bool ok = false;
	if (!connect(s, (sockaddr *)&to, sizeof to)) {
		uint8_t request[12] = { 0, 1, 0, 0, (uint8_t)(port >> 8), (uint8_t)port,
		                        (uint8_t)(seconds ? port >> 8 : 0), (uint8_t)(seconds ? port : 0),
		                        (uint8_t)(seconds >> 24), (uint8_t)(seconds >> 16), (uint8_t)(seconds >> 8), (uint8_t)seconds };
		for (int tries = 0; tries < 2 && !ok; tries++) {
			if (send(s, (const char *)request, sizeof request, 0) != sizeof request) break;
			if (!Readable(s, 250000 << tries)) continue;
			uint8_t answer[16];
			int got = (int)recv(s, (char *)answer, sizeof answer, 0);
			if (got < 0) break;      // nothing at that port: no NAT-PMP here
			if (got == 16 && answer[0] == 0 && answer[1] == 129 && !answer[2] && !answer[3] &&
			    (answer[8] << 8 | answer[9]) == port) {
				externalPort = answer[10] << 8 | answer[11];
				ok = true;
			}
		}
	}
	closesocket(s);
	return ok;
}

// ---- UPnP ----

// The addresses of the descriptions of what answers a search for a router
std::vector<std::string> Search(uint32_t lan) {
	std::vector<std::string> found;
	SOCKET s = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
	if (s == INVALID_SOCKET) return found;
	sockaddr_in local = {};
	local.sin_family = AF_INET;
	local.sin_addr.s_addr = lan;
	bind(s, (sockaddr *)&local, sizeof local);
	in_addr from;
	from.s_addr = lan;
	setsockopt(s, IPPROTO_IP, IP_MULTICAST_IF, (const char *)&from, sizeof from);
	DWORD hops = 2;
	setsockopt(s, IPPROTO_IP, IP_MULTICAST_TTL, (const char *)&hops, sizeof hops);
	sockaddr_in all = {};
	all.sin_family = AF_INET;
	all.sin_port = htons(1900);
	inet_pton(AF_INET, "239.255.255.250", &all.sin_addr);
	static const char * const kinds[] = {
		"urn:schemas-upnp-org:device:InternetGatewayDevice:1", "urn:schemas-upnp-org:device:InternetGatewayDevice:2",
		"urn:schemas-upnp-org:service:WANIPConnection:1", "urn:schemas-upnp-org:service:WANPPPConnection:1",
	};
	for (int twice = 0; twice < 2; twice++) {
		for (const char * kind : kinds) {
			char ask[256];
			int n = snprintf(ask, sizeof ask, "M-SEARCH * HTTP/1.1\r\nHOST: 239.255.255.250:1900\r\nMAN: \"ssdp:discover\"\r\n"
			                 "MX: 1\r\nST: %s\r\n\r\n", kind);
			sendto(s, ask, n, 0, (sockaddr *)&all, sizeof all);
		}
	}
	// a second and a half for the first answer, then a little longer for the others
	ULONGLONG until = GetTickCount64() + 1500;
	for (;;) {
		ULONGLONG now = GetTickCount64();
		if (now >= until) break;
		if (!Readable(s, (long)(until - now) * 1000)) break;
		char answer[2048];
		sockaddr_in who = {};
		socklen_t size = sizeof who;
		int got = (int)recvfrom(s, answer, sizeof answer - 1, 0, (sockaddr *)&who, &size);
		if (got <= 0) continue;
		answer[got] = 0;
		if (strncmp(answer, "HTTP/1.1 200", 12)) continue;
		for (char * line = answer; line; line = strstr(line, "\r\n") ? strstr(line, "\r\n") + 2 : nullptr) {
			if (_strnicmp(line, "location:", 9)) continue;
			char * at = line + 9;
			while (*at == ' ') at++;
			std::string location(at, strcspn(at, "\r\n"));
			bool have = false;
			for (auto & f : found) have |= f == location;
			if (!have && found.size() < 4) found.push_back(location);
			if (GetTickCount64() + 250 < until) until = GetTickCount64() + 250;
			break;
		}
	}
	closesocket(s);
	return found;
}

// A request of something on the local network, plain HTTP: a GET, or with an action a SOAP POST. The status and
// what was answered; false if nothing was
bool Request(const std::string & url, const std::string & action, const std::string & body, int & status, std::string & answer) {
#ifndef _WIN32
	if (strncasecmp(url.c_str(), "http://", 7)) return false;
	size_t end = url.find_first_of(":/?#", 7);
	std::string host = url.substr(7, end == std::string::npos ? end : end - 7), headers;
	in_addr ip = {};
	if (inet_pton(AF_INET, host.c_str(), &ip) != 1 || !Private(ip.s_addr)) return false;
	if (!action.empty()) headers = "Content-Type: text/xml; charset=\"utf-8\"\r\nSOAPAction: \"" + action + "\"\r\n";
	return HostHttp(url, action.empty() ? "GET" : "POST", headers, body, 2000, 1 << 19, status, answer);
#else
	std::wstring wide(url.begin(), url.end());
	wchar_t host[128] = {}, path[1024] = {};
	URL_COMPONENTS parts = { sizeof parts };
	parts.lpszHostName = host, parts.dwHostNameLength = 127;
	parts.lpszUrlPath = path, parts.dwUrlPathLength = 1023;
	parts.dwExtraInfoLength = (DWORD)-1;
	if (!WinHttpCrackUrl(wide.c_str(), 0, 0, &parts) || parts.nScheme != INTERNET_SCHEME_HTTP) return false;
	std::string narrow;
	for (wchar_t * c = host; *c; c++) narrow += (char)*c;
	in_addr ip = {};
	if (inet_pton(AF_INET, narrow.c_str(), &ip) != 1 || !Private(ip.s_addr)) return false;
	std::wstring full = path;
	if (parts.lpszExtraInfo) full.append(parts.lpszExtraInfo, parts.dwExtraInfoLength);
	bool ok = false;
	HINTERNET session = WinHttpOpen(L"Jet2", WINHTTP_ACCESS_TYPE_NO_PROXY, nullptr, nullptr, 0);
	HINTERNET connect = session ? WinHttpConnect(session, host, parts.nPort, 0) : nullptr;
	HINTERNET request = connect ? WinHttpOpenRequest(connect, action.empty() ? L"GET" : L"POST", full.c_str(), nullptr, nullptr,
	                                                 nullptr, 0) : nullptr;
	if (request) {
		WinHttpSetTimeouts(request, 2000, 2000, 2000, 3000);
		std::wstring headers;
		if (!action.empty())
			headers = L"Content-Type: text/xml; charset=\"utf-8\"\r\nSOAPAction: \"" + std::wstring(action.begin(), action.end()) + L"\"\r\n";
		DWORD code = 0, size = sizeof code, got = 0;
		if (WinHttpSendRequest(request, headers.empty() ? nullptr : headers.c_str(), (DWORD)headers.size(),
		                       body.empty() ? nullptr : (void *)body.data(), (DWORD)body.size(), (DWORD)body.size(), 0) &&
		    WinHttpReceiveResponse(request, nullptr) &&
		    WinHttpQueryHeaders(request, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, nullptr, &code, &size, nullptr)) {
			char buffer[4096];
			ok = true;
			status = (int)code;
			answer.clear();
			while (answer.size() < (1 << 19) && WinHttpReadData(request, buffer, sizeof buffer, &got) && got) answer.append(buffer, got);
		}
	}
	if (request) WinHttpCloseHandle(request);
	if (connect) WinHttpCloseHandle(connect);
	if (session) WinHttpCloseHandle(session);
	return ok;
#endif
}

// What is between <name> and </name>, the first from `from`
std::string Tag(const std::string & xml, const char * name, size_t from = 0) {
	std::string open = std::string("<") + name + ">", close = std::string("</") + name + ">";
	size_t a = xml.find(open, from);
	if (a == std::string::npos) return "";
	a += open.size();
	size_t b = xml.find(close, a);
	if (b == std::string::npos) return "";
	std::string out = xml.substr(a, b - a);
	while (!out.empty() && isspace((unsigned char)out.back())) out.pop_back();
	while (!out.empty() && isspace((unsigned char)out.front())) out.erase(0, 1);
	return out;
}

std::string Origin(const std::string & url) {   // "http://host:port"
	size_t a = url.find("://");
	if (a == std::string::npos) return "";
	size_t b = url.find('/', a + 3);
	return url.substr(0, b);
}

// The WAN connection services a description names: where each is spoken to, and its type
std::vector<std::pair<std::string, std::string>> Services(const std::string & location) {
	std::vector<std::pair<std::string, std::string>> out;
	int status = 0;
	std::string xml;
	if (!Request(location, "", "", status, xml) || status != 200) return out;
	std::string base = Tag(xml, "URLBase");
	base = Origin(base.empty() ? location : base);
	for (size_t at = 0; (at = xml.find("<service>", at)) != std::string::npos; at += 9) {
		size_t end = xml.find("</service>", at);
		if (end == std::string::npos) break;
		std::string block = xml.substr(at, end - at), type = Tag(block, "serviceType"), control = Tag(block, "controlURL");
		if (control.empty() || (type.find(":WANIPConnection:") == std::string::npos && type.find(":WANPPPConnection:") == std::string::npos))
			continue;
		if (control.compare(0, 7, "http://")) control = base + (control[0] == '/' ? "" : "/") + control;
		out.push_back({ control, type });
	}
	return out;
}

// An action of a WAN service; the status, and what it answered
int Soap(const std::string & control, const std::string & service, const char * action, const std::string & arguments,
         std::string & answer) {
	std::string body = "<?xml version=\"1.0\"?>\r\n<s:Envelope xmlns:s=\"http://schemas.xmlsoap.org/soap/envelope/\" "
	                   "s:encodingStyle=\"http://schemas.xmlsoap.org/soap/encoding/\"><s:Body><u:" + std::string(action) +
	                   " xmlns:u=\"" + service + "\">" + arguments + "</u:" + action + "></s:Body></s:Envelope>\r\n";
	int status = 0;
	if (!Request(control, service + "#" + action, body, status, answer)) return 0;
	return status;
}

bool Upnp(Mapping & m) {
	char lan[32];
	in_addr a;
	a.s_addr = m.lan;
	inet_ntop(AF_INET, &a, lan, sizeof lan);
	for (auto & location : Search(m.lan)) {
		for (auto & service : Services(location)) {
			// the port itself, or one of the next few if the router has given it to another machine
			for (int external = m.port; external < m.port + 4; external++) {
				std::string answer, arguments =
					"<NewRemoteHost></NewRemoteHost><NewExternalPort>" + std::to_string(external) + "</NewExternalPort>"
					"<NewProtocol>UDP</NewProtocol><NewInternalPort>" + std::to_string(m.port) + "</NewInternalPort>"
					"<NewInternalClient>" + lan + "</NewInternalClient><NewEnabled>1</NewEnabled>"
					"<NewPortMappingDescription>Jet2</NewPortMappingDescription><NewLeaseDuration>0</NewLeaseDuration>";
				int status = Soap(service.first, service.second, "AddPortMapping", arguments, answer);
				if (status == 200) {
					m.kind = UPNP;
					m.control = service.first, m.service = service.second;
					m.externalPort = external;
					if (Soap(service.first, service.second, "GetExternalIPAddress", "", answer) == 200) {
						in_addr ip = {};
						if (inet_pton(AF_INET, Tag(answer, "NewExternalIPAddress").c_str(), &ip) == 1) m.externalIp = ip.s_addr;
					}
					return true;
				}
				HostLog("net: the router would not open port %d (%d %s)", external, status, Tag(answer, "errorCode").c_str());
				if (Tag(answer, "errorCode") != "718") break;   // 718: the port is another machine's
			}
		}
	}
	return false;
}

void Remove(const Mapping & m) {
	if (m.kind == UPNP) {
		std::string answer;
		Soap(m.control, m.service, "DeletePortMapping", "<NewRemoteHost></NewRemoteHost><NewExternalPort>" +
		     std::to_string(m.externalPort) + "</NewExternalPort><NewProtocol>UDP</NewProtocol>", answer);
	} else if (m.kind == NATPMP) {
		int port;
		NatPmp(m.gateway, m.port, 0, port);
	}
}

void Work(int generation, Mapping m) {
	m.gateway = Gateway();
	if (!Upnp(m) && NatPmp(m.gateway, m.port, 7200, m.externalPort)) {
		m.kind = NATPMP;
		m.renewAt = GetTickCount64() + 3600 * 1000;
	}
	m.state = m.kind ? 1 : -1;
	if (m.kind) HostLog("net: the router sends port %d here (%s)", m.externalPort, m.kind == UPNP ? "UPnP" : "NAT-PMP");
	else HostLog("net: the router did not open a port (no UPnP or NAT-PMP)");
	{
		std::lock_guard<std::mutex> guard(s_lock);
		if (generation == s_generation) { s_map = m; return; }
	}
	Remove(m);   // the game was no longer hosted by the time the router answered
}

}  // namespace

void PortMapOpen(uint32_t lan, int port) {
	PortMapClose(false);
	if (!Private(lan) || port <= 0) return;   // a machine with an internet address of its own has no router to ask
	Mapping m;
	m.state = 0;
	m.lan = lan;
	m.port = port;
	int generation;
	{
		std::lock_guard<std::mutex> guard(s_lock);
		generation = ++s_generation;
		s_map = m;
	}
	std::thread(Work, generation, m).detach();
}

int PortMapState(int * externalPort, uint32_t * externalIp) {
	std::lock_guard<std::mutex> guard(s_lock);
	*externalPort = s_map.externalPort;
	*externalIp = s_map.externalIp;
	return s_map.state;
}

void PortMapKeep() {
	Mapping m;
	{
		std::lock_guard<std::mutex> guard(s_lock);
		if (s_map.kind != NATPMP || GetTickCount64() < s_map.renewAt) return;
		s_map.renewAt = GetTickCount64() + 3600 * 1000;
		m = s_map;
	}
	std::thread([m] { int port; NatPmp(m.gateway, m.port, 7200, port); }).detach();
}

void PortMapClose(bool wait) {
	Mapping m;
	{
		std::lock_guard<std::mutex> guard(s_lock);
		m = s_map;
		s_map = Mapping();
		s_generation++;
	}
	if (m.state != 1) return;
	std::thread closing(Remove, m);
	if (wait) closing.join();
	else closing.detach();
}
