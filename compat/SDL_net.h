/* SDL_net for the MS-DOS build.
   TCP (DOSBox's serial modem and nullmodem, misc_util.cpp) runs on vmdos's
   own TCP: INT 2Fh AX=564Eh BL=13-21, the connections SSH and WGET use,
   with vmdos's TCP/IP settings (VMTCP.CFG, from STARTNET); IPv4, as SDL_net.
   See dosbox/src/hardware/serialport/sdlnet_dos.cpp.
   UDP isn't there: every call fails. DOSBox's IPX goes out on the PC's IPX
   driver instead (ipxhost.cpp); these only let ipx.cpp and ipxserver.cpp
   compile, and IPXNET CONNECT / STARTSERVER say what to do instead. */
#ifndef DOSBOX_MSDOS_SDL_NET_H
#define DOSBOX_MSDOS_SDL_NET_H

#include "SDL.h"
#include <stdio.h>

#define INADDR_ANY  0x00000000
#define INADDR_NONE 0xFFFFFFFF

/* host and port in network byte order, as SDL_net's */
typedef struct { Uint32 host; Uint16 port; } IPaddress;
typedef struct _UDPsocket* UDPsocket;
typedef struct {
	int channel;
	Uint8* data;
	int len, maxlen, status;
	IPaddress address;
} UDPpacket;

/* sockets: the first member is 'ready', as SDL_net's, for SDLNet_SocketReady */
typedef struct _TCPsocket { int ready; }* TCPsocket;
typedef struct _SDLNet_SocketSet* SDLNet_SocketSet;
typedef struct _SDLNet_GenericSocket { int ready; }* SDLNet_GenericSocket;

int SDLNet_Init(void);
void SDLNet_Quit(void);
const char* SDLNet_GetError(void);
int SDLNet_ResolveHost(IPaddress* address, const char* host, Uint16 port);

TCPsocket SDLNet_TCP_Open(IPaddress* ip);          /* host INADDR_ANY: listen on port */
TCPsocket SDLNet_TCP_Accept(TCPsocket server);
IPaddress* SDLNet_TCP_GetPeerAddress(TCPsocket sock);
int SDLNet_TCP_Send(TCPsocket sock, const void* data, int len);
int SDLNet_TCP_Recv(TCPsocket sock, void* data, int maxlen);
void SDLNet_TCP_Close(TCPsocket sock);

SDLNet_SocketSet SDLNet_AllocSocketSet(int maxsockets);
int SDLNet_AddSocket(SDLNet_SocketSet set, SDLNet_GenericSocket sock);
int SDLNet_DelSocket(SDLNet_SocketSet set, SDLNet_GenericSocket sock);
int SDLNet_CheckSockets(SDLNet_SocketSet set, Uint32 timeout);
void SDLNet_FreeSocketSet(SDLNet_SocketSet set);
#define SDLNet_TCP_AddSocket(set, sock) SDLNet_AddSocket(set, (SDLNet_GenericSocket)(sock))
#define SDLNet_TCP_DelSocket(set, sock) SDLNet_DelSocket(set, (SDLNet_GenericSocket)(sock))
#define SDLNet_SocketReady(sock) ((sock) != NULL && ((SDLNet_GenericSocket)(sock))->ready)

static inline UDPsocket SDLNet_UDP_Open(Uint16) { return 0; }
static inline void SDLNet_UDP_Close(UDPsocket) {}
static inline int SDLNet_UDP_Bind(UDPsocket, int, const IPaddress*) { return -1; }
static inline int SDLNet_UDP_Send(UDPsocket, int, UDPpacket*) { return 0; }
static inline int SDLNet_UDP_Recv(UDPsocket, UDPpacket*) { return 0; }

static inline void SDLNet_Write16(Uint16 v, void* p)
{ Uint8* b = (Uint8*)p; b[0] = (Uint8)(v >> 8); b[1] = (Uint8)v; }
static inline void SDLNet_Write32(Uint32 v, void* p)
{ Uint8* b = (Uint8*)p; b[0] = (Uint8)(v >> 24); b[1] = (Uint8)(v >> 16); b[2] = (Uint8)(v >> 8); b[3] = (Uint8)v; }
static inline Uint16 SDLNet_Read16(const void* p)
{ const Uint8* b = (const Uint8*)p; return (Uint16)((b[0] << 8) | b[1]); }
static inline Uint32 SDLNet_Read32(const void* p)
{ const Uint8* b = (const Uint8*)p; return ((Uint32)b[0] << 24) | ((Uint32)b[1] << 16) | ((Uint32)b[2] << 8) | b[3]; }

#endif
