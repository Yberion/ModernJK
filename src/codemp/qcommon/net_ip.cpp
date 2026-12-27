/*
===========================================================================
Copyright (C) 1999 - 2005, Id Software, Inc.
Copyright (C) 2000 - 2013, Raven Software, Inc.
Copyright (C) 2001 - 2013, Activision, Inc.
Copyright (C) 2005 - 2015, ioquake3 contributors
Copyright (C) 2013 - 2015, OpenJK contributors
Copyright (C) 2026, ModernJK contributors

This file is part of the OpenJK source code.

OpenJK is free software; you can redistribute it and/or modify it
under the terms of the GNU General Public License version 2 as
published by the Free Software Foundation.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with this program; if not, see <http://www.gnu.org/licenses/>.
===========================================================================
*/

#include "qcommon.h"

#include <chrono>
#include <deque>
#include <mutex>
#include <stop_token>
#include <thread>
#include <vector>

#ifdef _WIN32
#include <winsock.h>

typedef int socklen_t;

#undef EAGAIN
#undef EADDRNOTAVAIL
#undef EAFNOSUPPORT
#undef ECONNRESET

#define EAGAIN WSAEWOULDBLOCK
#define EADDRNOTAVAIL WSAEADDRNOTAVAIL
#define EAFNOSUPPORT WSAEAFNOSUPPORT
#define ECONNRESET WSAECONNRESET

#define socketError WSAGetLastError()

static WSADATA winsockdata;
#else

#if MAC_OS_X_VERSION_MIN_REQUIRED == 1020
// needed for socklen_t on OSX 10.2
#define _BSD_SOCKLEN_T_
#endif

#include <arpa/inet.h>
#include <errno.h>
#include <netdb.h>
#include <netinet/in.h>
#include <sys/ioctl.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <sys/time.h>
#include <unistd.h>

#ifdef MACOS_X
#include <sys/sockio.h>
#include <net/if.h>
#include <net/if_types.h>
#include <net/if_dl.h> // for 'struct sockaddr_dl'
#endif

typedef int SOCKET;
#define INVALID_SOCKET -1
#define SOCKET_ERROR -1
#define closesocket close
#define ioctlsocket ioctl
#define socketError errno

#endif

static bool usingSocks = false;
static bool networkingEnabled = false;

static cvar_t* net_enabled;
static cvar_t* net_forcenonlocal;

static cvar_t* net_socksEnabled;
static cvar_t* net_socksServer;
static cvar_t* net_socksPort;
static cvar_t* net_socksUsername;
static cvar_t* net_socksPassword;

static cvar_t* net_ip;
static cvar_t* net_port;

static cvar_t* net_dropsim;

static struct sockaddr_in socksRelayAddr;

static SOCKET ip_socket = INVALID_SOCKET;
static SOCKET socks_socket = INVALID_SOCKET;

constexpr int MAX_IPS = 16;
static int numIP;
static byte localIP[MAX_IPS][4];

//=============================================================================

/*
====================
NET_ErrorName

A socket's error by name
====================
*/
static const char* NET_ErrorName(int error)
{
#ifdef _WIN32
    switch (error) {
    case WSAEINTR:
        return "WSAEINTR";
    case WSAEBADF:
        return "WSAEBADF";
    case WSAEACCES:
        return "WSAEACCES";
    case WSAEDISCON:
        return "WSAEDISCON";
    case WSAEFAULT:
        return "WSAEFAULT";
    case WSAEINVAL:
        return "WSAEINVAL";
    case WSAEMFILE:
        return "WSAEMFILE";
    case WSAEWOULDBLOCK:
        return "WSAEWOULDBLOCK";
    case WSAEINPROGRESS:
        return "WSAEINPROGRESS";
    case WSAEALREADY:
        return "WSAEALREADY";
    case WSAENOTSOCK:
        return "WSAENOTSOCK";
    case WSAEDESTADDRREQ:
        return "WSAEDESTADDRREQ";
    case WSAEMSGSIZE:
        return "WSAEMSGSIZE";
    case WSAEPROTOTYPE:
        return "WSAEPROTOTYPE";
    case WSAENOPROTOOPT:
        return "WSAENOPROTOOPT";
    case WSAEPROTONOSUPPORT:
        return "WSAEPROTONOSUPPORT";
    case WSAESOCKTNOSUPPORT:
        return "WSAESOCKTNOSUPPORT";
    case WSAEOPNOTSUPP:
        return "WSAEOPNOTSUPP";
    case WSAEPFNOSUPPORT:
        return "WSAEPFNOSUPPORT";
    case WSAEAFNOSUPPORT:
        return "WSAEAFNOSUPPORT";
    case WSAEADDRINUSE:
        return "WSAEADDRINUSE";
    case WSAEADDRNOTAVAIL:
        return "WSAEADDRNOTAVAIL";
    case WSAENETDOWN:
        return "WSAENETDOWN";
    case WSAENETUNREACH:
        return "WSAENETUNREACH";
    case WSAENETRESET:
        return "WSAENETRESET";
    case WSAECONNABORTED:
        return "WSWSAECONNABORTEDAEINTR";
    case WSAECONNRESET:
        return "WSAECONNRESET";
    case WSAENOBUFS:
        return "WSAENOBUFS";
    case WSAEISCONN:
        return "WSAEISCONN";
    case WSAENOTCONN:
        return "WSAENOTCONN";
    case WSAESHUTDOWN:
        return "WSAESHUTDOWN";
    case WSAETOOMANYREFS:
        return "WSAETOOMANYREFS";
    case WSAETIMEDOUT:
        return "WSAETIMEDOUT";
    case WSAECONNREFUSED:
        return "WSAECONNREFUSED";
    case WSAELOOP:
        return "WSAELOOP";
    case WSAENAMETOOLONG:
        return "WSAENAMETOOLONG";
    case WSAEHOSTDOWN:
        return "WSAEHOSTDOWN";
    case WSASYSNOTREADY:
        return "WSASYSNOTREADY";
    case WSAVERNOTSUPPORTED:
        return "WSAVERNOTSUPPORTED";
    case WSANOTINITIALISED:
        return "WSANOTINITIALISED";
    case WSAHOST_NOT_FOUND:
        return "WSAHOST_NOT_FOUND";
    case WSATRY_AGAIN:
        return "WSATRY_AGAIN";
    case WSANO_RECOVERY:
        return "WSANO_RECOVERY";
    case WSANO_DATA:
        return "WSANO_DATA";
    case WSAEHOSTUNREACH:
        return "WSAEHOSTUNREACH";
    default:
        return "NO ERROR";
    }
#else
    return strerror(error);
#endif
}

/*
====================
NET_ErrorString
====================
*/
const char* NET_ErrorString(void)
{
    return NET_ErrorName(socketError);
}

static void NetadrToSockadr(const netadr_t* a, struct sockaddr_in* s)
{
    memset(s, 0, sizeof(*s));

    if (a->type == netadrtype_t::NA_BROADCAST) {
        s->sin_family = AF_INET;
        s->sin_port = a->port;
        s->sin_addr.s_addr = INADDR_BROADCAST;
    }
    else if (a->type == netadrtype_t::NA_IP) {
        s->sin_family = AF_INET;
        memcpy(&s->sin_addr, a->ip, sizeof(s->sin_addr));
        s->sin_port = a->port;
    }
}

static void SockadrToNetadr(struct sockaddr_in* s, netadr_t* a)
{
    assert(s->sin_family == AF_INET);
    a->type = netadrtype_t::NA_IP;
    memcpy(a->ip, &s->sin_addr, sizeof(a->ip));
    a->port = s->sin_port;
}

/*
=============
Sys_StringToSockaddr
=============
*/
static bool Sys_StringToSockaddr(const char* s, struct sockaddr_in* sadr)
{
    struct hostent* h;

    memset(sadr, 0, sizeof(*sadr));

    sadr->sin_family = AF_INET;
    sadr->sin_port = 0;

    if (s[0] >= '0' && s[0] <= '9') {
        sadr->sin_addr.s_addr = inet_addr(s);
    }
    else {
        if ((h = gethostbyname(s)) == nullptr)
            return false;
        sadr->sin_addr.s_addr = *(uint32_t*)h->h_addr_list[0];
    }

    return true;
}

/*
=============
Sys_StringToAdr
=============
*/
bool Sys_StringToAdr(const char* s, netadr_t* a)
{
    struct sockaddr_in sadr;

    if (!Sys_StringToSockaddr(s, &sadr)) {
        return false;
    }

    SockadrToNetadr(&sadr, a);
    return true;
}

//=============================================================================

/*
==================
The receive thread

The socket is read on a thread of its own, as Valve's GameNetworkingSockets and Unreal Engine's receive thread do: it
waits in select() on the socket, reads each datagram when it comes, dates it on Sys_Nanoseconds' clock when recvfrom
returns, and queues it; the main loop handles the queue after its wait (NET_Receive). A datagram's time is then its
arrival, even when it came during a frame's or a tick's work, and the main loop's wait does not need the socket.
==================
*/
struct receivedPacket_t {
    struct sockaddr_in from;
    int64_t time;           // when recvfrom returned, on Sys_Nanoseconds' clock
    int error;              // the socket's error instead of a datagram; 0 for a datagram
    std::vector<byte> data; // the datagram, its capacity kept from one use to the next
};

constexpr size_t MAX_RECEIVED_PACKETS = 1024; // between two of the main loop's frames; the rest dropped (Unreal Engine's default)

static std::mutex receivedLock;
static std::vector<receivedPacket_t> receivedPackets; // filled by the thread, receivedCount of them used
static size_t receivedCount = 0;
static int receivedDropped = 0;                      // datagrams the full queue dropped since the main loop last took it
static std::vector<receivedPacket_t> handledPackets; // the queue the main loop took, handled outside the lock
static std::deque<receivedPacket_t> delayedPackets;  // the latency simulator's datagrams on their way, by arrival
static int64_t lastArrival = 0;                      // the last one's, which the next one never comes before
static int64_t packetTime = 0;                       // NET_PacketNanoseconds
static std::jthread receiveThread;                   // last: destroyed, so stopped and joined, before the queue

static void NET_QueuePacket(const struct sockaddr_in& from, int64_t time, int error, const byte* data, size_t length)
{
    std::lock_guard lock(receivedLock);

    if (receivedCount == MAX_RECEIVED_PACKETS) {
        receivedDropped++;
        return;
    }
    if (receivedCount == receivedPackets.size()) {
        receivedPackets.emplace_back();
    }

    receivedPacket_t& packet = receivedPackets[receivedCount++];
    packet.from = from;
    packet.time = time;
    packet.error = error;
    packet.data.assign(data, data + length);
}

static void NET_ReceiveThread(const std::stop_token& stop, SOCKET socket)
{
    static byte buf[MAX_MSGLEN + 1]; // one byte more than a message: a datagram that fills it is oversize

    while (!stop.stop_requested()) {
        fd_set fdset;
        FD_ZERO(&fdset);
        FD_SET(socket, &fdset);
        struct timeval timeout = {0, 100000}; // the stop is seen within 0.1 s

        const int ready = select(static_cast<int>(socket + 1), &fdset, nullptr, nullptr, &timeout);
        if (ready == SOCKET_ERROR) {
#ifndef _WIN32
            if (socketError == EINTR) {
                continue;
            }
#endif
            NET_QueuePacket({}, Sys_Nanoseconds(), socketError, nullptr, 0);
            std::this_thread::sleep_for(std::chrono::milliseconds(100)); // not a loop of errors
            continue;
        }
        if (ready == 0) {
            continue;
        }

        // every datagram waiting, until the socket has none
        for (;;) {
            struct sockaddr_in from = {};
            socklen_t fromlen = sizeof(from);
            const int ret = recvfrom(socket, (char*)buf, sizeof(buf), 0, (struct sockaddr*)&from, &fromlen);
            const int64_t time = Sys_Nanoseconds();

            if (ret == SOCKET_ERROR) {
                const int err = socketError;
                if (err == EAGAIN) {
                    break;
                }
                if (err == ECONNRESET) {
                    continue; // Windows: a port unreachable an earlier send got back, not a datagram
                }
                NET_QueuePacket(from, time, err, nullptr, 0);
                break;
            }
            NET_QueuePacket(from, time, 0, buf, static_cast<size_t>(ret));
        }
    }
}

static void NET_StartReceiving(void)
{
    if (ip_socket != INVALID_SOCKET) {
        receiveThread = std::jthread(NET_ReceiveThread, ip_socket);
    }
}

// before the socket is closed
static void NET_StopReceiving(void)
{
    if (receiveThread.joinable()) {
        receiveThread.request_stop();
        receiveThread.join();
    }

    std::lock_guard lock(receivedLock);
    receivedCount = 0;
    receivedDropped = 0;
}

/*
==================
NET_ReadPacket

A received datagram as a message
==================
*/
static bool NET_ReadPacket(const receivedPacket_t& packet, netadr_t* net_from, msg_t* net_message)
{
    struct sockaddr_in from = packet.from;
    const int ret = static_cast<int>(Q_min(packet.data.size(), static_cast<size_t>(net_message->maxsize)));

    if (packet.error) {
        Q_Println("NET_GetPacket: {}", NET_ErrorName(packet.error));
        return false;
    }

    memcpy(net_message->data, packet.data.data(), static_cast<size_t>(ret));
    memset(from.sin_zero, 0, 8);

    if (usingSocks && memcmp(&from, &socksRelayAddr, sizeof(from)) == 0) {
        if (ret < 10 || net_message->data[0] != 0 || net_message->data[1] != 0 || net_message->data[2] != 0 || net_message->data[3] != 1) {
            return false;
        }
        net_from->type = netadrtype_t::NA_IP;
        net_from->ip[0] = net_message->data[4];
        net_from->ip[1] = net_message->data[5];
        net_from->ip[2] = net_message->data[6];
        net_from->ip[3] = net_message->data[7];
        memcpy(&net_from->port, &net_message->data[8], 2);
        net_message->readcount = 10;
    }
    else {
        SockadrToNetadr(&from, net_from);
        net_message->readcount = 0;
    }

    if (ret >= net_message->maxsize) {
        Q_Println("Oversize packet from {}", NET_AdrToString(net_from));
        return false;
    }

    net_message->cursize = ret;
    return true;
}

//=============================================================================

static char socksBuf[4096];

/*
==================
Sys_SendPacket
==================
*/
void Sys_SendPacket(int length, const void* data, const netadr_t* to)
{
    int ret;
    struct sockaddr_in addr;

    if (to->type != netadrtype_t::NA_BROADCAST && to->type != netadrtype_t::NA_IP) {
        Q_Error(errorParm_t::ERR_FATAL, "Sys_SendPacket: bad address type");
        return;
    }

    if (ip_socket == INVALID_SOCKET) {
        return;
    }

    NetadrToSockadr(to, &addr);

    if (usingSocks && to->type == netadrtype_t::NA_IP) {
        socksBuf[0] = 0; // reserved
        socksBuf[1] = 0;
        socksBuf[2] = 0; // fragment (not fragmented)
        socksBuf[3] = 1; // address type: IPV4
        memcpy(&socksBuf[4], &addr.sin_addr, 4);
        memcpy(&socksBuf[8], &addr.sin_port, 2);
        memcpy(&socksBuf[10], data, length);
        ret = sendto(ip_socket, socksBuf, length + 10, 0, (sockaddr*)&socksRelayAddr, sizeof(socksRelayAddr));
    }
    else {
        ret = sendto(ip_socket, (const char*)data, length, 0, (sockaddr*)&addr, sizeof(addr));
    }
    if (ret == SOCKET_ERROR) {
        int err = socketError;

        // wouldblock is silent
        if (err == EAGAIN) {
            return;
        }

        // some PPP links do not allow broadcasts and return an error
        if (err == EADDRNOTAVAIL && to->type == netadrtype_t::NA_BROADCAST) {
            return;
        }

        Q_Println("NET_SendPacket: {}", NET_ErrorString());
    }
}

//=============================================================================

/*
==================
Sys_IsLANAddress

LAN clients will have their rate var ignored
==================
*/
bool Sys_IsLANAddress(const netadr_t* adr)
{
    if (!net_forcenonlocal)
        net_forcenonlocal = Cvar_Get("net_forcenonlocal", "0", cvarFlags_t::CVAR_NONE);

    if (net_forcenonlocal && net_forcenonlocal->integer)
        return false;

    if (adr->type == netadrtype_t::NA_LOOPBACK)
        return true;

    if (adr->type != netadrtype_t::NA_IP)
        return false;

    // RFC1918:
    // 10.0.0.0        -   10.255.255.255  (10/8 prefix)
    // 172.16.0.0      -   172.31.255.255  (172.16/12 prefix)
    // 192.168.0.0     -   192.168.255.255 (192.168/16 prefix)
    if (adr->ip[0] == 10)
        return true;
    if (adr->ip[0] == 172 && (adr->ip[1] & 0xf0) == 16)
        return true;
    if (adr->ip[0] == 192 && adr->ip[1] == 168)
        return true;

    if (adr->ip[0] == 127)
        return true;

    // choose which comparison to use based on the class of the address being tested
    // any local adresses of a different class than the address being tested will fail based on the first byte

    // Class C
    for (int i = 0; i < numIP; i++) {
        if (memcmp(adr->ip, localIP[i], 3) == 0)
            return true;
    }
    return false;
}

/*
==================
Sys_ShowIP
==================
*/
void Sys_ShowIP(void)
{
    for (int i = 0; i < numIP; i++)
        Q_Println("IP: {}.{}.{}.{}", localIP[i][0], localIP[i][1], localIP[i][2], localIP[i][3]);
}

//=============================================================================

/*
====================
NET_IPSocket
====================
*/
static SOCKET NET_IPSocket(const char* net_interface, int port, int* err)
{
    SOCKET newsocket;
    struct sockaddr_in address;
    u_long _true = 1;
    int i = 1;

    *err = 0;

    if (net_interface) {
        Q_Println("Opening IP socket: {}:{}", net_interface, port);
    }
    else {
        Q_Println("Opening IP socket: localhost:{}", port);
    }

    if ((newsocket = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP)) == INVALID_SOCKET) {
        *err = socketError;
        Q_PrintlnWarning("NET_IPSocket: socket: {}", NET_ErrorString());
        return newsocket;
    }

    // make it non-blocking
    if (ioctlsocket(newsocket, FIONBIO, &_true) == SOCKET_ERROR) {
        Q_PrintlnWarning("NET_IPSocket: ioctl FIONBIO: {}", NET_ErrorString());
        *err = socketError;
        closesocket(newsocket);
        return INVALID_SOCKET;
    }

    // make it broadcast capable
    if (setsockopt(newsocket, SOL_SOCKET, SO_BROADCAST, (char*)&i, sizeof(i)) == SOCKET_ERROR) {
        Q_PrintlnWarning("NET_IPSocket: setsockopt SO_BROADCAST: {}", NET_ErrorString());
    }

    if (!net_interface || !net_interface[0] || !Q_stricmp(net_interface, "localhost")) {
        memset(&address, 0, sizeof(address));
        address.sin_family = AF_INET;
        address.sin_addr.s_addr = INADDR_ANY;
    }
    else {
        if (!Sys_StringToSockaddr(net_interface, &address)) {
            closesocket(newsocket);
            return INVALID_SOCKET;
        }
    }

    if (port == PORT_ANY) {
        address.sin_port = 0;
    }
    else {
        address.sin_port = htons((short)port);
    }

    if (bind(newsocket, (const struct sockaddr*)&address, sizeof(address)) == SOCKET_ERROR) {
        Q_PrintlnWarning("NET_IPSocket: bind: {}", NET_ErrorString());
        *err = socketError;
        closesocket(newsocket);
        return INVALID_SOCKET;
    }

    return newsocket;
}

/*
====================
NET_OpenSocks
====================
*/
void NET_OpenSocks(int port)
{
    struct sockaddr_in address;
    struct hostent* h;
    int len;
    bool rfc1929;
    unsigned char buf[64];

    usingSocks = false;

    Q_Println("Opening connection to SOCKS server.");

    if ((socks_socket = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP)) == INVALID_SOCKET) {
        Q_PrintlnWarning("NET_OpenSocks: socket: {}", NET_ErrorString());
        return;
    }

    h = gethostbyname(net_socksServer->string);
    if (h == nullptr) {
        Q_PrintlnWarning("NET_OpenSocks: gethostbyname: {}", NET_ErrorString());
        return;
    }
    if (h->h_addrtype != AF_INET) {
        Q_PrintlnWarning("NET_OpenSocks: gethostbyname: address type was not AF_INET");
        return;
    }
    memset(&address, 0, sizeof(address));
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = *(uint32_t*)h->h_addr_list[0];
    address.sin_port = htons(net_socksPort->integer);

    if (connect(socks_socket, (struct sockaddr*)&address, sizeof(address)) == SOCKET_ERROR) {
        Q_Println("NET_OpenSocks: connect: {}", NET_ErrorString());
        return;
    }

    // send socks authentication handshake
    if (*net_socksUsername->string || *net_socksPassword->string) {
        rfc1929 = true;
    }
    else {
        rfc1929 = false;
    }

    buf[0] = 5; // SOCKS version
    // method count
    if (rfc1929) {
        buf[1] = 2;
        len = 4;
    }
    else {
        buf[1] = 1;
        len = 3;
    }
    buf[2] = 0; // method #1 - method id #00: no authentication
    if (rfc1929) {
        buf[2] = 2; // method #2 - method id #02: username/password
    }
    if (send(socks_socket, (const char*)buf, len, 0) == SOCKET_ERROR) {
        Q_Println("NET_OpenSocks: send: {}", NET_ErrorString());
        return;
    }

    // get the response
    len = recv(socks_socket, (char*)buf, 64, 0);
    if (len == SOCKET_ERROR) {
        Q_Println("NET_OpenSocks: recv: {}", NET_ErrorString());
        return;
    }
    if (len != 2 || buf[0] != 5) {
        Q_PrintlnError("NET_OpenSocks: bad response");
        return;
    }
    switch (buf[1]) {
    case 0: // no authentication
        break;
    case 2: // username/password authentication
        break;
    default:
        Q_Println("NET_OpenSocks: request denied");
        return;
    }

    // do username/password authentication if needed
    if (buf[1] == 2) {
        int ulen;
        int plen;

        // build the request
        ulen = strlen(net_socksUsername->string);
        plen = strlen(net_socksPassword->string);

        buf[0] = 1; // username/password authentication version
        buf[1] = ulen;
        if (ulen) {
            memcpy(&buf[2], net_socksUsername->string, ulen);
        }
        buf[2 + ulen] = plen;
        if (plen) {
            memcpy(&buf[3 + ulen], net_socksPassword->string, plen);
        }

        // send it
        if (send(socks_socket, (const char*)buf, 3 + ulen + plen, 0) == SOCKET_ERROR) {
            Q_Println("NET_OpenSocks: send: {}", NET_ErrorString());
            return;
        }

        // get the response
        len = recv(socks_socket, (char*)buf, 64, 0);
        if (len == SOCKET_ERROR) {
            Q_Println("NET_OpenSocks: recv: {}", NET_ErrorString());
            return;
        }
        if (len != 2 || buf[0] != 1) {
            Q_PrintlnError("NET_OpenSocks: bad response");
            return;
        }
        if (buf[1] != 0) {
            Q_PrintlnError("NET_OpenSocks: authentication failed");
            return;
        }
    }

    // send the UDP associate request
    buf[0] = 5;                         // SOCKS version
    buf[1] = 3;                         // command: UDP associate
    buf[2] = 0;                         // reserved
    buf[3] = 1;                         // address type: IPV4
    const uint32_t innadr = INADDR_ANY; // 0.0.0.0
    memcpy(&buf[4], &innadr, 4);
    uint16_t networkOrderPort = htons(port); // port
    memcpy(&buf[8], &networkOrderPort, 2);
    if (send(socks_socket, (const char*)buf, 10, 0) == SOCKET_ERROR) {
        Q_Println("NET_OpenSocks: send: {}", NET_ErrorString());
        return;
    }

    // get the response
    len = recv(socks_socket, (char*)buf, 64, 0);
    if (len == SOCKET_ERROR) {
        Q_Println("NET_OpenSocks: recv: {}", NET_ErrorString());
        return;
    }
    if (len < 2 || buf[0] != 5) {
        Q_PrintlnError("NET_OpenSocks: bad response");
        return;
    }
    // check completion code
    if (buf[1] != 0) {
        Q_Println("NET_OpenSocks: request denied: {}", buf[1]);
        return;
    }
    if (buf[3] != 1) {
        Q_Println("NET_OpenSocks: relay address is not IPV4: {}", buf[3]);
        return;
    }
    socksRelayAddr.sin_family = AF_INET;
    memcpy(&socksRelayAddr.sin_addr, &buf[4], 4);
    memcpy(&socksRelayAddr.sin_port, &buf[8], 2);
    memset(&socksRelayAddr.sin_zero, 0, 8);

    usingSocks = true;
}

/*
=====================
NET_GetLocalAddress
=====================
*/
#ifdef MACOS_X
// Don't do a forward mapping from the hostname of the machine to the IP.  The reason is that we might have obtained an IP address from DHCP and there might not
// be any name registered for the machine.  On Mac OS X, the machine name defaults to 'localhost' and NetInfo has 127.0.0.1 listed for this name.  Instead, we
// want to get a list of all the IP network interfaces on the machine. This code adapted from OmniNetworking.

#ifdef _SIZEOF_ADDR_IFREQ
// tjw: OSX 10.4 does not have sa_len
#define IFR_NEXT(ifr) ((struct ifreq*)((char*)ifr + _SIZEOF_ADDR_IFREQ(*ifr)))
#else
// tjw: assume that once upon a time some version did have sa_len
#define IFR_NEXT(ifr) ((struct ifreq*)((char*)(ifr) + sizeof(*(ifr)) + Q_max(0, (int)(ifr)->ifr_addr.sa_len - (int)sizeof((ifr)->ifr_addr))))
#endif

void NET_GetLocalAddress(void)
{
    struct ifreq requestBuffer[MAX_IPS], *linkInterface, *inetInterface;
    struct ifconf ifc;
    struct ifreq ifr;
    struct sockaddr_dl* sdl;
    int interfaceSocket;
    int family;

    // Set this early so we can just return if there is an error
    numIP = 0;

    ifc.ifc_len = sizeof(requestBuffer);
    ifc.ifc_buf = (caddr_t)requestBuffer;

    // Since we get at this info via an ioctl, we need a temporary little socket.
    // This will only get AF_INET interfaces, but we probably don't care about
    // anything else.  If we do end up caring later, we should add a
    // ONAddressFamily and at a -interfaces method to it.
    family = AF_INET;
    if ((interfaceSocket = socket(family, SOCK_DGRAM, 0)) < 0) {
        Q_PrintlnError("NET_GetLocalAddress: Unable to create temporary socket, errno = {}", errno);
        return;
    }

    if (ioctl(interfaceSocket, SIOCGIFCONF, &ifc) != 0) {
        Q_PrintlnError("NET_GetLocalAddress: Unable to get list of network interfaces, errno = {}", errno);
        return;
    }

    linkInterface = (struct ifreq*)ifc.ifc_buf;
    while ((char*)linkInterface < &ifc.ifc_buf[ifc.ifc_len]) {
        unsigned int nameLength;

        // The ioctl returns both the entries having the address (AF_INET)
        // and the link layer entries (AF_LINK).  The AF_LINK entry has the
        // link layer address which contains the interface type.  This is the
        // only way I can see to get this information.  We cannot assume that
        // we will get bot an AF_LINK and AF_INET entry since the interface
        // may not be configured.  For example, if you have a 10Mb port on
        // the motherboard and a 100Mb card, you may not configure the
        // motherboard port.

        // For each AF_LINK entry...
        if (linkInterface->ifr_addr.sa_family == AF_LINK) {
            // if there is a matching AF_INET entry
            inetInterface = (struct ifreq*)ifc.ifc_buf;
            while ((char*)inetInterface < &ifc.ifc_buf[ifc.ifc_len]) {
                if (inetInterface->ifr_addr.sa_family == AF_INET &&
                    !strncmp(inetInterface->ifr_name, linkInterface->ifr_name, sizeof(linkInterface->ifr_name))) {

                    for (nameLength = 0; nameLength < IFNAMSIZ; nameLength++)
                        if (!linkInterface->ifr_name[nameLength])
                            break;

                    sdl = (struct sockaddr_dl*)&linkInterface->ifr_addr;
                    // Skip loopback interfaces
                    if (sdl->sdl_type != IFT_LOOP) {
                        // Get the local interface address
                        strncpy(ifr.ifr_name, inetInterface->ifr_name, sizeof(ifr.ifr_name));
                        if (ioctl(interfaceSocket, SIOCGIFADDR, (caddr_t)&ifr) < 0) {
                            Q_PrintlnError("NET_GetLocalAddress: Unable to get local address "
                                           "for interface '{}', errno = {}",
                                           inetInterface->ifr_name, errno);
                        }
                        else {
                            struct sockaddr_in* sin;
                            int ip;

                            sin = (struct sockaddr_in*)&ifr.ifr_addr;

                            ip = ntohl(sin->sin_addr.s_addr);
                            localIP[numIP][0] = (ip >> 24) & 0xff;
                            localIP[numIP][1] = (ip >> 16) & 0xff;
                            localIP[numIP][2] = (ip >> 8) & 0xff;
                            localIP[numIP][3] = (ip >> 0) & 0xff;
                            Q_Println("IP: {}.{}.{}.{} ({})", localIP[numIP][0], localIP[numIP][1], localIP[numIP][2], localIP[numIP][3],
                                      inetInterface->ifr_name);
                            numIP++;
                        }
                    }

                    // We will assume that there is only one AF_INET entry per AF_LINK entry.
                    // What happens when we have an interface that has multiple IP addresses, or
                    // can that even happen?
                    // break;
                }
                inetInterface = IFR_NEXT(inetInterface);
            }
        }
        linkInterface = IFR_NEXT(linkInterface);
    }

    close(interfaceSocket);
}
#else
void NET_GetLocalAddress(void)
{
    char hostname[256];
    struct hostent* hostInfo;
    char* p;
    int ip;
    int n;

    // Set this early so we can just return if there is an error
    numIP = 0;

    if (gethostname(hostname, 256) == SOCKET_ERROR) {
        return;
    }

    hostInfo = gethostbyname(hostname);
    if (!hostInfo) {
        return;
    }

    Q_Println("Hostname: {}", hostInfo->h_name);
    n = 0;
    while ((p = hostInfo->h_aliases[n++]) != nullptr) {
        Q_Println("Alias: {}", p);
    }

    if (hostInfo->h_addrtype != AF_INET) {
        return;
    }

    while ((p = hostInfo->h_addr_list[numIP]) != nullptr && numIP < MAX_IPS) {
        ip = ntohl(*(uint32_t*)p);
        localIP[numIP][0] = p[0];
        localIP[numIP][1] = p[1];
        localIP[numIP][2] = p[2];
        localIP[numIP][3] = p[3];
        Q_Println("IP: {}.{}.{}.{}", (ip >> 24) & 0xff, (ip >> 16) & 0xff, (ip >> 8) & 0xff, ip & 0xff);
        numIP++;
    }
}
#endif

/*
====================
NET_OpenIP
====================
*/
void NET_OpenIP(void)
{
    int port = net_port->integer;
    int err;

    NET_GetLocalAddress();

    // automatically scan for a valid port, so multiple
    // dedicated servers can be started without requiring
    // a different net_port for each one

    if (net_enabled->integer & NET_ENABLEV4) {
        for (int i = 0; i < 10; i++) {
            ip_socket = NET_IPSocket(net_ip->string, port + i, &err);
            if (ip_socket != INVALID_SOCKET) {
                Cvar_SetValue("net_port", port + i);

                if (net_socksEnabled->integer)
                    NET_OpenSocks(port + i);
                break;
            }
            else {
                if (err == EAFNOSUPPORT)
                    break;
            }
        }
        if (ip_socket == INVALID_SOCKET)
            Q_PrintlnWarning("Couldn't bind to a v4 ip address.");
    }
}

//===================================================================

/*
====================
NET_GetCvars
====================
*/
static bool NET_GetCvars(void)
{
    int modified = 0;

    net_enabled = Cvar_Get("net_enabled", "1", cvarFlags_t::CVAR_LATCH | cvarFlags_t::CVAR_ARCHIVE_ND);
    modified = net_enabled->modified;
    net_enabled->modified = false;

    net_forcenonlocal = Cvar_Get("net_forcenonlocal", "0", cvarFlags_t::CVAR_LATCH | cvarFlags_t::CVAR_ARCHIVE_ND);
    modified += net_forcenonlocal->modified;
    net_forcenonlocal->modified = false;

    net_ip = Cvar_Get("net_ip", "localhost", cvarFlags_t::CVAR_LATCH);
    modified += net_ip->modified;
    net_ip->modified = false;

    net_port = Cvar_Get("net_port", XSTRING(PORT_SERVER), cvarFlags_t::CVAR_LATCH);
    modified += net_port->modified;
    net_port->modified = false;

    net_socksEnabled = Cvar_Get("net_socksEnabled", "0", cvarFlags_t::CVAR_LATCH | cvarFlags_t::CVAR_ARCHIVE_ND);
    modified += net_socksEnabled->modified;
    net_socksEnabled->modified = false;

    net_socksServer = Cvar_Get("net_socksServer", "", cvarFlags_t::CVAR_LATCH | cvarFlags_t::CVAR_ARCHIVE_ND);
    modified += net_socksServer->modified;
    net_socksServer->modified = false;

    net_socksPort = Cvar_Get("net_socksPort", "1080", cvarFlags_t::CVAR_LATCH | cvarFlags_t::CVAR_ARCHIVE_ND);
    modified += net_socksPort->modified;
    net_socksPort->modified = false;

    net_socksUsername = Cvar_Get("net_socksUsername", "", cvarFlags_t::CVAR_LATCH | cvarFlags_t::CVAR_ARCHIVE_ND);
    modified += net_socksUsername->modified;
    net_socksUsername->modified = false;

    net_socksPassword = Cvar_Get("net_socksPassword", "", cvarFlags_t::CVAR_LATCH | cvarFlags_t::CVAR_ARCHIVE_ND);
    modified += net_socksPassword->modified;
    net_socksPassword->modified = false;

    net_dropsim = Cvar_Get("net_dropsim", "", cvarFlags_t::CVAR_TEMP);

    return modified ? true : false;
}

/*
====================
NET_Config
====================
*/
void NET_Config(bool enableNetworking)
{
    bool modified;
    bool stop;
    bool start;

    // get any latched changes to cvars
    modified = NET_GetCvars();

    if (!net_enabled->integer)
        enableNetworking = false;

    // if enable state is the same and no cvars were modified, we have nothing to do
    if (enableNetworking == networkingEnabled && !modified)
        return;

    if (enableNetworking == networkingEnabled) {
        if (enableNetworking) {
            stop = true;
            start = true;
        }
        else {
            stop = false;
            start = false;
        }
    }
    else {
        if (enableNetworking) {
            stop = false;
            start = true;
        }
        else {
            stop = true;
            start = false;
        }
        networkingEnabled = enableNetworking;
    }

    if (stop) {
        NET_StopReceiving();

        if (ip_socket != INVALID_SOCKET) {
            closesocket(ip_socket);
            ip_socket = INVALID_SOCKET;
        }

        if (socks_socket != INVALID_SOCKET) {
            closesocket(socks_socket);
            socks_socket = INVALID_SOCKET;
        }
    }

    if (start) {
        if (net_enabled->integer)
            NET_OpenIP();
        NET_StartReceiving();
    }
}

/*
====================
NET_Init
====================
*/
void NET_Init(void)
{
#ifdef _WIN32
    int r = WSAStartup(MAKEWORD(1, 1), &winsockdata);
    if (r) {
        Q_PrintlnWarning("Winsock initialization failed, returned {}", r);
        return;
    }

    Q_Println("Winsock Initialized");
#endif

    NET_Config(true);

    Cmd_AddCommand("net_restart", NET_Restart_f, "Restart the networking sub-system");
}

/*
====================
NET_Shutdown
====================
*/
void NET_Shutdown(void)
{
    if (!networkingEnabled) {
        return;
    }

    NET_Config(false);
#ifdef _WIN32
    WSACleanup();
#endif
}

/*
====================
NET_Receive

Handles the datagrams the receive thread queued since the last call, each with its arrival's time
====================
*/
void NET_Receive(void)
{
    byte bufData[MAX_MSGLEN + 1];
    netadr_t from;
    msg_t netmsg;
    size_t count;
    int dropped;

    {
        std::lock_guard lock(receivedLock);
        std::swap(receivedPackets, handledPackets); // the thread goes on with the buffers handled last time
        count = receivedCount;
        receivedCount = 0;
        dropped = receivedDropped;
        receivedDropped = 0;
    }

    if (dropped) {
        Q_PrintlnWarning("NET_Receive: {} datagrams dropped, more than {} between two frames", dropped, MAX_RECEIVED_PACKETS);
    }

    const auto handle = [&](const receivedPacket_t& packet) {
        MSG_Init(&netmsg, bufData, sizeof(bufData));

        if (!NET_ReadPacket(packet, &from, &netmsg)) {
            return;
        }
        if (net_dropsim->value > 0.0f && net_dropsim->value <= 100.0f) {
            // com_dropsim->value percent of incoming packets get dropped.
            if (Q_flrand(0.0f, 100.0f) < net_dropsim->value)
                return; // drop this packet
        }

        packetTime = packet.time;
        if (com_sv_running->integer)
            Com_RunAndTimeServerPacket(&from, &netmsg);
        else
            CL_PacketEvent(&from, &netmsg);
    };

    // the latency simulator: each datagram kept until its simulated arrival, then handled dated with it
    if (NET_SimulatorOn() || !delayedPackets.empty()) {
        for (size_t i = 0; i < count; i++) {
            int64_t arrival;
            if (NET_SimulatedArrival(handledPackets[i].time, lastArrival, &arrival)) {
                delayedPackets.push_back(handledPackets[i]);
                delayedPackets.back().time = arrival;
                lastArrival = arrival;
            }
        }
        const int64_t now = Sys_Nanoseconds();
        while (!delayedPackets.empty() && delayedPackets.front().time <= now) {
            handle(delayedPackets.front());
            delayedPackets.pop_front();
        }
        return;
    }

    for (size_t i = 0; i < count; i++) {
        handle(handledPackets[i]);
    }
}

/*
====================
NET_PacketNanoseconds
====================
*/
int64_t NET_PacketNanoseconds(void)
{
    return packetTime;
}

int NET_PacketMilliseconds(void)
{
    return static_cast<int>(packetTime / 1'000'000);
}

/*
====================
NET_SetPacketNanoseconds
====================
*/
void NET_SetPacketNanoseconds(int64_t time)
{
    packetTime = time;
}

/*
====================
NET_Restart_f
====================
*/
void NET_Restart_f(void)
{
    NET_Config(true);
}
