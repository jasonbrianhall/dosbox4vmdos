/* DOSBox's IPX on the PC's own IPX driver (MS-DOS build): what a game in
   DOSBox sends goes out through the IPX driver DOSBox was started on
   (VMIPX under vmdos, or any Novell-style IPX driver), and what that driver
   receives on the game's sockets comes back in. With vmdos's IPXNET bridge
   (VMIPXBOX CONNECT / SERVER), that reaches DOSBox IPXNET players over UDP. */
#ifndef DOSBOX_IPXHOST_H
#define DOSBOX_IPXHOST_H

#include "dosbox.h"

bool  IPXHOST_Init(void);                   // an IPX driver is there (and set up for)
void  IPXHOST_Shutdown(void);               // every socket closed, DOS memory freed
bool  IPXHOST_Active(void);
bool  IPXHOST_GetAddress(Bit8u addr[10]);   // network (4), node (6)
Bit8u IPXHOST_Open(Bit16u sock);            // socket in host order: 0 ok, else the driver's error
void  IPXHOST_Close(Bit16u sock);
bool  IPXHOST_Send(const Bit8u* pkt, Bit16u len, const Bit8u imm[6]);
void  IPXHOST_Poll(void (*deliver)(Bit8u* pkt, Bit16s len));   // received packets, in order
int   IPXHOST_OpenCount(void);

#endif
