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
    compat/        libgen.h, which DJGPP lacks (empty)
    test/          SPEED.COM: loops per second, as a CPU-timed game sees it;
                   MOUSE.COM: the INT 33h mouse position and buttons
    tools/         get-djgpp.sh

The DOSBox patch: DOSBOX.CNF and MAPPER.MAP next to DOSBOX.EXE,
fullscreen=true and usescancodes=false by default, and cycles / frameskip /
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

Left out on DOS: OpenGL/overlay output, screenshots/capture (libpng), IPX
and modem (SDL_net), host CD-ROM drives (CD images work), MP3/OGG CD-audio
tracks (SDL_sound), the debugger.
