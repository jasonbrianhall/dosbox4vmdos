DOSBox for MS-DOS (DJGPP), for vmdos
====================================

DOSBox (SVN r4194, 2019) built as a 32-bit DPMI program, on SDL3's DOS port
through an SDL 1.2 shim. For games that time themselves by the CPU (The
Oregon Trail, ...) and run too fast natively under vmdos: DOSBox's cycles=
pins the speed.

Build
-----
    make            -> dosbox.exe
    make dist       -> build/dist/DOSBOX (DOSBOX.EXE, CWSDPMI.EXE, this file)

Needs make, and on x86_64 Linux nothing else: when i586-pc-msdosdjgpp-gcc
isn't on the PATH, tools/get-djgpp.sh downloads the DJGPP cross compiler
(gcc 12.2, build-djgpp v3.4, checked against its SHA-256) into deps/djgpp.
That needs curl, bzip2 and python3.

Tree
----
    dosbox/        DOSBox source (GPL v2), with patches/dosbox-djgpp.patch applied
    sdl12/         SDL 1.2 API on SDL3: video, events, audio, joystick, mutexes,
                   and the on-screen message (cycles, frameskip, paused)
    SDL3/          SDL3 (zlib licence) with its DOS port: VESA/VGA, Sound Blaster,
                   keyboard, INT 33h mouse, gameport. Only the files the DOS
                   build uses. From WarpNES's msdos/ (SDLPoP-DOS).
    sdl3-config/   the two headers SDL's CMake would generate, for DJGPP
    cwsdpmi/       CWSDPMI r7: its stub goes in front of DOSBOX.EXE
    config.h       DOSBox's config.h for DJGPP, by hand
    djgpp.djl      DJGPP's linker script, .gnu.linkonce.b.* moved into .data
                   (else all 30 MB of .bss is stored in the EXE)
    compat/        libgen.h, which DJGPP lacks (empty); SDL_net.h, a stub (no UDP)
    test/          SPEED.COM: loops per second, as a CPU-timed game sees it;
                   MOUSE.COM: the INT 33h mouse position and buttons
    tools/         get-djgpp.sh

The DOSBox patch: DOSBOX.CNF and MAPPER.MAP next to DOSBOX.EXE,
fullscreen=true and usescancodes=false by default, the Sound Blaster at
IRQ 5 as vmdos's (A220 I5 D1), a new DOSBOX.CNF's [autoexec] mounting the
PC's C: as C: and starting there (@echo off, mount c c:\, c:), and cycles / frameskip /
pause changes shown on screen (DOS has no title bar).

Use
---
    C:\DOSBOX> DOSBOX
    Z:\> MOUNT C C:/GAMES
    Z:\> C:
    C:\> CD OREGON
    C:\> OREGON

Set cycles= in DOSBOX.CNF (written next to DOSBOX.EXE on the first run), or
Ctrl+F11 / Ctrl+F12 while it runs; the new speed shows in the top-right
corner. core=dynamic works.

IPX (network games)
-------------------
DOS has no UDP, so DOSBox's own IPXNET can't run here. Instead DOSBox's IPX
goes out through the PC's IPX driver: load VMIPX before DOSBOX, and a game
in DOSBox is on the same IPX network as one run straight on the PC. Under
vmdos, VMIPXBOX (on mTCP's settings from STARTNET) bridges that network to
DOSBox IPXNET players on other computers:

    C:\> STARTNET
    C:\> VMIPX
    C:\> VMIPXBOX CONNECT 192.168.1.20        (or VMIPXBOX SERVER)
    C:\> DOSBOX

Inside, don't run IPXNET CONNECT: the game just finds IPX. IPXNET STATUS
shows the node DOSBox uses. ipx=true is the default here; an older DOSBOX.CNF
may still say ipx=false. Any Novell-style IPX driver works the same way on
a real PC. (dosbox/src/hardware/ipxhost.cpp; compat/SDL_net.h is a stub.)

Serial ports
------------
As on a desktop DOSBox, in DOSBOX.CNF's [serial]:

    serial1=modem listenport:2323      a modem: ATDT host:port dials out,
                                       calls to port 2323 ring (ATA, or
                                       ATS0=1 to answer by itself)
    serial1=nullmodem port:2323        waits for another DOSBox to connect
    serial1=nullmodem server:host port:2323    connects to one
    serial1=directserial realport:COM2         the PC's own COM2 (COM1-COM4,
                                       or a base address: realport:2F8)

A terminal program on the modem is a telnet client: ATDT bbs.example.com:23.
The modem and nullmodem run on vmdos's own TCP (the connections SSH and WGET
use, with STARTNET's settings in VMTCP.CFG), so they need vmdos and STARTNET
first; vmdos's kernel listens for them (INT 2Fh AX=564Eh BL=19-21, vmdos
after v20261207b). directserial drives the UART itself, polled, its
interrupts off while DOSBox has it; under vmdos COM2 and up are DOS's,
COM1 too with serial=dos. (dosbox/src/hardware/serialport/sdlnet_dos.cpp,
libserial.cpp.)

Long file names
---------------
Programs in DOSBox get long file names, as DOSLFN or Windows 9x give them:
INT 21h AX=71xxh (open/create 716Ch, find 714Eh/714Fh/71A1h, MKDIR, RMDIR,
CHDIR, delete, rename, attributes 7143h, current directory 7147h, true name
7160h, volume info 71A0h, 71A6h-71A8h). DJGPP programs use them by
themselves. In DOSBox's own shell DIR shows each long name after its 8.3
alias (LONGNA~1.TXT), and CD, MKDIR, RMDIR, DEL, REN, TYPE and COPY take
long names, in quotes when they have spaces (MKDIR "Bob the Penguin");
COPY into a directory keeps them. The names are the
mounted directory's own: what a program in DOSBox names "Saved Game 1.sav"
is "Saved Game 1.sav" on the PC.

They need long names on the PC as well, so load DOSLFN before DOSBOX (or
run it under Windows 9x); without them programs are told "not supported"
(AX=7100h) and use 8.3 names, as before. Disk and CD images and Z: answer
with their 8.3 names. lfn=false in DOSBOX.CNF's [dos] turns them off.
(dosbox/src/dos/dos_lfn.cpp.)

Disk speed
----------
Files on mounted drives are read and written straight on their DOS handles
(one DOS call per read, as a game run on DOS makes; DJGPP's stdio read 16 KB
after every seek), and stat() is a single DOS find, not DJGPP's dozen calls
(which counted every entry of a directory each time a file was opened).
A DOSBOX.CNF from an older version keeps its irq= and [autoexec].

Left out on DOS: OpenGL/overlay output, screenshots/capture (libpng), host CD-ROM drives (CD images work), MP3/OGG CD-audio
tracks (SDL_sound), the debugger.
