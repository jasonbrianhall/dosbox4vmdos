# DOSBox for MS-DOS (DJGPP, 32-bit DPMI), on SDL3's DOS port through an
# SDL 1.2 shim (sdl12/).
#
#   make            dosbox.exe, CWSDPMI's stub in front (uses the DPMI host
#                   that is there: vmdos's, HDPMI32, Windows 9x; else CWSDPMI)
#   make dist       build/dist/DOSBOX: the folder to copy to a DOS disk
#   make clean
#
# Needs i586-pc-msdosdjgpp-g++ on the PATH and the SDL3 DOS port: SDL3/,
# sdl3-config/ and cwsdpmi/ from WarpNES's msdos/ folder (SDLDOS=dir).

CROSS  ?= i586-pc-msdosdjgpp-
CC      = $(CROSS)gcc
CXX     = $(CROSS)g++
AR      = $(CROSS)ar
SDLDOS ?= ../../warpnes/msdos
EXE2COFF ?= $(dir $(shell command -v $(CROSS)gcc))../i586-pc-msdosdjgpp/bin/exe2coff

TOP     = ..
BUILD   = build
SDL3_LIB = $(SDLDOS)/build/libSDL3.a

OPT      = -O2 -march=pentium -mtune=generic
CPPFLAGS = -include config.h -I. -Icompat -Isdl12 -I$(TOP)/include -I$(SDLDOS)/SDL3/include
CXXFLAGS = $(OPT) -std=gnu++98 -fno-strict-aliasing -Wno-deprecated -w
CFLAGS   = $(OPT) -fno-strict-aliasing -Wall -Wno-unused

SRCS = \
  src/dosbox.cpp \
  src/cpu/callback.cpp src/cpu/cpu.cpp src/cpu/flags.cpp src/cpu/modrm.cpp \
  src/cpu/core_full.cpp src/cpu/paging.cpp src/cpu/core_normal.cpp src/cpu/core_simple.cpp \
  src/cpu/core_prefetch.cpp src/cpu/core_dyn_x86.cpp src/cpu/core_dynrec.cpp \
  src/dos/dos.cpp src/dos/dos_devices.cpp src/dos/dos_execute.cpp src/dos/dos_files.cpp \
  src/dos/dos_ioctl.cpp src/dos/dos_memory.cpp src/dos/dos_misc.cpp src/dos/dos_classes.cpp \
  src/dos/dos_programs.cpp src/dos/dos_tables.cpp src/dos/drives.cpp src/dos/drive_virtual.cpp \
  src/dos/drive_local.cpp src/dos/drive_cache.cpp src/dos/drive_fat.cpp src/dos/drive_iso.cpp \
  src/dos/dos_mscdex.cpp src/dos/dos_keyboard_layout.cpp src/dos/cdrom.cpp src/dos/cdrom_image.cpp \
  src/fpu/fpu.cpp \
  src/gui/sdlmain.cpp src/gui/sdl_mapper.cpp src/gui/render.cpp src/gui/render_scalers.cpp \
  src/gui/midi.cpp \
  src/hardware/adlib.cpp src/hardware/dma.cpp src/hardware/gameblaster.cpp src/hardware/hardware.cpp \
  src/hardware/iohandler.cpp src/hardware/joystick.cpp src/hardware/keyboard.cpp src/hardware/memory.cpp \
  src/hardware/mixer.cpp src/hardware/pcspeaker.cpp src/hardware/pci_bus.cpp src/hardware/pic.cpp \
  src/hardware/sblaster.cpp src/hardware/tandy_sound.cpp src/hardware/timer.cpp src/hardware/vga.cpp \
  src/hardware/vga_attr.cpp src/hardware/vga_crtc.cpp src/hardware/vga_dac.cpp src/hardware/vga_draw.cpp \
  src/hardware/vga_gfx.cpp src/hardware/vga_other.cpp src/hardware/vga_memory.cpp src/hardware/vga_misc.cpp \
  src/hardware/vga_seq.cpp src/hardware/vga_xga.cpp src/hardware/vga_s3.cpp src/hardware/vga_tseng.cpp \
  src/hardware/vga_paradise.cpp src/hardware/cmos.cpp src/hardware/disney.cpp src/hardware/gus.cpp \
  src/hardware/mpu401.cpp src/hardware/dbopl.cpp \
  src/hardware/mame/fmopl.cpp src/hardware/mame/saa1099.cpp src/hardware/mame/sn76496.cpp \
  src/hardware/mame/ymdeltat.cpp src/hardware/mame/ymf262.cpp \
  src/hardware/serialport/serialdummy.cpp src/hardware/serialport/serialport.cpp \
  src/hardware/serialport/misc_util.cpp src/hardware/serialport/directserial.cpp \
  src/hardware/serialport/libserial.cpp src/hardware/serialport/softmodem.cpp \
  src/hardware/serialport/nullmodem.cpp \
  src/ints/mouse.cpp src/ints/xms.cpp src/ints/ems.cpp src/ints/int10.cpp src/ints/int10_char.cpp \
  src/ints/int10_memory.cpp src/ints/int10_misc.cpp src/ints/int10_modes.cpp src/ints/int10_vesa.cpp \
  src/ints/int10_pal.cpp src/ints/int10_put_pixel.cpp src/ints/int10_video_state.cpp \
  src/ints/int10_vptable.cpp src/ints/bios.cpp src/ints/bios_disk.cpp src/ints/bios_keyboard.cpp \
  src/misc/cross.cpp src/misc/messages.cpp src/misc/programs.cpp src/misc/setup.cpp src/misc/support.cpp \
  src/shell/shell.cpp src/shell/shell_batch.cpp src/shell/shell_cmds.cpp src/shell/shell_misc.cpp

OBJS = $(patsubst %.cpp,$(BUILD)/%.o,$(SRCS)) $(BUILD)/sdl12.o

all: dosbox.exe

$(BUILD)/%.o: $(TOP)/%.cpp config.h
	@mkdir -p $(dir $@)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -MMD -MP -c $< -o $@

$(BUILD)/sdl12.o: sdl12/sdl12.c sdl12/SDL.h
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) -I$(SDLDOS)/SDL3/include -c $< -o $@

$(SDL3_LIB):
	$(MAKE) -C $(SDLDOS) DOCKER=0 build/libSDL3.a

$(BUILD)/dosbox-go32.exe: $(OBJS) $(SDL3_LIB) djgpp.djl
	$(CXX) $(OPT) -s -Wl,-T,djgpp.djl -o $@ $(OBJS) $(SDL3_LIB) -lm

$(BUILD)/dosbox.coff: $(BUILD)/dosbox-go32.exe
	$(EXE2COFF) $<
	mv $(BUILD)/dosbox-go32 $@

dosbox.exe: $(BUILD)/dosbox.coff
	cat $(SDLDOS)/cwsdpmi/bin/CWSDSTUB.EXE $< > $@

dist: dosbox.exe
	rm -rf $(BUILD)/dist/DOSBOX
	mkdir -p $(BUILD)/dist/DOSBOX
	cp dosbox.exe $(BUILD)/dist/DOSBOX/DOSBOX.EXE
	cp $(SDLDOS)/cwsdpmi/bin/CWSDPMI.EXE $(BUILD)/dist/DOSBOX/
	cp README.TXT $(BUILD)/dist/DOSBOX/ 2>/dev/null || true

clean:
	rm -rf $(BUILD) dosbox.exe

-include $(OBJS:.o=.d)

.PHONY: all dist clean

# MAME's chips: DJGPP's int32_t is long, not int (same size), and they
# expect <string.h> from somewhere else
$(BUILD)/src/hardware/mame/%.o: CXXFLAGS += -fpermissive -include string.h

# A function-local static in an inline function lands in a .gnu.linkonce.b
# section marked CONTENTS, which would make all 30 MB of .bss part of the
# file. memory.cpp is the only file that has one; it's only used there.
$(BUILD)/src/hardware/memory.o: CXXFLAGS += -fno-weak
