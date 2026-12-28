# Standalone Makefile for nes_drm (libretro-fceumm + DRM/fbdev + ALSA + evdev)

MAINLINE_DIR ?= ../t153-mainline
BR2_OUT      ?= $(MAINLINE_DIR)/out/buildroot
SYSROOT      ?= $(BR2_OUT)/staging
CROSS_COMPILE ?= $(BR2_OUT)/host/bin/arm-none-linux-gnueabihf-

CC    := $(CROSS_COMPILE)gcc
AR    := $(CROSS_COMPILE)ar
STRIP := $(CROSS_COMPILE)strip

ARCH_FLAGS ?= -marm -mcpu=cortex-a7 -mfpu=neon-vfpv4 -mfloat-abi=hard
CFLAGS     ?= -O2 -Wall -Wextra -Wno-format-truncation $(ARCH_FLAGS) --sysroot=$(SYSROOT)
COMM_CFLAGS = -O2 $(ARCH_FLAGS) --sysroot=$(SYSROOT) -I$(COMM_DIR)/include -D__LIBRETRO__

FCEUMM_REPO   ?= https://github.com/libretro/libretro-fceumm.git
FCEUMM_COMMIT ?= 61d40c7
FCEUMM_DIR    ?= libretro-fceumm
FCEUMM_PLAT   ?= rpi2
FCEUMM_LIB    := $(FCEUMM_DIR)/libfceumm.a
COMM_DIR      := $(FCEUMM_DIR)/src/drivers/libretro/libretro-common

COMM_SRCS := \
	compat/compat_posix_string.c \
	compat/compat_snprintf.c \
	compat/compat_strcasestr.c \
	compat/compat_strl.c \
	compat/fopen_utf8.c \
	encodings/encoding_crc32.c \
	encodings/encoding_utf.c \
	features/features_cpu.c \
	file/file_path.c \
	file/file_path_io.c \
	streams/file_stream.c \
	string/rstrtod.c \
	string/stdstring.c \
	time/rtime.c \
	vfs/vfs_implementation.c

COMM_OBJS := $(addprefix comm_obj/,$(notdir $(COMM_SRCS:.c=.o)))
COMM_LIB  := libcomm.a

JOBS ?= $(shell nproc)

.PHONY: all fetch clean distclean

all: nes_drm

fetch: $(FCEUMM_DIR)/Makefile.libretro

$(FCEUMM_DIR)/Makefile.libretro:
	git clone --depth=1 $(FCEUMM_REPO) $(FCEUMM_DIR)
	@if [ "$$(git -C $(FCEUMM_DIR) rev-parse --short=7 HEAD)" != "$(FCEUMM_COMMIT)" ]; then \
		git -C $(FCEUMM_DIR) fetch --depth=1 origin $(FCEUMM_COMMIT) && \
		git -C $(FCEUMM_DIR) checkout $(FCEUMM_COMMIT); \
	fi

$(FCEUMM_LIB): $(FCEUMM_DIR)/Makefile.libretro
	$(MAKE) -C $(FCEUMM_DIR) -f Makefile.libretro -j$(JOBS) \
		platform=$(FCEUMM_PLAT) STATIC_LINKING=1 HAVE_HDPACK=0 TARGET=libfceumm.a \
		CC="$(CC)" AR="$(AR)" LDFLAGS="" fpic=""

comm_obj/%.o: $(FCEUMM_DIR)/Makefile.libretro
	@mkdir -p comm_obj
	@src="$$(for f in $(COMM_SRCS); do [ "$$(basename "$$f" .c)" = "$*" ] && echo "$$f"; done)"; \
	$(CC) $(COMM_CFLAGS) -c "$(COMM_DIR)/$$src" -o "$@"

$(COMM_LIB): $(COMM_OBJS)
	$(AR) rcs $@ $^

nes_drm: nes_drm.c $(FCEUMM_LIB) $(COMM_LIB)
	$(CC) $(CFLAGS) -I$(COMM_DIR)/include $< \
		-Wl,--start-group $(FCEUMM_LIB) $(COMM_LIB) -Wl,--end-group \
		-lasound -lm -lpthread -lrt -ldl -o $@
	$(STRIP) $@

clean:
	rm -rf comm_obj $(COMM_LIB) nes_drm nes_drm.gz
	@if [ -f $(FCEUMM_DIR)/Makefile.libretro ]; then \
		$(MAKE) -C $(FCEUMM_DIR) -f Makefile.libretro clean; \
	fi

distclean: clean
	rm -rf $(FCEUMM_DIR)
