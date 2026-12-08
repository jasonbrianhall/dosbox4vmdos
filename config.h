/* config.h for the MS-DOS (DJGPP) build of DOSBox, written by hand
   (autoconf doesn't cross-compile for DJGPP). */
#ifndef DOSBOX_MSDOS_CONFIG_H
#define DOSBOX_MSDOS_CONFIG_H

#define VERSION "SVN-DOS"
#define PACKAGE "dosbox"

/* the host: 32-bit x86, DPMI, DJGPP */
#define C_TARGETCPU X86
#define C_UNALIGNED_MEMORY 1

/* CPU cores: normal, simple, full, prefetch and the x86 recompiler. DJGPP's
   code and data selectors cover the same memory, so code the recompiler
   writes into malloc'd memory can be run without mprotect. */
#define C_DYNAMIC_X86 1
/* #undef C_DYNREC */
/* #undef C_HAVE_MPROTECT */
#define C_CORE_INLINE 1
#define C_FPU 1
#define C_FPU_X86 1

/* left out on DOS */
/* #undef C_DEBUG */
/* #undef C_HEAVY_DEBUG */
/* #undef C_SSHOT */          /* needs libpng */
/* #undef C_OPENGL */
/* #undef C_DDRAW */
#define C_MODEM 1             /* on vmdos's own TCP (serialport/sdlnet_dos.cpp) */
#define C_IPX 1               /* on the PC's IPX driver (ipxhost.cpp), not UDP */
#define C_DIRECTSERIAL 1      /* the PC's UART itself (libserial.cpp, __DJGPP__) */
/* #undef C_SDL_SOUND */      /* CD images: no MP3/OGG audio tracks, BIN/CUE and ISO are fine */
/* #undef C_SET_PRIORITY */
/* #undef C_X11_XKB */

/* #undef ENVIRON_INCLUDED */
#define ENVIRON_LINKED 1
/* #undef DB_HAVE_CLOCK_GETTIME */

#define C_ATTRIBUTE_ALWAYS_INLINE 1
#define C_ATTRIBUTE_FASTCALL 1
#define C_HAS_ATTRIBUTE 1
#define C_HAS_BUILTIN_EXPECT 1

#define HAVE_INTTYPES_H 1
#define HAVE_STDINT_H 1
#define HAVE_SYS_TYPES_H 1
/* #undef HAVE_SYS_SOCKET_H */
/* #undef HAVE_NETINET_IN_H */
#define HAVE_PWD_H 1
#define DIRENT_HAS_D_TYPE 1   /* DJGPP's readdir fills it from the DOS find: no stat per entry */
#define STDC_HEADERS 1

#if C_ATTRIBUTE_ALWAYS_INLINE
#define INLINE inline __attribute__((always_inline))
#else
#define INLINE inline
#endif

#if C_ATTRIBUTE_FASTCALL
#define DB_FASTCALL __attribute__((fastcall))
#else
#define DB_FASTCALL
#endif

#define GCC_ATTRIBUTE(x) __attribute__ ((x))
#define GCC_UNLIKELY(x) __builtin_expect((x),0)
#define GCC_LIKELY(x) __builtin_expect((x),1)

typedef double Real64;
typedef unsigned char Bit8u;
typedef   signed char Bit8s;
typedef unsigned short Bit16u;
typedef   signed short Bit16s;
typedef unsigned int Bit32u;
typedef   signed int Bit32s;
typedef unsigned long long Bit64u;
typedef   signed long long Bit64s;
typedef Bit32u Bitu;
typedef Bit32s Bits;

#endif
