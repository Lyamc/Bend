#ifndef FTLC_WINSOCK2_H
#define FTLC_WINSOCK2_H
#include <stdint.h>
#include <stddef.h>

typedef uintptr_t SOCKET;
typedef uint16_t ADDRESS_FAMILY;
typedef int socklen_t;
#define INVALID_SOCKET ((SOCKET)(~0ULL))
#define SOCKET_ERROR (-1)

#define AF_UNSPEC 0
#define AF_INET   2
#define AF_INET6  23
#define SOCK_STREAM 1
#define SOCK_DGRAM  2
#define IPPROTO_TCP 6
#define IPPROTO_UDP 17
#define SOL_SOCKET  0xffff
#define SO_REUSEADDR 0x0004
#define SO_KEEPALIVE 0x0008
#define SO_BROADCAST 0x0020
#define SO_LINGER    0x0080
#define SO_SNDBUF    0x1001
#define SO_RCVBUF    0x1002
#define SO_SNDTIMEO  0x1005
#define SO_RCVTIMEO  0x1006
#define SO_ERROR     0x1007
#define SO_TYPE      0x1008
#define TCP_NODELAY  0x0001
#define FIONBIO      0x8004667eu
#define INADDR_ANY      0x00000000u
#define INADDR_LOOPBACK 0x7f000001u
#define SD_RECEIVE 0
#define SD_SEND    1
#define SD_BOTH    2
#define MSG_PEEK     0x2
#define MSG_DONTWAIT 0x0

#define POLLRDNORM 0x0100
#define POLLRDBAND 0x0200
#define POLLIN     (POLLRDNORM | POLLRDBAND)
#define POLLPRI    0x0400
#define POLLWRNORM 0x0010
#define POLLOUT    POLLWRNORM
#define POLLWRBAND 0x0020
#define POLLERR    0x0001
#define POLLHUP    0x0002
#define POLLNVAL   0x0004

#define WSAEINTR           10004
#define WSAEBADF           10009
#define WSAEACCES          10013
#define WSAEFAULT          10014
#define WSAEINVAL          10022
#define WSAEMFILE          10024
#define WSAEWOULDBLOCK     10035
#define WSAEINPROGRESS     10036
#define WSAEALREADY        10037
#define WSAENOTSOCK        10038
#define WSAEDESTADDRREQ    10039
#define WSAEMSGSIZE        10040
#define WSAEPROTOTYPE      10041
#define WSAENOPROTOOPT     10042
#define WSAEPROTONOSUPPORT 10043
#define WSAESOCKTNOSUPPORT 10044
#define WSAEOPNOTSUPP      10045
#define WSAEPFNOSUPPORT    10046
#define WSAEAFNOSUPPORT    10047
#define WSAEADDRINUSE      10048
#define WSAEADDRNOTAVAIL   10049
#define WSAENETDOWN        10050
#define WSAENETUNREACH     10051
#define WSAENETRESET       10052
#define WSAECONNABORTED    10053
#define WSAECONNRESET      10054
#define WSAENOBUFS         10055
#define WSAEISCONN         10056
#define WSAENOTCONN        10057
#define WSAESHUTDOWN       10058
#define WSAETIMEDOUT       10060
#define WSAECONNREFUSED    10061
#define WSAEHOSTDOWN       10064
#define WSAEHOSTUNREACH    10065

struct in_addr { uint32_t s_addr; };
struct sockaddr { uint16_t sa_family; char sa_data[14]; };
struct sockaddr_in {
    int16_t sin_family;
    uint16_t sin_port;
    struct in_addr sin_addr;
    char sin_zero[8];
};
struct sockaddr_storage {
    int16_t ss_family;
    char __ss_pad1[6];
    int64_t __ss_align;
    char __ss_pad2[112];
};

typedef struct WSAData {
    uint16_t wVersion;
    uint16_t wHighVersion;
    uint16_t iMaxSockets;
    uint16_t iMaxUdpDg;
    char *lpVendorInfo;
    char szDescription[257];
    char szSystemStatus[129];
    char _pad[6];
} WSADATA;

typedef struct pollfd {
    SOCKET fd;
    int16_t events;
    int16_t revents;
    int32_t _pad;
} WSAPOLLFD;

#ifndef MAKEWORD
#define MAKEWORD(a, b) ((uint16_t)(((uint8_t)((uintptr_t)(a) & 0xff)) | ((uint16_t)((uint8_t)((uintptr_t)(b) & 0xff))) << 8))
#endif

int ftlc_WSAStartup(uint16_t wVersionRequested, WSADATA *lpWSAData);
int ftlc_WSAGetLastError(void);
void ftlc_WSASetLastError(int iError);
SOCKET ftlc_WSASocketW(int af, int type, int protocol, void *lpProtocolInfo, uint32_t g, uint32_t dwFlags);
int ftlc_WSAPoll(WSAPOLLFD *fdArray, uint32_t fds, int timeout);
int ftlc_closesocket(SOCKET s);
int ftlc_ioctlsocket(SOCKET s, long cmd, unsigned long *argp);
int ftlc_bind(SOCKET s, const struct sockaddr *name, int namelen);
int ftlc_listen(SOCKET s, int backlog);
SOCKET ftlc_accept(SOCKET s, struct sockaddr *addr, int *addrlen);
int ftlc_connect(SOCKET s, const struct sockaddr *name, int namelen);
int ftlc_send(SOCKET s, const char *buf, int len, int flags);
int ftlc_recv(SOCKET s, char *buf, int len, int flags);
int ftlc_sendto(SOCKET s, const char *buf, int len, int flags, const struct sockaddr *to, int tolen);
int ftlc_recvfrom(SOCKET s, char *buf, int len, int flags, struct sockaddr *from, int *fromlen);
int getsockname(SOCKET s, struct sockaddr *name, int *namelen);
int ftlc_getpeername(SOCKET s, struct sockaddr *name, int *namelen);
int ftlc_setsockopt(SOCKET s, int level, int optname, const char *optval, int optlen);
int ftlc_getsockopt(SOCKET s, int level, int optname, char *optval, int *optlen);
int ftlc_shutdown(SOCKET s, int how);
uint32_t ftlc_htonl(uint32_t hostlong);
uint16_t ftlc_htons(uint16_t hostshort);
uint32_t ftlc_ntohl(uint32_t netlong);
uint16_t ftlc_ntohs(uint16_t netshort);

#define WSAStartup ftlc_WSAStartup
#define WSAGetLastError ftlc_WSAGetLastError
#define WSASetLastError ftlc_WSASetLastError
#define WSASocketW ftlc_WSASocketW
#define WSAPoll ftlc_WSAPoll
#define closesocket ftlc_closesocket
#define ioctlsocket ftlc_ioctlsocket
#define bind ftlc_bind
#define listen ftlc_listen
#define accept ftlc_accept
#define connect ftlc_connect
#define send ftlc_send
#define recv ftlc_recv
#define sendto ftlc_sendto
#define recvfrom ftlc_recvfrom
#define getpeername ftlc_getpeername
#define setsockopt ftlc_setsockopt
#define getsockopt ftlc_getsockopt
#define shutdown ftlc_shutdown
#define htonl ftlc_htonl
#define htons ftlc_htons
#define ntohl ftlc_ntohl
#define ntohs ftlc_ntohs
#endif


