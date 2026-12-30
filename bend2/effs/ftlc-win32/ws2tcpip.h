#ifndef FTLC_WS2TCPIP_H
#define FTLC_WS2TCPIP_H
#include <winsock2.h>
struct in6_addr { uint8_t s6_addr[16]; };
struct sockaddr_in6 {
    int16_t sin6_family;
    uint16_t sin6_port;
    uint32_t sin6_flowinfo;
    struct in6_addr sin6_addr;
    uint32_t sin6_scope_id;
};
struct addrinfo {
    int ai_flags;
    int ai_family;
    int ai_socktype;
    int ai_protocol;
    size_t ai_addrlen;
    char *ai_canonname;
    struct sockaddr *ai_addr;
    struct addrinfo *ai_next;
};
#define INET_ADDRSTRLEN 22
#define INET6_ADDRSTRLEN 65
#define AI_PASSIVE 0x1
#define AI_NUMERICHOST 0x4
int ftlc_getaddrinfo(const char *node, const char *service, const struct addrinfo *hints, struct addrinfo **res);
void ftlc_freeaddrinfo(struct addrinfo *res);
const char *ftlc_inet_ntop(int af, const void *src, char *dst, size_t size);
int ftlc_inet_pton(int af, const char *src, void *dst);
#define getaddrinfo ftlc_getaddrinfo
#define freeaddrinfo ftlc_freeaddrinfo
#define inet_ntop ftlc_inet_ntop
#define inet_pton ftlc_inet_pton
#endif
