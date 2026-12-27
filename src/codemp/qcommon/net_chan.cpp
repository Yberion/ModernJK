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

/*

packet header
-------------
4	outgoing sequence.  high bit will be set if this is a fragmented message
[2	qport (only for client to server)]
[2	fragment start byte]
[2	fragment length. if < FRAGMENT_SIZE, this is the last fragment]

if the sequence number is -1, the packet should be handled as an out-of-band
message instead of as part of a netcon.

All fragments will have the same sequence numbers.

The qport field is a workaround for bad address translating routers that
sometimes remap the client's source port on a packet during gameplay.

If the base part of the net address matches and the qport matches, then the
channel matches even if the IP port differs.  The IP port should be updated
to the new value before sending out any replies.

*/

#include "qcommon.h"

constexpr int MAX_PACKETLEN = 1400; // max size of a network packet
constexpr int FRAGMENT_SIZE = MAX_PACKETLEN - 100;

constexpr int FRAGMENT_BIT = 1 << 31;

cvar_t* showpackets;
cvar_t* showdrop;
cvar_t* qport;
// a latency for the measures on one machine: the milliseconds each packet takes, each way (a loopback packet) or to come
// (a datagram), and up to how many more at random (the order kept), and the percentage of them lost
static cvar_t* net_delaysim;
static cvar_t* net_jittersim;
static cvar_t* net_losssim;

static const EnumArray<const char*, netsrc_t, 2> netsrcString = {"client", "server"};

/*
===============
Netchan_Init

===============
*/
// the latency simulator's streams, of their own so that the engine's draws stay as they are: a loopback packet's loss
// and jitter, a received datagram's (NET_SeedSimulator)
static qrand_t s_loopLoss, s_loopJitter, s_datagramLoss, s_datagramJitter;

static void NET_SeedSimulatorFrom(int seed)
{
    Q_RandSeedStream(&s_loopLoss, seed, randStream_t::RAND_NET_LOOP_LOSS);
    Q_RandSeedStream(&s_loopJitter, seed, randStream_t::RAND_NET_LOOP_JITTER);
    Q_RandSeedStream(&s_datagramLoss, seed, randStream_t::RAND_NET_DATAGRAM_LOSS);
    Q_RandSeedStream(&s_datagramJitter, seed, randStream_t::RAND_NET_DATAGRAM_JITTER);
}

void NET_SeedSimulator(void)
{
    if (com_debugSeed->integer != 0) {
        NET_SeedSimulatorFrom(com_debugSeed->integer);
    }
}

void Netchan_Init(int port)
{
    port &= 0xffff;
    showpackets = Cvar_Get("showpackets", "0", cvarFlags_t::CVAR_TEMP);
    showdrop = Cvar_Get("showdrop", "0", cvarFlags_t::CVAR_TEMP);
    qport = Cvar_Get("net_qport", Q_Format("{}", port).c_str(), cvarFlags_t::CVAR_INIT);
    net_delaysim = Cvar_Get("net_delaysim", "0", cvarFlags_t::CVAR_TEMP);
    net_jittersim = Cvar_Get("net_jittersim", "0", cvarFlags_t::CVAR_TEMP);
    net_losssim = Cvar_Get("net_losssim", "0", cvarFlags_t::CVAR_TEMP);
    NET_SeedSimulatorFrom(Com_Milliseconds());
}

/*
==============
Netchan_Setup

called to open a channel to a remote system
==============
*/
void Netchan_Setup(netsrc_t sock, netchan_t* chan, const netadr_t* adr, int qport)
{
    Com_Memset(chan, 0, sizeof(*chan));

    chan->sock = sock;
    chan->remoteAddress = *adr;
    chan->qport = qport;
    chan->incomingSequence = 0;
    chan->outgoingSequence = 1;
}

/*
=================
Netchan_TransmitNextFragment

Send one fragment of the current message
=================
*/
void Netchan_TransmitNextFragment(netchan_t* chan)
{
    msg_t send;
    byte send_buf[MAX_PACKETLEN];
    int fragmentLength;

    // write the packet header
    MSG_InitOOB(&send, send_buf, sizeof(send_buf)); // <-- only do the oob here

    MSG_WriteLong(&send, chan->outgoingSequence | FRAGMENT_BIT);

    // send the qport if we are a client
    if (chan->sock == netsrc_t::NS_CLIENT) {
        MSG_WriteShort(&send, qport->integer);
    }

    // copy the reliable message to the packet first
    fragmentLength = FRAGMENT_SIZE;
    if (chan->unsentFragmentStart + fragmentLength > chan->unsentLength) {
        fragmentLength = chan->unsentLength - chan->unsentFragmentStart;
    }

    MSG_WriteShort(&send, chan->unsentFragmentStart);
    MSG_WriteShort(&send, fragmentLength);
    MSG_WriteData(&send, chan->unsentBuffer + chan->unsentFragmentStart, fragmentLength);

    // send the datagram
    NET_SendPacket(chan->sock, send.cursize, send.data, &chan->remoteAddress);

    if (showpackets->integer) {
        Q_Println("{} send {:4} : s={} fragment={},{}", netsrcString[chan->sock], send.cursize, chan->outgoingSequence - 1, chan->unsentFragmentStart,
                  fragmentLength);
    }

    chan->unsentFragmentStart += fragmentLength;

    // this exit condition is a little tricky, because a packet
    // that is exactly the fragment length still needs to send
    // a second packet of zero length so that the other side
    // can tell there aren't more to follow
    if (chan->unsentFragmentStart == chan->unsentLength && fragmentLength != FRAGMENT_SIZE) {
        chan->outgoingSequence++;
        chan->unsentFragments = false;
    }
}

/*
===============
Netchan_Transmit

Sends a message to a connection, fragmenting if necessary
A 0 length will still generate a packet.
================
*/
void Netchan_Transmit(netchan_t* chan, int length, const byte* data)
{
    msg_t send;
    byte send_buf[MAX_PACKETLEN];

    if (length > MAX_MSGLEN) {
        Q_Error(errorParm_t::ERR_DROP, "Netchan_Transmit: length = {}", length);
    }
    chan->unsentFragmentStart = 0;

    if (chan->unsentFragments) {
        Q_Println("[ISM] Stomping Unsent Fragments {}", netsrcString[chan->sock]);
    }
    // fragment large reliable messages
    if (length >= FRAGMENT_SIZE) {
        chan->unsentFragments = true;
        chan->unsentLength = length;
        Com_Memcpy(chan->unsentBuffer, data, length);

        // only send the first fragment now
        Netchan_TransmitNextFragment(chan);

        return;
    }

    // write the packet header
    MSG_InitOOB(&send, send_buf, sizeof(send_buf));

    MSG_WriteLong(&send, chan->outgoingSequence);
    chan->outgoingSequence++;

    // send the qport if we are a client
    if (chan->sock == netsrc_t::NS_CLIENT) {
        MSG_WriteShort(&send, qport->integer);
    }

    MSG_WriteData(&send, data, length);

    // send the datagram
    NET_SendPacket(chan->sock, send.cursize, send.data, &chan->remoteAddress);

    if (showpackets->integer) {
        Q_Println("{} send {:4} : s={} ack={}", netsrcString[chan->sock], send.cursize, chan->outgoingSequence - 1, chan->incomingSequence);
    }
}

/*
=================
Netchan_Process

Returns false if the message should not be processed due to being
out of order or a fragment.

Msg must be large enough to hold MAX_MSGLEN, because if this is the
final fragment of a multi-part message, the entire thing will be
copied out.
=================
*/
bool Netchan_Process(netchan_t* chan, msg_t* msg)
{
    int sequence;
    // int			qport;
    int fragmentStart, fragmentLength;
    bool fragmented;

    // get sequence numbers
    MSG_BeginReadingOOB(msg);
    sequence = MSG_ReadLong(msg);

    // check for fragment information
    if (sequence & FRAGMENT_BIT) {
        sequence &= ~FRAGMENT_BIT;
        fragmented = true;
    }
    else {
        fragmented = false;
    }

    // read the qport if we are a server
    if (chan->sock == netsrc_t::NS_SERVER) {
        /*qport = */ MSG_ReadShort(msg);
    }

    // read the fragment information
    if (fragmented) {
        fragmentStart = (unsigned short)MSG_ReadShort(msg);
        fragmentLength = (unsigned short)MSG_ReadShort(msg);
    }
    else {
        fragmentStart = 0; // stop warning message
        fragmentLength = 0;
    }

    if (showpackets->integer) {
        if (fragmented) {
            Q_Println("{} recv {:4} : s={} fragment={},{}", netsrcString[chan->sock], msg->cursize, sequence, fragmentStart, fragmentLength);
        }
        else {
            Q_Println("{} recv {:4} : s={}", netsrcString[chan->sock], msg->cursize, sequence);
        }
    }

    //
    // discard out of order or duplicated packets
    //
    if (sequence <= chan->incomingSequence) {
        if (showdrop->integer || showpackets->integer) {
            Q_Println("{}:Out of order packet {} at {}", NET_AdrToString(&chan->remoteAddress), sequence, chan->incomingSequence);
        }
        return false;
    }

    //
    // dropped packets don't keep the message from being used
    //
    chan->dropped = sequence - (chan->incomingSequence + 1);
    if (chan->dropped > 0) {
        if (showdrop->integer || showpackets->integer) {
            Q_Println("{}:Dropped {} packets at {}", NET_AdrToString(&chan->remoteAddress), chan->dropped, sequence);
        }
    }

    //
    // if this is the final framgent of a reliable message,
    // bump incoming_reliable_sequence
    //
    if (fragmented) {
        // make sure we
        if (sequence != chan->fragmentSequence) {
            chan->fragmentSequence = sequence;
            chan->fragmentLength = 0;
        }

        // if we missed a fragment, dump the message
        if (fragmentStart != chan->fragmentLength) {
            if (showdrop->integer || showpackets->integer) {
                Q_Println("{}:Dropped a message fragment", NET_AdrToString(&chan->remoteAddress));
            }
            // we can still keep the part that we have so far,
            // so we don't need to clear chan->fragmentLength

            // rww - not clearing this will allow us to piece together fragments belonging to other packets
            // that happen to have the same sequence (or so it seems). I am just going to clear it and force
            // the packet to be dropped.

            // hell yeah we have to dump the whole thing -gil
            // but I am scared - mw
            /*
            chan->fragmentLength = 0;
            chan->incomingSequence = sequence;
            chan->fragmentSequence = 0;
            */
            return false;
        }

        // copy the fragment to the fragment buffer
        if (fragmentLength < 0 || msg->readcount + fragmentLength > msg->cursize || chan->fragmentLength + fragmentLength > (int)sizeof(chan->fragmentBuffer)) {
            if (showdrop->integer || showpackets->integer) {
                Q_Println("{}:illegal fragment length", NET_AdrToString(&chan->remoteAddress));
            }
            return false;
        }

        Com_Memcpy(chan->fragmentBuffer + chan->fragmentLength, msg->data + msg->readcount, fragmentLength);

        chan->fragmentLength += fragmentLength;

        // if this wasn't the last fragment, don't process anything
        if (fragmentLength == FRAGMENT_SIZE) {
            return false;
        }

        if (chan->fragmentLength + 4 > msg->maxsize) {
            Q_Println("{}:fragmentLength {} > msg->maxsize", NET_AdrToString(&chan->remoteAddress), chan->fragmentLength + 4);
            return false;
        }

        // copy the full message over the partial fragment

        // make sure the sequence number is still there
        *(int*)msg->data = LittleLong(sequence);

        Com_Memcpy(msg->data + 4, chan->fragmentBuffer, chan->fragmentLength);
        msg->cursize = chan->fragmentLength + 4;
        chan->fragmentLength = 0;
        msg->readcount = 4; // past the sequence number
        msg->bit = 32;      // past the sequence number

        // but I am a wuss -mw
        // chan->incomingSequence = sequence;   // lets not accept any more with this sequence number -gil
        return true;
    }

    //
    // the message can now be read from the current message pointer
    //
    chan->incomingSequence = sequence;

    return true;
}

//==============================================================================

/*
===================
NET_CompareBaseAdrMask

Compare without port, and up to the bit number given in netmask.
===================
*/
bool NET_CompareBaseAdrMask(const netadr_t* a, const netadr_t* b, unsigned int netmask)
{
    byte cmpmask, *addra, *addrb;
    int curbyte;

    if (a->type != b->type)
        return false;

    if (a->type == netadrtype_t::NA_LOOPBACK)
        return true;

    if (a->type == netadrtype_t::NA_IP) {
        addra = (byte*)&a->ip;
        addrb = (byte*)&b->ip;

        if (netmask > 32)
            netmask = 32;
    }
    else {
        Q_PrintlnError("{}: bad address type", __func__);
        return false;
    }

    curbyte = netmask >> 3;

    if (curbyte && memcmp(addra, addrb, curbyte))
        return false;

    netmask &= 0x07;
    if (netmask) {
        cmpmask = (1 << netmask) - 1;
        cmpmask <<= 8 - netmask;

        if ((addra[curbyte] & cmpmask) == (addrb[curbyte] & cmpmask))
            return true;
    }
    else
        return true;

    return false;
}

/*
===================
NET_CompareBaseAdr

Compares without the port
===================
*/
bool NET_CompareBaseAdr(const netadr_t* a, const netadr_t* b)
{
    return NET_CompareBaseAdrMask(a, b, ~0U);
}

const char* NET_AdrToString(const netadr_t* a)
{
    static char s[NET_ADDRSTRMAXLEN];

    if (a->type == netadrtype_t::NA_LOOPBACK) {
        Q_FormatTo(s, "loopback");
    }
    else if (a->type == netadrtype_t::NA_BOT) {
        Q_FormatTo(s, "bot");
    }
    else if (a->type == netadrtype_t::NA_IP) {
        Q_FormatTo(s, "{}.{}.{}.{}:{}", a->ip[0], a->ip[1], a->ip[2], a->ip[3], static_cast<unsigned short>(BigShort(a->port)));
    }
    else if (a->type == netadrtype_t::NA_BAD) {
        Q_FormatTo(s, "BAD");
    }

    return s;
}

bool NET_CompareAdr(const netadr_t* a, const netadr_t* b)
{
    if (!NET_CompareBaseAdr(a, b))
        return false;

    if (a->type == netadrtype_t::NA_IP) {
        if (a->port == b->port)
            return true;
    }
    else
        return true;

    return false;
}

bool NET_IsLocalAddress(const netadr_t* adr)
{
    return adr->type == netadrtype_t::NA_LOOPBACK ? true : false;
}

/*
=============================================================================

LOOPBACK BUFFERS FOR LOCAL PLAYER

=============================================================================
*/

// there needs to be enough loopback messages to hold a complete
// gamestate of maximum size, and the packets in flight of net_delaysim (a snapshot and a command per tick each way)
constexpr int MAX_LOOPBACK = 64;
constexpr int LOOPBACK_UNDELAYED = 16; // the packets kept while none is delayed: a gamestate of maximum size

typedef struct loopmsg_s {
    byte data[MAX_PACKETLEN];
    int datalen;
    int64_t arrival; // when it may be taken, on Sys_Nanoseconds' clock (net_delaysim)
} loopmsg_t;

typedef struct loopback_s {
    loopmsg_t msgs[MAX_LOOPBACK];
    int get, send;
} loopback_t;

EnumArray<loopback_t, netsrc_t, 2> loopbacks;

static bool NET_LoopDelayed(void)
{
    return net_delaysim && (net_delaysim->integer > 0 || net_jittersim->integer > 0);
}

bool NET_SimulatorOn(void)
{
    return NET_LoopDelayed() || (net_losssim && net_losssim->integer > 0);
}

// The latency simulator on a datagram received at `time` (Sys_Nanoseconds' clock), after one that arrives at
// `previous`: false when it is lost; else its arrival, never before the one before it. A loopback packet is delayed when
// it is sent (NET_SendLoopPacket); a datagram when it is received, so that a dedicated server and a client on one machine
// each delay what they receive.
bool NET_SimulatedArrival(int64_t time, int64_t previous, int64_t* arrival)
{
    if (net_losssim->integer > 0 && Q_RandInt(&s_datagramLoss, 1, 100) <= net_losssim->integer) {
        return false;
    }
    int msec = Q_max(net_delaysim->integer, 0);
    if (net_jittersim->integer > 0) {
        msec += Q_RandInt(&s_datagramJitter, 0, net_jittersim->integer);
    }
    *arrival = Q_max(time + msec * 1'000'000LL, previous);
    return true;
}

bool NET_GetLoopPacket(netsrc_t sock, netadr_t* net_from, msg_t* net_message, int64_t* time)
{
    int i;
    loopback_t* loop;

    loop = &loopbacks[sock];

    // the packets a reader has not taken: as many as the simulator holds in flight while it delays them, else the
    // newest LOOPBACK_UNDELAYED, as without the simulator
    const int kept = NET_LoopDelayed() ? MAX_LOOPBACK : LOOPBACK_UNDELAYED;
    if (loop->send - loop->get > kept)
        loop->get = loop->send - kept;

    if (loop->get >= loop->send)
        return false;

    i = loop->get & (MAX_LOOPBACK - 1);
    const int64_t now = Sys_Nanoseconds();
    if (loop->msgs[i].arrival > now) {
        return false; // still on its way
    }
    loop->get++;

    Com_Memcpy(net_message->data, loop->msgs[i].data, loop->msgs[i].datalen);
    net_message->cursize = loop->msgs[i].datalen;
    Com_Memset(net_from, 0, sizeof(*net_from));
    net_from->type = netadrtype_t::NA_LOOPBACK;
    // a delayed packet came when its delay ended, as the receive thread dates a datagram; else when it is taken
    *time = NET_LoopDelayed() ? loop->msgs[i].arrival : now;
    return true;
}

void NET_SendLoopPacket(netsrc_t sock, int length, const void* data)
{
    int i;
    loopback_t* loop;

    loop = &loopbacks[sock == netsrc_t::NS_CLIENT ? netsrc_t::NS_SERVER : netsrc_t::NS_CLIENT];

    if (net_losssim && net_losssim->integer > 0) { // lost on the way
        if (Q_RandInt(&s_loopLoss, 1, 100) <= net_losssim->integer) {
            return;
        }
    }

    int64_t arrival = 0;
    if (NET_LoopDelayed()) {
        int msec = Q_max(net_delaysim->integer, 0);
        if (net_jittersim->integer > 0) {
            msec += Q_RandInt(&s_loopJitter, 0, net_jittersim->integer);
        }
        arrival = Sys_Nanoseconds() + msec * 1'000'000LL;
        if (loop->send > loop->get) { // never before the packet sent before it
            arrival = Q_max(arrival, loop->msgs[(loop->send - 1) & (MAX_LOOPBACK - 1)].arrival);
        }
    }

    i = loop->send & (MAX_LOOPBACK - 1);
    loop->send++;

    Com_Memcpy(loop->msgs[i].data, data, length);
    loop->msgs[i].datalen = length;
    loop->msgs[i].arrival = arrival;
}

//=============================================================================

void NET_SendPacket(netsrc_t sock, int length, const void* data, const netadr_t* to)
{

    // sequenced packets are shown in netchan, so just show oob
    if (showpackets->integer && *(int*)data == -1) {
        Q_Println("send packet {:4}", length);
    }

    if (to->type == netadrtype_t::NA_LOOPBACK) {
        NET_SendLoopPacket(sock, length, data);
        return;
    }
    if (to->type == netadrtype_t::NA_BOT) {
        return;
    }
    if (to->type == netadrtype_t::NA_BAD) {
        return;
    }

    Sys_SendPacket(length, data, to);
}

/*
===============
NET_OutOfBandPrint

Sends a text message in an out-of-band datagram
================
*/
void NET_VOutOfBandPrint(netsrc_t sock, const netadr_t* adr, fmt::string_view format, fmt::format_args args)
{
    char string[MAX_MSGLEN];

    // set the header
    string[0] = -1;
    string[1] = -1;
    string[2] = -1;
    string[3] = -1;

    Q_VFormatToCut(std::span(string + 4, sizeof(string) - 4), format, args);

    // send the datagram
    NET_SendPacket(sock, strlen(string), string, adr);
}

/*
===============
NET_OutOfBandPrint

Sends a data message in an out-of-band datagram (only used for "connect")
================
*/
void QDECL NET_OutOfBandData(netsrc_t sock, const netadr_t* adr, byte* format, int len)
{
    byte string[MAX_MSGLEN * 2];
    int i;
    msg_t mbuf;

    // set the header
    string[0] = 0xff;
    string[1] = 0xff;
    string[2] = 0xff;
    string[3] = 0xff;

    for (i = 0; i < len; i++) {
        string[i + 4] = format[i];
    }

    mbuf.data = string;
    mbuf.cursize = len + 4;
    Huff_Compress(&mbuf, 12);
    // send the datagram
    NET_SendPacket(sock, mbuf.cursize, mbuf.data, adr);
}

/*
=============
NET_StringToAdr

Traps "localhost" for loopback, passes everything else to system
=============
*/
bool NET_StringToAdr(const char* s, netadr_t* a)
{
    char base[MAX_STRING_CHARS];
    char* port = nullptr;

    if (!strcmp(s, "localhost")) {
        Com_Memset(a, 0, sizeof(*a));
        a->type = netadrtype_t::NA_LOOPBACK;
        return true;
    }

    // look for a port number
    Q_strncpyz(base, s, sizeof(base));
    port = strchr(base, ':');
    if (port) {
        *port = '\0';
        port++;
    }

    if (!Sys_StringToAdr(base, a)) {
        a->type = netadrtype_t::NA_BAD;
        return false;
    }

    // inet_addr returns this if out of range
    if (a->ip[0] == 255 && a->ip[1] == 255 && a->ip[2] == 255 && a->ip[3] == 255) {
        a->type = netadrtype_t::NA_BAD;
        return false;
    }

    if (port) {
        a->port = BigShort((short)atoi(port));
    }
    else {
        a->port = BigShort(PORT_SERVER);
    }

    return true;
}
