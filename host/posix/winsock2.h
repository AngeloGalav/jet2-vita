// <winsock2.h> for the systems that are not Windows: Berkeley sockets under Winsock's names, as the host's units
// that came from Windows use them (net.cpp, online.cpp, vault.h).
#pragma once
#include <windows.h>
#include <errno.h>
#include <fcntl.h>
#include <netdb.h>
#include <poll.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/ioctl.h>
#include <sys/socket.h>
#include <sys/types.h>

typedef int SOCKET;
#define INVALID_SOCKET (-1)
#define SOCKET_ERROR (-1)
#define closesocket close
#define WSAGetLastError() errno
#define WSAECONNRESET ECONNRESET
#define WSAEMSGSIZE EMSGSIZE
#define WSAEWOULDBLOCK EWOULDBLOCK
typedef struct pollfd WSAPOLLFD;
#define WSAPoll poll
#ifndef MAKEWORD
#define MAKEWORD(low, high) ((WORD)(((BYTE)(low)) | ((WORD)((BYTE)(high))) << 8))
#endif

struct WSADATA { WORD wVersion; };
static inline int WSAStartup(WORD, WSADATA * data) { data->wVersion = 0x202; return 0; }
static inline int WSACleanup() { return 0; }
static inline int ioctlsocket(SOCKET s, unsigned long request, u_long * value) {
	int v = (int)*value;
	return ioctl(s, request, &v);
}
// Windows' WSAIoctl is asked one thing (SIO_UDP_CONNRESET, off): what these systems do already
#define IOC_VENDOR 0x18000000
#define _WSAIOW(x, y) ((x) | (y))
static inline int WSAIoctl(SOCKET, DWORD, void *, DWORD, void *, DWORD, DWORD * bytes, void *, void *) { if (bytes) *bytes = 0; return 0; }
