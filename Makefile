# DOSBox for MS-DOS (DJGPP, 32-bit DPMI), for vmdos.
#
#   make            dosbox.exe (CWSDPMI's stub in front: uses the DPMI host
#                   that's there -- vmdos's, HDPMI32, Windows 9x -- else CWSDPMI)
#   make dist       build/dist/DOSBOX: DOSBOX.EXE, CWSDPMI.EXE, README.TXT
#   make clean
#
# Everything is in this tree: DOSBox (dosbox/, patched), SDL3 with its DOS
# port (SDL3/, sdl3-config/), the SDL 1.2 shim (sdl12/), CWSDPMI (cwsdpmi/).
# The compiler: i586-pc-msdosdjgpp-g++ on the PATH, else tools/get-djgpp.sh
# fetches one into deps/djgpp (x86_64 Linux; needs curl, bzip2, python3).

BUILD   = build
DOSBOX  = dosbox
SDL     = SDL3

CROSS  ?= i586-pc-msdosdjgpp-
ifeq ($(shell command -v $(CROSS)gcc 2>/dev/null),)
DJGPP_DIR := deps/djgpp
CROSS     := $(DJGPP_DIR)/bin/i586-pc-msdosdjgpp-
TOOLCHAIN := $(DJGPP_DIR)/bin/i586-pc-msdosdjgpp-gcc
endif
CC       = $(CROSS)gcc
CXX      = $(CROSS)g++
AR       = $(CROSS)ar
EXE2COFF = $(dir $(CROSS))../i586-pc-msdosdjgpp/bin/exe2coff
ifeq ($(TOOLCHAIN),)
EXE2COFF = $(or $(shell command -v $(CROSS)exe2coff 2>/dev/null),$(dir $(shell command -v $(CROSS)gcc))../i586-pc-msdosdjgpp/bin/exe2coff)
endif

all: dosbox.exe

$(DJGPP_DIR)/bin/i586-pc-msdosdjgpp-gcc:
	sh tools/get-djgpp.sh $(DJGPP_DIR)

# ---------------------------------------------------------------- SDL3
SDL_CFLAGS = -O2 -DNDEBUG -fno-strict-aliasing -w \
             -DSDL_BUILD_MAJOR_VERSION=3 -DSDL_BUILD_MINOR_VERSION=5 -DSDL_BUILD_MICRO_VERSION=0 \
             -DSDL_STATIC_LIB -DUSING_GENERATED_CONFIG_H \
             -Isdl3-config/build_config -Isdl3-config -I$(SDL)/include -I$(SDL)/src \
             -idirafter $(SDL)/src/video/khronos

SDL_SRCS = \
  src/SDL.c \
  src/SDL_assert.c \
  src/SDL_error.c \
  src/SDL_guid.c \
  src/SDL_hashtable.c \
  src/SDL_hints.c \
  src/SDL_list.c \
  src/SDL_log.c \
  src/SDL_properties.c \
  src/SDL_utils.c \
  src/atomic/SDL_atomic.c \
  src/atomic/SDL_spinlock.c \
  src/audio/SDL_audio.c \
  src/audio/SDL_audiocvt.c \
  src/audio/SDL_audiodev.c \
  src/audio/SDL_audioqueue.c \
  src/audio/SDL_audioresample.c \
  src/audio/SDL_audiotypecvt.c \
  src/audio/SDL_mixer.c \
  src/audio/SDL_wave.c \
  src/audio/disk/SDL_diskaudio.c \
  src/audio/dos/SDL_dosaudio_sb.c \
  src/audio/dummy/SDL_dummyaudio.c \
  src/camera/SDL_camera.c \
  src/camera/dummy/SDL_camera_dummy.c \
  src/core/SDL_core_unsupported.c \
  src/core/dos/SDL_dos.c \
  src/core/dos/SDL_dos_scheduler.c \
  src/cpuinfo/SDL_cpuinfo.c \
  src/dialog/SDL_dialog.c \
  src/dialog/dummy/SDL_dummydialog.c \
  src/dynapi/SDL_dynapi.c \
  src/events/SDL_categories.c \
  src/events/SDL_clipboardevents.c \
  src/events/SDL_displayevents.c \
  src/events/SDL_dropevents.c \
  src/events/SDL_events.c \
  src/events/SDL_eventwatch.c \
  src/events/SDL_keyboard.c \
  src/events/SDL_keymap.c \
  src/events/SDL_keysym_to_keycode.c \
  src/events/SDL_keysym_to_scancode.c \
  src/events/SDL_mouse.c \
  src/events/SDL_notificationevents.c \
  src/events/SDL_pen.c \
  src/events/SDL_quit.c \
  src/events/SDL_scancode_tables.c \
  src/events/SDL_touch.c \
  src/events/SDL_windowevents.c \
  src/events/imKStoUCS.c \
  src/filesystem/SDL_filesystem.c \
  src/filesystem/dos/SDL_sysfilesystem.c \
  src/filesystem/posix/SDL_sysfsops.c \
  src/gpu/SDL_gpu.c \
  src/gpu/xr/SDL_gpu_openxr.c \
  src/gpu/xr/SDL_openxrdyn.c \
  src/haptic/SDL_haptic.c \
  src/haptic/dummy/SDL_syshaptic.c \
  src/hidapi/SDL_hidapi.c \
  src/io/SDL_asyncio.c \
  src/io/SDL_iostream.c \
  src/io/generic/SDL_asyncio_generic.c \
  src/joystick/SDL_gamepad.c \
  src/joystick/SDL_joystick.c \
  src/joystick/SDL_steam_virtual_gamepad.c \
  src/joystick/controller_type.c \
  src/joystick/dos/SDL_sysjoystick.c \
  src/joystick/virtual/SDL_virtualjoystick.c \
  src/libm/e_atan2.c \
  src/libm/e_exp.c \
  src/libm/e_fmod.c \
  src/libm/e_log.c \
  src/libm/e_log10.c \
  src/libm/e_pow.c \
  src/libm/e_rem_pio2.c \
  src/libm/e_sqrt.c \
  src/libm/k_cos.c \
  src/libm/k_rem_pio2.c \
  src/libm/k_sin.c \
  src/libm/k_tan.c \
  src/libm/s_atan.c \
  src/libm/s_copysign.c \
  src/libm/s_cos.c \
  src/libm/s_fabs.c \
  src/libm/s_floor.c \
  src/libm/s_isinf.c \
  src/libm/s_isinff.c \
  src/libm/s_isnan.c \
  src/libm/s_isnanf.c \
  src/libm/s_modf.c \
  src/libm/s_scalbn.c \
  src/libm/s_sin.c \
  src/libm/s_tan.c \
  src/loadso/dummy/SDL_sysloadso.c \
  src/locale/SDL_locale.c \
  src/locale/dummy/SDL_syslocale.c \
  src/main/SDL_main_callbacks.c \
  src/main/SDL_runapp.c \
  src/main/dos/SDL_sysmain_runapp.c \
  src/main/generic/SDL_sysmain_callbacks.c \
  src/misc/SDL_libusb.c \
  src/misc/SDL_url.c \
  src/misc/dummy/SDL_sysurl.c \
  src/notification/SDL_notification.c \
  src/notification/dummy/SDL_dummynotification.c \
  src/power/SDL_power.c \
  src/process/SDL_process.c \
  src/process/dummy/SDL_dummyprocess.c \
  src/render/SDL_render.c \
  src/render/SDL_render_unsupported.c \
  src/render/SDL_yuv_sw.c \
  src/render/direct3d/SDL_render_d3d.c \
  src/render/direct3d/SDL_shaders_d3d.c \
  src/render/direct3d11/SDL_render_d3d11.c \
  src/render/direct3d11/SDL_shaders_d3d11.c \
  src/render/direct3d12/SDL_render_d3d12.c \
  src/render/direct3d12/SDL_shaders_d3d12.c \
  src/render/gpu/SDL_pipeline_gpu.c \
  src/render/gpu/SDL_render_gpu.c \
  src/render/gpu/SDL_shaders_gpu.c \
  src/render/ngage/SDL_render_ngage.c \
  src/render/opengl/SDL_render_gl.c \
  src/render/opengl/SDL_shaders_gl.c \
  src/render/opengles/SDL_render_gles.c \
  src/render/opengles2/SDL_render_gles2.c \
  src/render/opengles2/SDL_shaders_gles2.c \
  src/render/ps2/SDL_render_ps2.c \
  src/render/psp/SDL_render_psp.c \
  src/render/software/SDL_blendfillrect.c \
  src/render/software/SDL_blendline.c \
  src/render/software/SDL_blendpoint.c \
  src/render/software/SDL_drawline.c \
  src/render/software/SDL_drawpoint.c \
  src/render/software/SDL_render_sw.c \
  src/render/software/SDL_triangle.c \
  src/render/vitagxm/SDL_render_vita_gxm.c \
  src/render/vitagxm/SDL_render_vita_gxm_memory.c \
  src/render/vitagxm/SDL_render_vita_gxm_tools.c \
  src/render/vulkan/SDL_render_vulkan.c \
  src/render/vulkan/SDL_shaders_vulkan.c \
  src/sensor/SDL_sensor.c \
  src/sensor/dummy/SDL_dummysensor.c \
  src/stdlib/SDL_crc16.c \
  src/stdlib/SDL_crc32.c \
  src/stdlib/SDL_getenv.c \
  src/stdlib/SDL_iconv.c \
  src/stdlib/SDL_malloc.c \
  src/stdlib/SDL_memcpy.c \
  src/stdlib/SDL_memmove.c \
  src/stdlib/SDL_memset.c \
  src/stdlib/SDL_mslibc.c \
  src/stdlib/SDL_murmur3.c \
  src/stdlib/SDL_qsort.c \
  src/stdlib/SDL_random.c \
  src/stdlib/SDL_stdlib.c \
  src/stdlib/SDL_string.c \
  src/stdlib/SDL_strtokr.c \
  src/storage/SDL_storage.c \
  src/storage/generic/SDL_genericstorage.c \
  src/thread/SDL_thread.c \
  src/thread/dos/SDL_sysmutex.c \
  src/thread/dos/SDL_syssem.c \
  src/thread/dos/SDL_systhread.c \
  src/thread/dos/SDL_systls.c \
  src/thread/generic/SDL_syscond.c \
  src/thread/generic/SDL_sysrwlock.c \
  src/time/SDL_time.c \
  src/time/unix/SDL_systime.c \
  src/timer/SDL_timer.c \
  src/timer/dos/SDL_systimer.c \
  src/tray/SDL_tray_utils.c \
  src/tray/dummy/SDL_tray.c \
  src/video/SDL_RLEaccel.c \
  src/video/SDL_blit.c \
  src/video/SDL_blit_0.c \
  src/video/SDL_blit_1.c \
  src/video/SDL_blit_A.c \
  src/video/SDL_blit_N.c \
  src/video/SDL_blit_auto.c \
  src/video/SDL_blit_copy.c \
  src/video/SDL_blit_slow.c \
  src/video/SDL_bmp.c \
  src/video/SDL_clipboard.c \
  src/video/SDL_egl.c \
  src/video/SDL_fillrect.c \
  src/video/SDL_pixels.c \
  src/video/SDL_rect.c \
  src/video/SDL_rotate.c \
  src/video/SDL_stb.c \
  src/video/SDL_stretch.c \
  src/video/SDL_surface.c \
  src/video/SDL_video.c \
  src/video/SDL_video_unsupported.c \
  src/video/SDL_vulkan_utils.c \
  src/video/SDL_yuv.c \
  src/video/dos/SDL_dosevents.c \
  src/video/dos/SDL_dosframebuffer.c \
  src/video/dos/SDL_dosmodes.c \
  src/video/dos/SDL_dosmouse.c \
  src/video/dos/SDL_dosvideo.c \
  src/video/dummy/SDL_nullevents.c \
  src/video/dummy/SDL_nullframebuffer.c \
  src/video/dummy/SDL_nullvideo.c \
  src/video/yuv2rgb/yuv_rgb_lsx.c \
  src/video/yuv2rgb/yuv_rgb_sse.c \
  src/video/yuv2rgb/yuv_rgb_std.c

SDL_OBJS = $(addprefix $(BUILD)/sdl/,$(SDL_SRCS:.c=.o))
SDL3_LIB = $(BUILD)/libSDL3.a

$(BUILD)/sdl/%.o: $(SDL)/%.c | $(TOOLCHAIN)
	@mkdir -p $(dir $@)
	$(CC) $(SDL_CFLAGS) -MMD -MP -c $< -o $@

$(SDL3_LIB): $(SDL_OBJS)
	rm -f $@
	$(AR) rcs $@ $(SDL_OBJS)

# ---------------------------------------------------------------- DOSBox
OPT      = -O2 -march=pentium -mtune=generic
CPPFLAGS = -include config.h -I. -Icompat -Isdl12 -I$(DOSBOX)/include -I$(SDL)/include
CXXFLAGS = $(OPT) -std=gnu++98 -fno-strict-aliasing -Wno-deprecated -w
CFLAGS   = $(OPT) -fno-strict-aliasing -Wall -Wno-unused

SRCS = \
  src/dosbox.cpp \
  src/cpu/callback.cpp src/cpu/cpu.cpp src/cpu/flags.cpp src/cpu/modrm.cpp \
  src/cpu/core_full.cpp src/cpu/paging.cpp src/cpu/core_normal.cpp src/cpu/core_simple.cpp \
  src/cpu/core_prefetch.cpp src/cpu/core_dyn_x86.cpp src/cpu/core_dynrec.cpp \
  src/dos/dos.cpp src/dos/dos_lfn.cpp src/dos/dos_devices.cpp src/dos/dos_execute.cpp src/dos/dos_files.cpp \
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
  src/hardware/ipx.cpp src/hardware/ipxserver.cpp src/hardware/ipxhost.cpp \
  src/hardware/mame/fmopl.cpp src/hardware/mame/saa1099.cpp src/hardware/mame/sn76496.cpp \
  src/hardware/mame/ymdeltat.cpp src/hardware/mame/ymf262.cpp \
  src/hardware/serialport/serialdummy.cpp src/hardware/serialport/serialport.cpp \
  src/hardware/serialport/misc_util.cpp src/hardware/serialport/directserial.cpp \
  src/hardware/serialport/libserial.cpp src/hardware/serialport/softmodem.cpp \
  src/hardware/serialport/nullmodem.cpp src/hardware/serialport/sdlnet_dos.cpp \
  src/ints/mouse.cpp src/ints/xms.cpp src/ints/ems.cpp src/ints/int10.cpp src/ints/int10_char.cpp \
  src/ints/int10_memory.cpp src/ints/int10_misc.cpp src/ints/int10_modes.cpp src/ints/int10_vesa.cpp \
  src/ints/int10_pal.cpp src/ints/int10_put_pixel.cpp src/ints/int10_video_state.cpp \
  src/ints/int10_vptable.cpp src/ints/bios.cpp src/ints/bios_disk.cpp src/ints/bios_keyboard.cpp \
  src/misc/cross.cpp src/misc/messages.cpp src/misc/programs.cpp src/misc/setup.cpp src/misc/support.cpp \
  src/shell/shell.cpp src/shell/shell_batch.cpp src/shell/shell_cmds.cpp src/shell/shell_misc.cpp

OBJS = $(patsubst %.cpp,$(BUILD)/%.o,$(SRCS)) $(BUILD)/sdl12.o

$(BUILD)/%.o: $(DOSBOX)/%.cpp config.h | $(TOOLCHAIN)
	@mkdir -p $(dir $@)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -MMD -MP -c $< -o $@

# MAME's chips: DJGPP's int32_t is long, not int (same size), and they
# expect <string.h> from somewhere else
$(BUILD)/src/hardware/mame/%.o: CXXFLAGS += -fpermissive -include string.h

# A function-local static in an inline function lands in a .gnu.linkonce.b
# section (djgpp.djl moves those to .data); keep this one out of it.
$(BUILD)/src/hardware/memory.o: CXXFLAGS += -fno-weak

$(BUILD)/sdl12.o: sdl12/sdl12.c sdl12/SDL.h | $(TOOLCHAIN)
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) -I$(SDL)/include -c $< -o $@

# djgpp.djl: DJGPP's linker script with .gnu.linkonce.b.* in .data, so the
# 30 MB of .bss isn't stored in the EXE
$(BUILD)/dosbox-go32.exe: $(OBJS) $(SDL3_LIB) djgpp.djl
	$(CXX) $(OPT) -s -Wl,-T,djgpp.djl -o $@ $(OBJS) $(SDL3_LIB) -lm

$(BUILD)/dosbox.coff: $(BUILD)/dosbox-go32.exe
	$(EXE2COFF) $<
	mv $(BUILD)/dosbox-go32 $@

dosbox.exe: $(BUILD)/dosbox.coff
	cat cwsdpmi/bin/CWSDSTUB.EXE $< > $@

dist: dosbox.exe
	rm -rf $(BUILD)/dist/DOSBOX
	mkdir -p $(BUILD)/dist/DOSBOX
	cp dosbox.exe $(BUILD)/dist/DOSBOX/DOSBOX.EXE
	cp cwsdpmi/bin/CWSDPMI.EXE README.TXT $(BUILD)/dist/DOSBOX/

clean:
	rm -rf $(BUILD) dosbox.exe

-include $(OBJS:.o=.d) $(SDL_OBJS:.o=.d)

.PHONY: all dist clean
