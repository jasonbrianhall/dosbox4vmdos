DOSBox for MS-DOS (DJGPP), for vmdos
====================================

DOSBox (SVN r4194, 2019) built as a 32-bit DPMI program, on the SDL3 DOS
port from WarpNES/SDLPoP-DOS through an SDL 1.2 shim (sdl12/). For games
that time themselves by the CPU and run too fast natively under vmdos:
DOSBox's cycles= pins the speed.

Build
-----
    i586-pc-msdosdjgpp-g++ on the PATH (vmdos: sh tools/get-djgpp.sh DIR)
    WarpNES checked out next to DOSBox (or SDLDOS=path/to/warpnes/msdos)
    cd msdos && make          -> dosbox.exe

The DOSBox source needs dosbox-djgpp.patch (config next to the EXE as
DOSBOX.CNF, MAPPER.MAP, fullscreen and usescancodes=false by default).

Files
-----
    sdl12/SDL.h, sdl12.c   SDL 1.2 API on SDL3 (video, events, audio, joystick, mutexes)
    config.h               hand-written config.h for DJGPP
    djgpp.djl              DJGPP's linker script with .gnu.linkonce.b.* moved to
                           .data, so 30 MB of .bss isn't stored in the EXE
    compat/libgen.h        empty; DJGPP has none
    test/speed.asm         SPEED.COM: loops per second, as a CPU-timed game sees it

Use
---
    C:\DOSBOX> DOSBOX
    Z:\> MOUNT C C:/GAMES
    Z:\> C:
    C:\> CD SLOWGAME
    C:\> GAME

Set cycles= in DOSBOX.CNF (written next to DOSBOX.EXE on the first run),
or Ctrl+F11 / Ctrl+F12 while it runs. core=dynamic works.

Left out on DOS: OpenGL/overlay output, screenshots/capture (libpng),
IPX and modem (SDL_net), host CD-ROM drives (CD images work), MP3/OGG
CD-audio tracks (SDL_sound), the debugger.
