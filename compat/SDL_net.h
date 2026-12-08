/* SDL_net for the MS-DOS build: there is no UDP here, so every call fails.
   DOSBox's IPX (ipx.cpp) carries its packets on the PC's own IPX driver
   instead (ipxhost.cpp); this only lets ipx.cpp and ipxserver.cpp compile.
   IPXNET CONNECT and STARTSERVER say what to do instead. */
#ifndef DOSBOX_MSDOS_SDL_NET_H
#define DOSBOX_MSDOS_SDL_NET_H

#include "SDL.h"

typedef struct { Uint32 host; Uint16 port; } IPaddress;
typedef struct _UDPsocket* UDPsocket;
typedef struct _SDLNet_SocketSet* SDLNet_SocketSet;
typedef struct {
	int channel;
	Uint8* data;
	int len, maxlen, status;
	IPaddress address;
} UDPpacket;

static inline int SDLNet_Init(void) { return 0; }
static inline void SDLNet_Quit(void) {}
static inline const char* SDLNet_GetError(void) { return "no UDP on DOS (use VMIPX and VMIPXBOX)"; }
static inline int SDLNet_ResolveHost(IPaddress* a, const char*, Uint16) { if (a) a->host = a->port = 0; return -1; }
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
