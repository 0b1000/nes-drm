# nes-drm

Minimal Linux NES emulator frontend wrapping [`libretro-fceumm`](https://github.com/libretro/libretro-fceumm) directly on top of **DRM dumb buffer / fbdev**, **ALSA**, and **evdev** (zero SDL2/X11/Wayland dependencies).

## Features

- **Video**: Auto-selects DRM dumb buffer (`/dev/dri/card0`, async `DRM_IOCTL_MODE_DIRTYFB` thread), falling back to `/dev/fb0` if unavailable; scales 256×240 to 480×450 with a compact status HUD (ROM, FPS, audio, pad, active buttons).
- **Audio**: ALSA playback (`48 kHz`, `S16_LE`, 2ch, `period=256`, `buffer=1536`, ~42 ms latency) with graceful recovery and `--no-audio` fallback.
- **Input**: Hot-plug `evdev` gamepad support (HID & `xpad` XInput layouts, 22% stick deadzone, mouse devices skipped) plus keyboard fallback.
- **Runtime**: Links statically against `libfceumm.a` + minimal `libretro-common`; runtime deps are only `libasound.so.2`, `libm.so.6`, and `libc.so.6`.

## Build

Native build (requires `gcc`, `make`, `git`, and ALSA dev headers such as `libasound2-dev`):

```bash
make                # clones libretro-fceumm @ 61d40c7 if missing, builds & strips ./nes_drm
```

Cross-compile example (ARMv7 Cortex-A7 hard-float):

```bash
make CROSS_COMPILE=arm-linux-gnueabihf- \
     SYSROOT=/path/to/sysroot \
     ARCH_FLAGS="-marm -mcpu=cortex-a7 -mfpu=neon-vfpv4 -mfloat-abi=hard" \
     FCEUMM_PLAT=rpi2 \
     FCEUMM_DIR=/path/to/libretro-fceumm
```

## Usage

Supply your own `.nes` ROM files (ROMs are **not** included in this repository):

```bash
./nes_drm [--dev /dev/dri/card0|/dev/fb0] [--audio hw:1,0|--no-audio] [--frames N] <rom1.nes> [rom2.nes ...]
```

### Controls (US / Xbox Layout)

| Input | Action |
| :--- | :--- |
| D-Pad / Left Stick | Directional pad |
| `A` (`BTN_SOUTH`, bottom) | NES **A** (Jump) |
| `B` (`BTN_EAST`, right) | NES **B** (Run / Fire) |
| `X` (`BTN_NORTH`) | Turbo NES **B** (~10 Hz, 3f on / 3f off) |
| `Y` (`BTN_WEST`) | Turbo NES **A** (~10 Hz, 3f on / 3f off) |
| `SELECT` / `START` | NES Select / Start |
| Hold `SELECT + START` (0.5 s) | Reset current ROM (or keyboard `R`, or `SIGUSR2`) |
| Hold `LB + RB` (0.5 s) | Next ROM (or keyboard `N`, or `SIGUSR1`) |

## License

- `nes_drm.c` is provided as-is; see upstream [`libretro-fceumm`](https://github.com/libretro/libretro-fceumm) for core licensing terms (GPL-2.0).
