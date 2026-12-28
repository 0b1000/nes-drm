#define _GNU_SOURCE
#include <alsa/asoundlib.h>
#include <dirent.h>
#include <drm/drm.h>
#include <drm/drm_mode.h>
#include <errno.h>
#include <fcntl.h>
#include <linux/fb.h>
#include <linux/input.h>
#include <math.h>
#include <pthread.h>
#include <signal.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#include "libretro.h"

#ifndef RETRO_ENVIRONMENT_GET_TARGET_SAMPLE_RATE
#define RETRO_ENVIRONMENT_GET_TARGET_SAMPLE_RATE (81 | RETRO_ENVIRONMENT_EXPERIMENTAL)
#endif

/* ---- Tiny 5x7 ASCII font (0x20..0x7E) for HUD bar ---- */
static const uint8_t font5x7[][5] = {
    {0x00,0x00,0x00,0x00,0x00}, /* ' ' */
    {0x00,0x00,0x5f,0x00,0x00}, /* ! */
    {0x00,0x07,0x00,0x07,0x00}, /* " */
    {0x14,0x7f,0x14,0x7f,0x14}, /* # */
    {0x24,0x2a,0x7f,0x2a,0x12}, /* $ */
    {0x23,0x13,0x08,0x64,0x62}, /* % */
    {0x36,0x49,0x55,0x22,0x50}, /* & */
    {0x00,0x05,0x03,0x00,0x00}, /* ' */
    {0x00,0x1c,0x22,0x41,0x00}, /* ( */
    {0x00,0x41,0x22,0x1c,0x00}, /* ) */
    {0x14,0x08,0x3e,0x08,0x14}, /* * */
    {0x08,0x08,0x3e,0x08,0x08}, /* + */
    {0x00,0x50,0x30,0x00,0x00}, /* , */
    {0x08,0x08,0x08,0x08,0x08}, /* - */
    {0x00,0x60,0x60,0x00,0x00}, /* . */
    {0x20,0x10,0x08,0x04,0x02}, /* / */
    {0x3e,0x51,0x49,0x45,0x3e}, /* 0 */
    {0x00,0x42,0x7f,0x40,0x00}, /* 1 */
    {0x42,0x61,0x51,0x49,0x46}, /* 2 */
    {0x21,0x41,0x45,0x4b,0x31}, /* 3 */
    {0x18,0x14,0x12,0x7f,0x10}, /* 4 */
    {0x27,0x45,0x45,0x45,0x39}, /* 5 */
    {0x3c,0x4a,0x49,0x49,0x30}, /* 6 */
    {0x01,0x71,0x09,0x05,0x03}, /* 7 */
    {0x36,0x49,0x49,0x49,0x36}, /* 8 */
    {0x06,0x49,0x49,0x29,0x1e}, /* 9 */
    {0x00,0x36,0x36,0x00,0x00}, /* : */
    {0x00,0x56,0x36,0x00,0x00}, /* ; */
    {0x08,0x14,0x22,0x41,0x00}, /* < */
    {0x14,0x14,0x14,0x14,0x14}, /* = */
    {0x00,0x41,0x22,0x14,0x08}, /* > */
    {0x02,0x01,0x51,0x09,0x06}, /* ? */
    {0x32,0x49,0x79,0x41,0x3e}, /* @ */
    {0x7e,0x11,0x11,0x11,0x7e}, /* A */
    {0x7f,0x49,0x49,0x49,0x36}, /* B */
    {0x3e,0x41,0x41,0x41,0x22}, /* C */
    {0x7f,0x41,0x41,0x22,0x1c}, /* D */
    {0x7f,0x49,0x49,0x49,0x41}, /* E */
    {0x7f,0x09,0x09,0x09,0x01}, /* F */
    {0x3e,0x41,0x49,0x49,0x7a}, /* G */
    {0x7f,0x08,0x08,0x08,0x7f}, /* H */
    {0x00,0x41,0x7f,0x41,0x00}, /* I */
    {0x20,0x40,0x41,0x3f,0x01}, /* J */
    {0x7f,0x08,0x14,0x22,0x41}, /* K */
    {0x7f,0x40,0x40,0x40,0x40}, /* L */
    {0x7f,0x02,0x0c,0x02,0x7f}, /* M */
    {0x7f,0x04,0x08,0x10,0x7f}, /* N */
    {0x3e,0x41,0x41,0x41,0x3e}, /* O */
    {0x7f,0x09,0x09,0x09,0x06}, /* P */
    {0x3e,0x41,0x51,0x21,0x5e}, /* Q */
    {0x7f,0x09,0x19,0x29,0x46}, /* R */
    {0x46,0x49,0x49,0x49,0x31}, /* S */
    {0x01,0x01,0x7f,0x01,0x01}, /* T */
    {0x3f,0x40,0x40,0x40,0x3f}, /* U */
    {0x1f,0x20,0x40,0x20,0x1f}, /* V */
    {0x3f,0x40,0x38,0x40,0x3f}, /* W */
    {0x63,0x14,0x08,0x14,0x63}, /* X */
    {0x07,0x08,0x70,0x08,0x07}, /* Y */
    {0x61,0x51,0x49,0x45,0x43}, /* Z */
    {0x00,0x7f,0x41,0x41,0x00}, /* [ */
    {0x02,0x04,0x08,0x10,0x20}, /* \ */
    {0x00,0x41,0x41,0x7f,0x00}, /* ] */
    {0x04,0x02,0x01,0x02,0x04}, /* ^ */
    {0x40,0x40,0x40,0x40,0x40}, /* _ */
    {0x00,0x01,0x02,0x04,0x00}, /* ` */
    {0x20,0x54,0x54,0x54,0x78}, /* a */
    {0x7f,0x48,0x44,0x44,0x38}, /* b */
    {0x38,0x44,0x44,0x44,0x20}, /* c */
    {0x38,0x44,0x44,0x48,0x7f}, /* d */
    {0x38,0x54,0x54,0x54,0x18}, /* e */
    {0x08,0x7e,0x09,0x01,0x02}, /* f */
    {0x0c,0x52,0x52,0x52,0x3e}, /* g */
    {0x7f,0x08,0x04,0x04,0x78}, /* h */
    {0x00,0x44,0x7d,0x40,0x00}, /* i */
    {0x20,0x40,0x44,0x3d,0x00}, /* j */
    {0x7f,0x10,0x28,0x44,0x00}, /* k */
    {0x00,0x41,0x7f,0x40,0x00}, /* l */
    {0x7c,0x04,0x18,0x04,0x78}, /* m */
    {0x7c,0x08,0x04,0x04,0x78}, /* n */
    {0x38,0x44,0x44,0x44,0x38}, /* o */
    {0x7c,0x14,0x14,0x14,0x08}, /* p */
    {0x08,0x14,0x14,0x18,0x7c}, /* q */
    {0x7c,0x08,0x04,0x04,0x08}, /* r */
    {0x48,0x54,0x54,0x54,0x20}, /* s */
    {0x04,0x3f,0x44,0x40,0x20}, /* t */
    {0x3c,0x40,0x40,0x20,0x7c}, /* u */
    {0x1c,0x20,0x40,0x20,0x1c}, /* v */
    {0x3c,0x40,0x30,0x40,0x3c}, /* w */
    {0x44,0x28,0x10,0x28,0x44}, /* x */
    {0x0c,0x50,0x50,0x50,0x3c}, /* y */
    {0x44,0x64,0x54,0x4c,0x44}, /* z */
    {0x00,0x08,0x36,0x41,0x00}, /* { */
    {0x00,0x00,0x7f,0x00,0x00}, /* | */
    {0x00,0x41,0x36,0x08,0x00}, /* } */
    {0x10,0x08,0x08,0x10,0x08}, /* ~ */
};

/* ---- Globals ---- */
static volatile sig_atomic_t g_quit = 0;
static volatile sig_atomic_t g_next_rom = 0;
static volatile sig_atomic_t g_reset_rom = 0;

static enum retro_pixel_format g_pixfmt = RETRO_PIXEL_FORMAT_RGB565;
static unsigned g_target_rate = 48000;
static double g_core_fps = 60.0988;
static double g_core_rate = 48000.0;

/* Framebuffer / DRM dumb buffer */
static int g_fb_fd = -1;
static uint8_t *g_fb_mem = NULL;
static size_t g_fb_len = 0;
static struct fb_fix_screeninfo g_finfo;
static struct fb_var_screeninfo g_vinfo;
static bool g_fb_native_rgb565 = false;
static bool g_fb_native_xrgb8888 = false;
static bool g_is_drm = false;
static uint32_t g_drm_fb_id = 0;
static uint32_t g_drm_handle = 0;
static uint32_t g_drm_conn_id = 0;
static uint32_t g_drm_crtc_id = 0;
static struct drm_mode_modeinfo g_drm_mode;
static uint32_t g_rgb565_lut[65536];
static uint16_t g_x_lut[1024];
static uint16_t g_y_lut[1024];
static unsigned g_last_src_w = 0, g_last_src_h = 0;
static unsigned g_dst_w = 0, g_dst_h = 0, g_dst_x = 0, g_dst_y = 0;
static uint64_t g_frames = 0;
static bool g_fb_dirty = false;
static double g_disp_fps = 0.0;
static const char *g_rom_label = "NES";

/* Async DRM flush thread & per-phase timing */
static pthread_t g_drm_thr;
static pthread_mutex_t g_drm_mtx = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t g_drm_cv = PTHREAD_COND_INITIALIZER;
static bool g_drm_thr_started = false;
static bool g_drm_thr_stop = false;
static bool g_drm_kick = false;
static uint64_t g_t_emu_us = 0, g_t_aud_us = 0, g_t_vid_us = 0, g_t_dirty_us = 0;
static uint64_t g_stat_frames_acc = 0;
static uint64_t g_dirty_calls = 0;

/* Audio (ALSA) */
static snd_pcm_t *g_pcm = NULL;
static const char *g_audio_dev = "hw:1,0";
static unsigned g_audio_rate = 48000;
static bool g_audio_ok = false;
static bool g_audio_disabled = false;
static uint64_t g_audio_frames = 0;
static uint64_t g_audio_underruns = 0;
static double g_resamp_phase = 0.0;
static int16_t g_resamp_buf[8192 * 2];
static uint64_t g_last_audio_retry_ms = 0;

/* Input (evdev) */
#define MAX_EVDEV 4
typedef struct {
    int fd;
    char path[64];
    char name[128];
    bool is_gamepad;
    bool is_kbd;
    struct input_absinfo abs_x;
    struct input_absinfo abs_y;
    bool has_abs_x;
    bool has_abs_y;
} input_dev_t;

static input_dev_t g_devs[MAX_EVDEV];
static int g_num_devs = 0;
static uint64_t g_last_scan_ms = 0;
static struct timespec g_last_input_mtime = {0, 0};
static bool g_input_scanned_once = false;
static uint32_t g_btn_mask = 0;
static uint64_t g_lr_hold_start_ms = 0;
static uint64_t g_ss_hold_start_ms = 0;
static bool g_lr_fired = false;
static bool g_ss_fired = false;
static int g_pad_count = 0;
static char g_primary_pad[64] = "none";
static uint8_t g_dpad_hat = 0;
static uint8_t g_dpad_btn = 0;
static uint8_t g_dpad_stick = 0;
static uint8_t g_dpad_kbd = 0;
static uint32_t g_btn_pad = 0;
static uint32_t g_btn_kbd = 0;
static bool g_turbo_a = false;
static bool g_turbo_b = false;
static unsigned g_turbo_a_cnt = 0;
static unsigned g_turbo_b_cnt = 0;

static uint64_t now_ms(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000ULL + (uint64_t)ts.tv_nsec / 1000000ULL;
}

static uint64_t now_us(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000000ULL + (uint64_t)ts.tv_nsec / 1000ULL;
}

static void on_sig(int sig) {
    if (sig == SIGUSR1)
        g_next_rom = 1;
    else if (sig == SIGUSR2)
        g_reset_rom = 1;
    else
        g_quit = 1;
}

static void retro_log_cb(enum retro_log_level level, const char *fmt, ...) {
    if (level < RETRO_LOG_WARN)
        return;
    va_list ap;
    va_start(ap, fmt);
    fprintf(stderr, "[core] ");
    vfprintf(stderr, fmt, ap);
    va_end(ap);
}

/* ---- Framebuffer helpers ---- */
static inline uint32_t pack_rgb(uint8_t r, uint8_t g, uint8_t b) {
    uint32_t rv = (r >> (8 - g_vinfo.red.length)) << g_vinfo.red.offset;
    uint32_t gv = (g >> (8 - g_vinfo.green.length)) << g_vinfo.green.offset;
    uint32_t bv = (b >> (8 - g_vinfo.blue.length)) << g_vinfo.blue.offset;
    return rv | gv | bv;
}

static void fb_put_px(unsigned x, unsigned y, uint32_t pix) {
    if (x >= g_vinfo.xres || y >= g_vinfo.yres)
        return;
    uint8_t *p = g_fb_mem + (size_t)y * g_finfo.line_length + x * (g_vinfo.bits_per_pixel / 8);
    if (g_vinfo.bits_per_pixel == 16)
        *(uint16_t *)p = (uint16_t)pix;
    else if (g_vinfo.bits_per_pixel == 32)
        *(uint32_t *)p = pix;
    else if (g_vinfo.bits_per_pixel == 24) {
        p[0] = pix & 0xff;
        p[1] = (pix >> 8) & 0xff;
        p[2] = (pix >> 16) & 0xff;
    }
}

static void fb_fill_rect(unsigned x, unsigned y, unsigned w, unsigned h, uint32_t pix) {
    for (unsigned j = y; j < y + h && j < g_vinfo.yres; j++) {
        for (unsigned i = x; i < x + w && i < g_vinfo.xres; i++)
            fb_put_px(i, j, pix);
    }
}

static void fb_draw_char(unsigned x, unsigned y, char c, uint32_t fg, uint32_t bg) {
    if (c < 0x20 || c > 0x7e)
        c = '?';
    const uint8_t *col = font5x7[c - 0x20];
    for (unsigned dy = 0; dy < 7; dy++) {
        for (unsigned dx = 0; dx < 5; dx++) {
            uint32_t color = (col[dx] & (1u << dy)) ? fg : bg;
            fb_put_px(x + dx, y + dy, color);
        }
        fb_put_px(x + 5, y + dy, bg);
    }
}

static void fb_draw_text(unsigned x, unsigned y, const char *s, uint32_t fg, uint32_t bg) {
    while (*s && x + 6 <= g_vinfo.xres) {
        fb_draw_char(x, y, *s++, fg, bg);
        x += 6;
    }
}

static void build_rgb565_lut(void) {
    for (uint32_t p = 0; p < 65536; p++) {
        uint32_t r = ((p >> 11) & 0x1f);
        uint32_t g = ((p >> 5) & 0x3f);
        uint32_t b = (p & 0x1f);
        r = (r << 3) | (r >> 2);
        g = (g << 2) | (g >> 4);
        b = (b << 3) | (b >> 2);
        g_rgb565_lut[p] = (r << 16) | (g << 8) | b;
    }
}

static void drm_flush_full(void) {
    if (!g_is_drm || g_fb_fd < 0 || !g_drm_fb_id)
        return;
    uint64_t t0 = now_us();
    struct drm_mode_fb_dirty_cmd dirty;
    memset(&dirty, 0, sizeof(dirty));
    dirty.fb_id = g_drm_fb_id;
    ioctl(g_fb_fd, DRM_IOCTL_MODE_DIRTYFB, &dirty);
    g_t_dirty_us += now_us() - t0;
    g_dirty_calls++;
}

static void *drm_flush_thread(void *arg) {
    (void)arg;
    while (1) {
        pthread_mutex_lock(&g_drm_mtx);
        while (!g_drm_kick && !g_drm_thr_stop)
            pthread_cond_wait(&g_drm_cv, &g_drm_mtx);
        bool stop = g_drm_thr_stop;
        g_drm_kick = false;
        pthread_mutex_unlock(&g_drm_mtx);
        if (stop)
            break;
        drm_flush_full();
    }
    return NULL;
}

static void drm_schedule_flush(void) {
    if (!g_is_drm)
        return;
    if (!g_drm_thr_started) {
        drm_flush_full();
        return;
    }
    pthread_mutex_lock(&g_drm_mtx);
    g_drm_kick = true;
    pthread_cond_signal(&g_drm_cv);
    pthread_mutex_unlock(&g_drm_mtx);
}

static void fb_clear(void) {
    if (!g_fb_mem)
        return;
    memset(g_fb_mem, 0, g_fb_len);
    g_fb_dirty = true;
}

static int drm_init(const char *path) {
    int fd = open(path, O_RDWR | O_CLOEXEC);
    if (fd < 0) {
        fprintf(stderr, "drm: open %s failed: %s\n", path, strerror(errno));
        return -1;
    }

    struct drm_mode_card_res res;
    memset(&res, 0, sizeof(res));
    if (ioctl(fd, DRM_IOCTL_MODE_GETRESOURCES, &res) < 0) {
        fprintf(stderr, "drm: GETRESOURCES failed: %s\n", strerror(errno));
        close(fd);
        return -1;
    }

    uint32_t *conns = calloc(res.count_connectors ? res.count_connectors : 1, sizeof(uint32_t));
    uint32_t *crtcs = calloc(res.count_crtcs ? res.count_crtcs : 1, sizeof(uint32_t));
    uint32_t *encs = calloc(res.count_encoders ? res.count_encoders : 1, sizeof(uint32_t));
    res.connector_id_ptr = (uint64_t)(uintptr_t)conns;
    res.crtc_id_ptr = (uint64_t)(uintptr_t)crtcs;
    res.encoder_id_ptr = (uint64_t)(uintptr_t)encs;
    if (ioctl(fd, DRM_IOCTL_MODE_GETRESOURCES, &res) < 0) {
        fprintf(stderr, "drm: GETRESOURCES(2) failed: %s\n", strerror(errno));
        free(conns); free(crtcs); free(encs);
        close(fd);
        return -1;
    }

    bool found = false;
    uint32_t enc_id = 0;
    for (uint32_t i = 0; i < res.count_connectors && !found; i++) {
        struct drm_mode_get_connector conn;
        memset(&conn, 0, sizeof(conn));
        conn.connector_id = conns[i];
        if (ioctl(fd, DRM_IOCTL_MODE_GETCONNECTOR, &conn) < 0)
            continue;
        if (conn.connection != 1 || conn.count_modes == 0)
            continue;
        struct drm_mode_modeinfo *modes = calloc(conn.count_modes, sizeof(*modes));
        uint32_t *cencs = calloc(conn.count_encoders ? conn.count_encoders : 1, sizeof(uint32_t));
        uint32_t *props = calloc(conn.count_props ? conn.count_props : 1, sizeof(uint32_t));
        uint64_t *pvals = calloc(conn.count_props ? conn.count_props : 1, sizeof(uint64_t));
        conn.modes_ptr = (uint64_t)(uintptr_t)modes;
        conn.encoders_ptr = (uint64_t)(uintptr_t)cencs;
        conn.props_ptr = (uint64_t)(uintptr_t)props;
        conn.prop_values_ptr = (uint64_t)(uintptr_t)pvals;
        if (ioctl(fd, DRM_IOCTL_MODE_GETCONNECTOR, &conn) == 0 && conn.count_modes > 0) {
            g_drm_conn_id = conn.connector_id;
            g_drm_mode = modes[0];
            enc_id = conn.encoder_id ? conn.encoder_id : (conn.count_encoders ? cencs[0] : 0);
            found = true;
        }
        free(modes); free(cencs); free(props); free(pvals);
    }

    if (!found) {
        fprintf(stderr, "drm: no connected display on %s\n", path);
        free(conns); free(crtcs); free(encs);
        close(fd);
        return -1;
    }

    g_drm_crtc_id = res.count_crtcs ? crtcs[0] : 0;
    if (enc_id) {
        struct drm_mode_get_encoder enc;
        memset(&enc, 0, sizeof(enc));
        enc.encoder_id = enc_id;
        if (ioctl(fd, DRM_IOCTL_MODE_GETENCODER, &enc) == 0 && enc.crtc_id)
            g_drm_crtc_id = enc.crtc_id;
    }
    free(conns); free(crtcs); free(encs);

    struct drm_mode_create_dumb creq;
    memset(&creq, 0, sizeof(creq));
    creq.width = g_drm_mode.hdisplay;
    creq.height = g_drm_mode.vdisplay;
    creq.bpp = 32;
    if (ioctl(fd, DRM_IOCTL_MODE_CREATE_DUMB, &creq) < 0) {
        fprintf(stderr, "drm: CREATE_DUMB failed: %s\n", strerror(errno));
        close(fd);
        return -1;
    }
    g_drm_handle = creq.handle;

    struct drm_mode_fb_cmd fbcmd;
    memset(&fbcmd, 0, sizeof(fbcmd));
    fbcmd.width = creq.width;
    fbcmd.height = creq.height;
    fbcmd.pitch = creq.pitch;
    fbcmd.bpp = 32;
    fbcmd.depth = 24;
    fbcmd.handle = creq.handle;
    if (ioctl(fd, DRM_IOCTL_MODE_ADDFB, &fbcmd) < 0) {
        fprintf(stderr, "drm: ADDFB failed: %s\n", strerror(errno));
        goto fail_dumb;
    }
    g_drm_fb_id = fbcmd.fb_id;

    struct drm_mode_map_dumb mreq;
    memset(&mreq, 0, sizeof(mreq));
    mreq.handle = creq.handle;
    if (ioctl(fd, DRM_IOCTL_MODE_MAP_DUMB, &mreq) < 0) {
        fprintf(stderr, "drm: MAP_DUMB failed: %s\n", strerror(errno));
        goto fail_fb;
    }
    g_fb_mem = mmap(NULL, creq.size, PROT_READ | PROT_WRITE, MAP_SHARED, fd, mreq.offset);
    if (g_fb_mem == MAP_FAILED) {
        fprintf(stderr, "drm: mmap failed: %s\n", strerror(errno));
        g_fb_mem = NULL;
        goto fail_fb;
    }
    g_fb_len = creq.size;
    memset(g_fb_mem, 0, g_fb_len);

    struct drm_mode_crtc crtc;
    memset(&crtc, 0, sizeof(crtc));
    crtc.crtc_id = g_drm_crtc_id;
    crtc.fb_id = g_drm_fb_id;
    crtc.set_connectors_ptr = (uint64_t)(uintptr_t)&g_drm_conn_id;
    crtc.count_connectors = 1;
    crtc.mode = g_drm_mode;
    crtc.mode_valid = 1;
    if (ioctl(fd, DRM_IOCTL_MODE_SETCRTC, &crtc) < 0) {
        fprintf(stderr, "drm: SETCRTC failed: %s\n", strerror(errno));
        munmap(g_fb_mem, g_fb_len);
        g_fb_mem = NULL;
        goto fail_fb;
    }

    g_fb_fd = fd;
    g_is_drm = true;
    memset(&g_finfo, 0, sizeof(g_finfo));
    memset(&g_vinfo, 0, sizeof(g_vinfo));
    g_finfo.line_length = creq.pitch;
    g_finfo.smem_len = (uint32_t)creq.size;
    g_vinfo.xres = creq.width;
    g_vinfo.yres = creq.height;
    g_vinfo.bits_per_pixel = 32;
    g_vinfo.red.offset = 16;   g_vinfo.red.length = 8;
    g_vinfo.green.offset = 8;  g_vinfo.green.length = 8;
    g_vinfo.blue.offset = 0;   g_vinfo.blue.length = 8;
    g_fb_native_xrgb8888 = true;
    build_rgb565_lut();

    printf("drm: %s %ux%u@%uHz bpp=32 pitch=%u XRGB8888 conn=%u crtc=%u fb=%u\n",
           path, creq.width, creq.height, g_drm_mode.vrefresh, creq.pitch,
           g_drm_conn_id, g_drm_crtc_id, g_drm_fb_id);
    fflush(stdout);
    drm_flush_full();
    if (pthread_create(&g_drm_thr, NULL, drm_flush_thread, NULL) == 0)
        g_drm_thr_started = true;
    return 0;

fail_fb:
    ioctl(fd, DRM_IOCTL_MODE_RMFB, &g_drm_fb_id);
    g_drm_fb_id = 0;
fail_dumb: {
    struct drm_mode_destroy_dumb dreq = { .handle = g_drm_handle };
    ioctl(fd, DRM_IOCTL_MODE_DESTROY_DUMB, &dreq);
    g_drm_handle = 0;
    close(fd);
    return -1;
}
}

static int fb_init(const char *path) {
    if (!path) {
        if (access("/dev/dri/card0", R_OK | W_OK) == 0)
            return drm_init("/dev/dri/card0");
        path = "/dev/fb0";
        printf("video: /dev/dri/card0 unavailable, falling back to %s\n", path);
        fflush(stdout);
    } else if (strncmp(path, "/dev/dri/", 9) == 0) {
        return drm_init(path);
    }

    g_fb_fd = open(path, O_RDWR);
    if (g_fb_fd < 0) {
        fprintf(stderr, "fb: open %s failed: %s\n", path, strerror(errno));
        return -1;
    }
    if (ioctl(g_fb_fd, FBIOGET_FSCREENINFO, &g_finfo) < 0 ||
        ioctl(g_fb_fd, FBIOGET_VSCREENINFO, &g_vinfo) < 0) {
        fprintf(stderr, "fb: ioctl failed: %s\n", strerror(errno));
        close(g_fb_fd);
        g_fb_fd = -1;
        return -1;
    }
    g_fb_len = g_finfo.smem_len;
    g_fb_mem = mmap(NULL, g_fb_len, PROT_READ | PROT_WRITE, MAP_SHARED, g_fb_fd, 0);
    if (g_fb_mem == MAP_FAILED) {
        fprintf(stderr, "fb: mmap failed: %s\n", strerror(errno));
        g_fb_mem = NULL;
        close(g_fb_fd);
        g_fb_fd = -1;
        return -1;
    }
    g_fb_native_rgb565 = (g_vinfo.bits_per_pixel == 16 &&
                          g_vinfo.red.offset == 11 && g_vinfo.red.length == 5 &&
                          g_vinfo.green.offset == 5 && g_vinfo.green.length == 6 &&
                          g_vinfo.blue.offset == 0 && g_vinfo.blue.length == 5);
    g_fb_native_xrgb8888 = (g_vinfo.bits_per_pixel == 32 &&
                            g_vinfo.red.offset == 16 && g_vinfo.red.length == 8 &&
                            g_vinfo.green.offset == 8 && g_vinfo.green.length == 8 &&
                            g_vinfo.blue.offset == 0 && g_vinfo.blue.length == 8);
    if (g_fb_native_xrgb8888)
        build_rgb565_lut();
    printf("fbdev: %s %ux%u bpp=%u line_length=%u R=%u/%u G=%u/%u B=%u/%u native_rgb565=%d native_xrgb=%d\n",
           path, g_vinfo.xres, g_vinfo.yres, g_vinfo.bits_per_pixel, g_finfo.line_length,
           g_vinfo.red.offset, g_vinfo.red.length,
           g_vinfo.green.offset, g_vinfo.green.length,
           g_vinfo.blue.offset, g_vinfo.blue.length,
           g_fb_native_rgb565, g_fb_native_xrgb8888);
    fflush(stdout);
    fb_clear();
    return 0;
}

static void fb_close(void) {
    if (g_drm_thr_started) {
        pthread_mutex_lock(&g_drm_mtx);
        g_drm_thr_stop = true;
        pthread_cond_signal(&g_drm_cv);
        pthread_mutex_unlock(&g_drm_mtx);
        pthread_join(g_drm_thr, NULL);
        g_drm_thr_started = false;
        g_drm_thr_stop = false;
    }
    if (g_fb_mem) {
        fb_clear();
        if (g_is_drm)
            drm_flush_full();
        munmap(g_fb_mem, g_fb_len);
        g_fb_mem = NULL;
    }
    if (g_is_drm && g_fb_fd >= 0) {
        if (g_drm_fb_id) {
            ioctl(g_fb_fd, DRM_IOCTL_MODE_RMFB, &g_drm_fb_id);
            g_drm_fb_id = 0;
        }
        if (g_drm_handle) {
            struct drm_mode_destroy_dumb dreq = { .handle = g_drm_handle };
            ioctl(g_fb_fd, DRM_IOCTL_MODE_DESTROY_DUMB, &dreq);
            g_drm_handle = 0;
        }
    }
    if (g_fb_fd >= 0) {
        close(g_fb_fd);
        g_fb_fd = -1;
    }
    g_is_drm = false;
}

static void fb_update_hud(void) {
    if (!g_fb_mem || g_vinfo.yres < 16)
        return;
    unsigned bar_h = 12;
    unsigned bar_y = g_vinfo.yres - bar_h;
    uint32_t bg = pack_rgb(16, 20, 28);
    uint32_t fg = pack_rgb(235, 240, 245);
    uint32_t ok_c = pack_rgb(90, 230, 120);
    uint32_t warn_c = pack_rgb(245, 160, 70);

    fb_fill_rect(0, bar_y, g_vinfo.xres, bar_h, bg);

    char left[64];
    snprintf(left, sizeof(left), "%.18s %4.1ffps", g_rom_label, g_disp_fps);
    fb_draw_text(4, bar_y + 2, left, fg, bg);

    char snd[24];
    snprintf(snd, sizeof(snd), "SND:%s", g_audio_ok ? "OK" : "OFF");
    fb_draw_text(184, bar_y + 2, snd, g_audio_ok ? ok_c : warn_c, bg);

    char pad[32];
    snprintf(pad, sizeof(pad), "PAD:%s", g_pad_count > 0 ? "OK" : "NONE");
    fb_draw_text(238, bar_y + 2, pad, g_pad_count > 0 ? ok_c : warn_c, bg);

    char btns[24];
    snprintf(btns, sizeof(btns), "%c%c%c%c%c%c%c%c",
             (g_btn_mask & (1u << RETRO_DEVICE_ID_JOYPAD_UP)) ? 'U' : '.',
             (g_btn_mask & (1u << RETRO_DEVICE_ID_JOYPAD_DOWN)) ? 'D' : '.',
             (g_btn_mask & (1u << RETRO_DEVICE_ID_JOYPAD_LEFT)) ? 'L' : '.',
             (g_btn_mask & (1u << RETRO_DEVICE_ID_JOYPAD_RIGHT)) ? 'R' : '.',
             (g_btn_mask & (1u << RETRO_DEVICE_ID_JOYPAD_B)) ? 'B' : '.',
             (g_btn_mask & (1u << RETRO_DEVICE_ID_JOYPAD_A)) ? 'A' : '.',
             (g_btn_mask & (1u << RETRO_DEVICE_ID_JOYPAD_SELECT)) ? 's' : '.',
             (g_btn_mask & (1u << RETRO_DEVICE_ID_JOYPAD_START)) ? 'S' : '.');
    fb_draw_text(g_vinfo.xres - 54, bar_y + 2, btns, ok_c, bg);
}

static void fb_recompute_scale(unsigned w, unsigned h) {
    unsigned avail_h = g_vinfo.yres > 14 ? g_vinfo.yres - 14 : g_vinfo.yres;
    unsigned avail_w = g_vinfo.xres;
    g_dst_w = avail_w;
    g_dst_h = (unsigned)((uint64_t)h * avail_w / w);
    if (g_dst_h > avail_h) {
        g_dst_h = avail_h;
        g_dst_w = (unsigned)((uint64_t)w * avail_h / h);
    }
    g_dst_x = (avail_w - g_dst_w) / 2;
    g_dst_y = (avail_h - g_dst_h) / 2;
    for (unsigned x = 0; x < g_dst_w && x < 1024; x++)
        g_x_lut[x] = (uint16_t)(x * w / g_dst_w);
    for (unsigned y = 0; y < g_dst_h && y < 1024; y++)
        g_y_lut[y] = (uint16_t)(y * h / g_dst_h);
    g_last_src_w = w;
    g_last_src_h = h;
    fb_clear();
    printf("fbdev: scaling %ux%u -> %ux%u at (%u,%u)\n", w, h, g_dst_w, g_dst_h, g_dst_x, g_dst_y);
    fflush(stdout);
}

static void video_refresh_cb(const void *data, unsigned width, unsigned height, size_t pitch) {
    if (!data || !g_fb_mem || width == 0 || height == 0)
        return;
    if (width != g_last_src_w || height != g_last_src_h)
        fb_recompute_scale(width, height);

    uint64_t tv0 = now_us();
    const uint8_t *src_base = (const uint8_t *)data;
    if (g_pixfmt == RETRO_PIXEL_FORMAT_RGB565 && g_fb_native_rgb565) {
        for (unsigned dy = 0; dy < g_dst_h; dy++) {
            const uint16_t *src = (const uint16_t *)(src_base + (size_t)g_y_lut[dy] * pitch);
            uint16_t *dst = (uint16_t *)(g_fb_mem + (size_t)(g_dst_y + dy) * g_finfo.line_length) + g_dst_x;
            for (unsigned dx = 0; dx < g_dst_w; dx++)
                dst[dx] = src[g_x_lut[dx]];
        }
    } else if (g_pixfmt == RETRO_PIXEL_FORMAT_RGB565 && g_fb_native_xrgb8888) {
        for (unsigned dy = 0; dy < g_dst_h; dy++) {
            const uint16_t *src = (const uint16_t *)(src_base + (size_t)g_y_lut[dy] * pitch);
            uint32_t *dst = (uint32_t *)(g_fb_mem + (size_t)(g_dst_y + dy) * g_finfo.line_length) + g_dst_x;
            for (unsigned dx = 0; dx < g_dst_w; dx++)
                dst[dx] = g_rgb565_lut[src[g_x_lut[dx]]];
        }
    } else {
        for (unsigned dy = 0; dy < g_dst_h; dy++) {
            const uint8_t *row = src_base + (size_t)g_y_lut[dy] * pitch;
            for (unsigned dx = 0; dx < g_dst_w; dx++) {
                unsigned sx = g_x_lut[dx];
                uint8_t r = 0, g = 0, b = 0;
                if (g_pixfmt == RETRO_PIXEL_FORMAT_RGB565) {
                    uint16_t p = ((const uint16_t *)row)[sx];
                    r = (p >> 11) << 3;
                    g = ((p >> 5) & 0x3f) << 2;
                    b = (p & 0x1f) << 3;
                } else if (g_pixfmt == RETRO_PIXEL_FORMAT_XRGB8888) {
                    uint32_t p = ((const uint32_t *)row)[sx];
                    r = (p >> 16) & 0xff;
                    g = (p >> 8) & 0xff;
                    b = p & 0xff;
                } else {
                    uint16_t p = ((const uint16_t *)row)[sx];
                    r = ((p >> 10) & 0x1f) << 3;
                    g = ((p >> 5) & 0x1f) << 3;
                    b = (p & 0x1f) << 3;
                }
                fb_put_px(g_dst_x + dx, g_dst_y + dy, pack_rgb(r, g, b));
            }
        }
    }
    g_t_vid_us += now_us() - tv0;
    g_frames++;
    g_fb_dirty = true;
    if (g_is_drm) {
        drm_schedule_flush();
        g_fb_dirty = false;
    }
}

/* ---- Audio (ALSA) ---- */
static void audio_close(void) {
    if (g_pcm) {
        snd_pcm_drop(g_pcm);
        snd_pcm_close(g_pcm);
        g_pcm = NULL;
    }
    g_audio_ok = false;
}

static int audio_open(void) {
    if (g_audio_disabled)
        return -1;
    audio_close();
    int err = snd_pcm_open(&g_pcm, g_audio_dev, SND_PCM_STREAM_PLAYBACK, 0);
    if (err < 0) {
        fprintf(stderr, "audio: open %s failed: %s\n", g_audio_dev, snd_strerror(err));
        g_pcm = NULL;
        return -1;
    }
    snd_pcm_hw_params_t *hw = NULL;
    snd_pcm_hw_params_alloca(&hw);
    snd_pcm_hw_params_any(g_pcm, hw);
    if ((err = snd_pcm_hw_params_set_access(g_pcm, hw, SND_PCM_ACCESS_RW_INTERLEAVED)) < 0 ||
        (err = snd_pcm_hw_params_set_format(g_pcm, hw, SND_PCM_FORMAT_S16_LE)) < 0 ||
        (err = snd_pcm_hw_params_set_channels(g_pcm, hw, 2)) < 0) {
        fprintf(stderr, "audio: hw format setup failed: %s\n", snd_strerror(err));
        audio_close();
        return -1;
    }
    unsigned rate = g_target_rate;
    int dir = 0;
    if ((err = snd_pcm_hw_params_set_rate_near(g_pcm, hw, &rate, &dir)) < 0) {
        fprintf(stderr, "audio: set rate failed: %s\n", snd_strerror(err));
        audio_close();
        return -1;
    }
    snd_pcm_uframes_t period = 256;
    snd_pcm_uframes_t bufsize = 1536;
    snd_pcm_hw_params_set_period_size_near(g_pcm, hw, &period, &dir);
    snd_pcm_hw_params_set_buffer_size_near(g_pcm, hw, &bufsize);
    if ((err = snd_pcm_hw_params(g_pcm, hw)) < 0) {
        fprintf(stderr, "audio: hw_params commit failed: %s\n", snd_strerror(err));
        audio_close();
        return -1;
    }
    snd_pcm_hw_params_get_period_size(hw, &period, &dir);
    snd_pcm_hw_params_get_buffer_size(hw, &bufsize);
    snd_pcm_prepare(g_pcm);
    g_audio_rate = rate;
    g_audio_ok = true;
    printf("audio: opened %s rate=%u ch=2 fmt=S16_LE period=%lu buffer=%lu\n",
           g_audio_dev, g_audio_rate, (unsigned long)period, (unsigned long)bufsize);
    fflush(stdout);
    return 0;
}

static size_t audio_sample_batch_cb(const int16_t *data, size_t frames) {
    if (!g_pcm || !g_audio_ok || frames == 0)
        return frames;

    const int16_t *out = data;
    size_t out_frames = frames;

    if (fabs(g_core_rate - (double)g_audio_rate) > 10.0) {
        double step = g_core_rate / (double)g_audio_rate;
        size_t n = 0;
        while (g_resamp_phase < (double)frames && n < 8192) {
            size_t idx = (size_t)g_resamp_phase;
            g_resamp_buf[n * 2] = data[idx * 2];
            g_resamp_buf[n * 2 + 1] = data[idx * 2 + 1];
            g_resamp_phase += step;
            n++;
        }
        g_resamp_phase -= (double)frames;
        out = g_resamp_buf;
        out_frames = n;
    }

    uint64_t ta0 = now_us();
    size_t written = 0;
    while (written < out_frames && !g_quit) {
        snd_pcm_sframes_t rc = snd_pcm_writei(g_pcm, out + written * 2, out_frames - written);
        if (rc < 0) {
            if (rc == -EPIPE) {
                static uint64_t last_epipe_ms = 0;
                uint64_t ems = now_ms();
                g_audio_underruns++;
                if (g_audio_underruns <= 5 || (g_audio_underruns % 10) == 0) {
                    fprintf(stderr, "audio: -EPIPE #%llu at frame=%llu dt=%llums written=%zu/%zu\n",
                            (unsigned long long)g_audio_underruns,
                            (unsigned long long)g_frames,
                            (unsigned long long)(last_epipe_ms ? ems - last_epipe_ms : 0),
                            written, out_frames);
                    fflush(stderr);
                }
                last_epipe_ms = ems;
                snd_pcm_prepare(g_pcm);
                continue;
            }
            if (rc == -EINTR)
                continue;
            fprintf(stderr, "audio: write error: %s (disabling until retry)\n", snd_strerror((int)rc));
            audio_close();
            break;
        }
        written += (size_t)rc;
        g_audio_frames += (uint64_t)rc;
    }
    g_t_aud_us += now_us() - ta0;
    return frames;
}

static void audio_sample_cb(int16_t left, int16_t right) {
    int16_t pair[2] = {left, right};
    audio_sample_batch_cb(pair, 1);
}

/* ---- Input (evdev) ---- */
static bool bit_is_set(const unsigned long *bits, unsigned bit) {
    return (bits[bit / (sizeof(unsigned long) * 8)] >> (bit % (sizeof(unsigned long) * 8))) & 1UL;
}

static bool str_contains_ci(const char *hay, const char *needle) {
    size_t nl = strlen(needle);
    for (; *hay; hay++) {
        if (strncasecmp(hay, needle, nl) == 0)
            return true;
    }
    return false;
}

static void input_close_all(void) {
    for (int i = 0; i < g_num_devs; i++) {
        if (g_devs[i].fd >= 0)
            close(g_devs[i].fd);
    }
    g_num_devs = 0;
    g_pad_count = 0;
    strcpy(g_primary_pad, "none");
}

static void input_scan(void) {
    struct stat st;
    if (stat("/dev/input", &st) == 0)
        g_last_input_mtime = st.st_mtim;
    g_input_scanned_once = true;
    DIR *dir = opendir("/dev/input");
    if (!dir)
        return;

    struct dirent *ent;
    while ((ent = readdir(dir)) != NULL && g_num_devs < MAX_EVDEV) {
        if (strncmp(ent->d_name, "event", 5) != 0)
            continue;
        char path[300];
        snprintf(path, sizeof(path), "/dev/input/%s", ent->d_name);

        bool already = false;
        for (int i = 0; i < g_num_devs; i++) {
            if (strcmp(g_devs[i].path, path) == 0) {
                already = true;
                break;
            }
        }
        if (already)
            continue;

        int fd = open(path, O_RDONLY | O_NONBLOCK);
        if (fd < 0)
            continue;

        char name[128] = "unknown";
        ioctl(fd, EVIOCGNAME(sizeof(name)), name);

        /* Skip obvious non-gamepad devices */
        if (str_contains_ci(name, "Touch") || str_contains_ci(name, "Mouse") ||
            str_contains_ci(name, "Consumer") || str_contains_ci(name, "System Control")) {
            close(fd);
            continue;
        }

        unsigned long evbits[(EV_MAX + 64) / 64] = {0};
        unsigned long keybits[(KEY_MAX + 64) / 64] = {0};
        unsigned long absbits[(ABS_MAX + 64) / 64] = {0};
        ioctl(fd, EVIOCGBIT(0, sizeof(evbits)), evbits);
        if (bit_is_set(evbits, EV_KEY))
            ioctl(fd, EVIOCGBIT(EV_KEY, sizeof(keybits)), keybits);
        if (bit_is_set(evbits, EV_ABS))
            ioctl(fd, EVIOCGBIT(EV_ABS, sizeof(absbits)), absbits);

        bool has_gp_btn = bit_is_set(keybits, BTN_GAMEPAD) || bit_is_set(keybits, BTN_SOUTH) ||
                          bit_is_set(keybits, BTN_TRIGGER) || bit_is_set(keybits, BTN_A);
        bool has_xy_abs = bit_is_set(absbits, ABS_X) && bit_is_set(absbits, ABS_Y);
        bool has_hat = bit_is_set(absbits, ABS_HAT0X) && bit_is_set(absbits, ABS_HAT0Y);
        bool name_hint = str_contains_ci(name, "BEITONG") || str_contains_ci(name, "BETOP") ||
                         str_contains_ci(name, "Xbox") || str_contains_ci(name, "X-Box") ||
                         str_contains_ci(name, "Gamepad") || str_contains_ci(name, "Controller") ||
                         str_contains_ci(name, "Pro Controller");
        bool is_gp = has_gp_btn || (name_hint && (has_xy_abs || has_hat));
        bool is_kbd = !is_gp && bit_is_set(keybits, KEY_UP) && bit_is_set(keybits, KEY_DOWN) &&
                      bit_is_set(keybits, KEY_ENTER);

        if (!is_gp && !is_kbd) {
            close(fd);
            continue;
        }

        input_dev_t *d = &g_devs[g_num_devs++];
        memset(d, 0, sizeof(*d));
        d->fd = fd;
        snprintf(d->path, sizeof(d->path), "%s", path);
        snprintf(d->name, sizeof(d->name), "%s", name);
        d->is_gamepad = is_gp;
        d->is_kbd = is_kbd;

        struct input_id iid = {0};
        ioctl(fd, EVIOCGID, &iid);

        int btn_cnt = 0;
        for (int b = BTN_JOYSTICK; b <= BTN_THUMBR; b++) {
            if (bit_is_set(keybits, (unsigned)b))
                btn_cnt++;
        }
        if (has_xy_abs) {
            if (ioctl(fd, EVIOCGABS(ABS_X), &d->abs_x) == 0)
                d->has_abs_x = true;
            if (ioctl(fd, EVIOCGABS(ABS_Y), &d->abs_y) == 0)
                d->has_abs_y = true;
        }

        printf("input: opened %s (%s) vid=%04x pid=%04x type=%s btns=%d abs_xy=%d hat=%d\n",
               d->path, d->name, iid.vendor, iid.product,
               is_gp ? "GAMEPAD" : "KEYBOARD", btn_cnt, has_xy_abs, has_hat);
        if (is_gp) {
            g_pad_count++;
            snprintf(g_primary_pad, sizeof(g_primary_pad), "%.63s", d->name);
            if (d->has_abs_x && d->has_abs_y) {
                printf("input:   ABS_X=[%d..%d] ABS_Y=[%d..%d]\n",
                       d->abs_x.minimum, d->abs_x.maximum,
                       d->abs_y.minimum, d->abs_y.maximum);
            }
        }
        fflush(stdout);
    }
    closedir(dir);
}

static void update_btn(uint32_t *mask, unsigned id, int pressed) {
    if (pressed)
        *mask |= (1u << id);
    else
        *mask &= ~(1u << id);
}

static void input_poll_cb(void) {
    uint64_t t = now_ms();
    if (t - g_last_scan_ms >= 1000) {
        g_last_scan_ms = t;
        struct stat st;
        if (!g_input_scanned_once ||
            (stat("/dev/input", &st) == 0 &&
             (st.st_mtim.tv_sec != g_last_input_mtime.tv_sec ||
              st.st_mtim.tv_nsec != g_last_input_mtime.tv_nsec))) {
            if (stat("/dev/input", &st) == 0)
                g_last_input_mtime = st.st_mtim;
            g_input_scanned_once = true;
            input_scan();
        }
    }

    for (int i = 0; i < g_num_devs; ) {
        input_dev_t *d = &g_devs[i];
        struct input_event ev;
        bool dead = false;
        while (1) {
            ssize_t n = read(d->fd, &ev, sizeof(ev));
            if (n < 0) {
                if (errno == EAGAIN || errno == EWOULDBLOCK)
                    break;
                dead = true;
                break;
            }
            if (n != (ssize_t)sizeof(ev))
                break;

            if (d->is_gamepad) {
                if (ev.type == EV_ABS) {
                    if (ev.code == ABS_HAT0X) {
                        g_dpad_hat &= ~(uint8_t)0x0c;
                        if (ev.value < 0) g_dpad_hat |= 0x04;
                        else if (ev.value > 0) g_dpad_hat |= 0x08;
                    } else if (ev.code == ABS_HAT0Y) {
                        g_dpad_hat &= ~(uint8_t)0x03;
                        if (ev.value < 0) g_dpad_hat |= 0x01;
                        else if (ev.value > 0) g_dpad_hat |= 0x02;
                    } else if (ev.code == ABS_X && d->has_abs_x) {
                        int range = d->abs_x.maximum - d->abs_x.minimum;
                        int mid = (d->abs_x.maximum + d->abs_x.minimum) / 2;
                        int dz = range > 0 ? (range * 22) / 200 : 7000;
                        g_dpad_stick &= ~(uint8_t)0x0c;
                        if (ev.value < mid - dz) g_dpad_stick |= 0x04;
                        else if (ev.value > mid + dz) g_dpad_stick |= 0x08;
                    } else if (ev.code == ABS_Y && d->has_abs_y) {
                        int range = d->abs_y.maximum - d->abs_y.minimum;
                        int mid = (d->abs_y.maximum + d->abs_y.minimum) / 2;
                        int dz = range > 0 ? (range * 22) / 200 : 7000;
                        g_dpad_stick &= ~(uint8_t)0x03;
                        if (ev.value < mid - dz) g_dpad_stick |= 0x01;
                        else if (ev.value > mid + dz) g_dpad_stick |= 0x02;
                    }
                } else if (ev.type == EV_KEY) {
                    int p = ev.value != 0;
                    switch (ev.code) {
                        /* US / Xbox label layout: A=Jump, B=Run/Shoot, X=Turbo B, Y=Turbo A */
                        case BTN_A:
                        case BTN_TRIGGER:
                            update_btn(&g_btn_pad, RETRO_DEVICE_ID_JOYPAD_A, p); break;
                        case BTN_B:
                        case BTN_THUMB:
                            update_btn(&g_btn_pad, RETRO_DEVICE_ID_JOYPAD_B, p); break;
                        case BTN_X:
                            if (p && !g_turbo_b) g_turbo_b_cnt = 0;
                            g_turbo_b = (p != 0);
                            break;
                        case BTN_Y:
                            if (p && !g_turbo_a) g_turbo_a_cnt = 0;
                            g_turbo_a = (p != 0);
                            break;
                        case BTN_SELECT:
                        case BTN_MODE:
                            update_btn(&g_btn_pad, RETRO_DEVICE_ID_JOYPAD_SELECT, p); break;
                        case BTN_START:
                            update_btn(&g_btn_pad, RETRO_DEVICE_ID_JOYPAD_START, p); break;
                        case BTN_TL:
                            update_btn(&g_btn_pad, RETRO_DEVICE_ID_JOYPAD_L, p); break;
                        case BTN_TR:
                            update_btn(&g_btn_pad, RETRO_DEVICE_ID_JOYPAD_R, p); break;
                        case BTN_DPAD_UP:
                            if (p) g_dpad_btn |= 0x01; else g_dpad_btn &= ~0x01; break;
                        case BTN_DPAD_DOWN:
                            if (p) g_dpad_btn |= 0x02; else g_dpad_btn &= ~0x02; break;
                        case BTN_DPAD_LEFT:
                            if (p) g_dpad_btn |= 0x04; else g_dpad_btn &= ~0x04; break;
                        case BTN_DPAD_RIGHT:
                            if (p) g_dpad_btn |= 0x08; else g_dpad_btn &= ~0x08; break;
                        default: break;
                    }
                }
            } else if (d->is_kbd && ev.type == EV_KEY) {
                int p = ev.value != 0;
                switch (ev.code) {
                    case KEY_UP:    if (p) g_dpad_kbd |= 0x01; else g_dpad_kbd &= ~0x01; break;
                    case KEY_DOWN:  if (p) g_dpad_kbd |= 0x02; else g_dpad_kbd &= ~0x02; break;
                    case KEY_LEFT:  if (p) g_dpad_kbd |= 0x04; else g_dpad_kbd &= ~0x04; break;
                    case KEY_RIGHT: if (p) g_dpad_kbd |= 0x08; else g_dpad_kbd &= ~0x08; break;
                    case KEY_Z:     update_btn(&g_btn_kbd, RETRO_DEVICE_ID_JOYPAD_B, p); break;
                    case KEY_X:     update_btn(&g_btn_kbd, RETRO_DEVICE_ID_JOYPAD_A, p); break;
                    case KEY_SPACE:
                    case KEY_RIGHTSHIFT: update_btn(&g_btn_kbd, RETRO_DEVICE_ID_JOYPAD_SELECT, p); break;
                    case KEY_ENTER: update_btn(&g_btn_kbd, RETRO_DEVICE_ID_JOYPAD_START, p); break;
                    case KEY_N:     if (p) g_next_rom = 1; break;
                    case KEY_R:     if (p) g_reset_rom = 1; break;
                    case KEY_ESC:
                    case KEY_Q:     if (p) g_quit = 1; break;
                    default: break;
                }
            }
        }
        if (dead) {
            printf("input: disconnected %s (%s)\n", d->path, d->name);
            fflush(stdout);
            bool was_gp = d->is_gamepad;
            close(d->fd);
            g_devs[i] = g_devs[--g_num_devs];
            if (was_gp) {
                g_pad_count = 0;
                strcpy(g_primary_pad, "none");
                for (int j = 0; j < g_num_devs; j++) {
                    if (g_devs[j].is_gamepad) {
                        g_pad_count++;
                        snprintf(g_primary_pad, sizeof(g_primary_pad), "%.63s", g_devs[j].name);
                    }
                }
                g_btn_pad = 0;
                g_turbo_a = g_turbo_b = false;
                g_turbo_a_cnt = g_turbo_b_cnt = 0;
                g_dpad_hat = g_dpad_btn = g_dpad_stick = 0;
            }
            continue;
        }
        i++;
    }

    uint8_t dpad = g_dpad_hat | g_dpad_btn | g_dpad_stick | g_dpad_kbd;
    uint32_t m = g_btn_pad | g_btn_kbd;
    /* Turbo fire: 3 frames ON, 3 frames OFF (~10 Hz at 60 fps), immediate hit on press */
    if (g_turbo_a) {
        if ((g_turbo_a_cnt % 6) < 3)
            m |= (1u << RETRO_DEVICE_ID_JOYPAD_A);
        g_turbo_a_cnt++;
    }
    if (g_turbo_b) {
        if ((g_turbo_b_cnt % 6) < 3)
            m |= (1u << RETRO_DEVICE_ID_JOYPAD_B);
        g_turbo_b_cnt++;
    }
    update_btn(&m, RETRO_DEVICE_ID_JOYPAD_UP, dpad & 0x01);
    update_btn(&m, RETRO_DEVICE_ID_JOYPAD_DOWN, dpad & 0x02);
    update_btn(&m, RETRO_DEVICE_ID_JOYPAD_LEFT, dpad & 0x04);
    update_btn(&m, RETRO_DEVICE_ID_JOYPAD_RIGHT, dpad & 0x08);
    g_btn_mask = m;

    /* Hold L+R for 500ms to cycle ROMs when multiple ROMs are supplied */
    if ((m & (1u << RETRO_DEVICE_ID_JOYPAD_L)) && (m & (1u << RETRO_DEVICE_ID_JOYPAD_R))) {
        if (g_lr_hold_start_ms == 0)
            g_lr_hold_start_ms = t;
        else if (!g_lr_fired && t - g_lr_hold_start_ms > 500) {
            g_next_rom = 1;
            g_lr_fired = true;
        }
    } else {
        g_lr_hold_start_ms = 0;
        g_lr_fired = false;
    }

    /* Hold SELECT+START for 500ms to reset current game */
    if ((m & (1u << RETRO_DEVICE_ID_JOYPAD_SELECT)) && (m & (1u << RETRO_DEVICE_ID_JOYPAD_START))) {
        if (g_ss_hold_start_ms == 0)
            g_ss_hold_start_ms = t;
        else if (!g_ss_fired && t - g_ss_hold_start_ms > 500) {
            g_reset_rom = 1;
            g_ss_fired = true;
        }
    } else {
        g_ss_hold_start_ms = 0;
        g_ss_fired = false;
    }
}

static int16_t input_state_cb(unsigned port, unsigned device, unsigned index, unsigned id) {
    (void)index;
    if (port != 0 || device != RETRO_DEVICE_JOYPAD)
        return 0;
    if (id == RETRO_DEVICE_ID_JOYPAD_MASK)
        return (int16_t)(g_btn_mask & 0xffff);
    return (g_btn_mask & (1u << id)) ? 1 : 0;
}

/* ---- Libretro environment ---- */
static bool environ_cb(unsigned cmd, void *data) {
    switch (cmd) {
        case RETRO_ENVIRONMENT_GET_LOG_INTERFACE: {
            struct retro_log_callback *cb = (struct retro_log_callback *)data;
            cb->log = retro_log_cb;
            return true;
        }
        case RETRO_ENVIRONMENT_SET_PIXEL_FORMAT: {
            enum retro_pixel_format fmt = *(const enum retro_pixel_format *)data;
            if (fmt == RETRO_PIXEL_FORMAT_RGB565 || fmt == RETRO_PIXEL_FORMAT_XRGB8888 ||
                fmt == RETRO_PIXEL_FORMAT_0RGB1555) {
                g_pixfmt = fmt;
                printf("core: pixel_format=%d\n", (int)fmt);
                fflush(stdout);
                return true;
            }
            return false;
        }
        case RETRO_ENVIRONMENT_GET_CAN_DUPE:
            *(bool *)data = true;
            return true;
        case RETRO_ENVIRONMENT_GET_INPUT_BITMASKS:
            return true;
        case RETRO_ENVIRONMENT_GET_TARGET_SAMPLE_RATE:
            *(unsigned *)data = g_target_rate;
            return true;
        case RETRO_ENVIRONMENT_GET_SYSTEM_DIRECTORY:
        case RETRO_ENVIRONMENT_GET_SAVE_DIRECTORY:
            *(const char **)data = "/tmp/emu";
            return true;
        case RETRO_ENVIRONMENT_GET_VARIABLE:
            return false;
        case RETRO_ENVIRONMENT_GET_VARIABLE_UPDATE:
            *(bool *)data = false;
            return true;
        case RETRO_ENVIRONMENT_SET_VARIABLES:
        case RETRO_ENVIRONMENT_SET_SUPPORT_NO_GAME:
        case RETRO_ENVIRONMENT_SET_PERFORMANCE_LEVEL:
        case RETRO_ENVIRONMENT_SET_CONTROLLER_INFO:
        case RETRO_ENVIRONMENT_SET_CONTENT_INFO_OVERRIDE:
        case RETRO_ENVIRONMENT_SET_INPUT_DESCRIPTORS:
        case RETRO_ENVIRONMENT_SET_SUPPORT_ACHIEVEMENTS:
        case RETRO_ENVIRONMENT_SET_CORE_OPTIONS_DISPLAY:
        case RETRO_ENVIRONMENT_SET_MESSAGE:
        case RETRO_ENVIRONMENT_SET_MESSAGE_EXT:
            return true;
        default:
            return false;
    }
}

static bool load_rom(const char *path, uint8_t **out_buf) {
    FILE *f = fopen(path, "rb");
    if (!f) {
        fprintf(stderr, "rom: open %s failed: %s\n", path, strerror(errno));
        return false;
    }
    fseek(f, 0, SEEK_END);
    long sz = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (sz <= 0) {
        fclose(f);
        return false;
    }
    uint8_t *buf = malloc((size_t)sz);
    if (!buf || fread(buf, 1, (size_t)sz, f) != (size_t)sz) {
        free(buf);
        fclose(f);
        return false;
    }
    fclose(f);

    const char *base = strrchr(path, '/');
    g_rom_label = base ? base + 1 : path;

    struct retro_game_info info;
    memset(&info, 0, sizeof(info));
    info.path = path;
    info.data = buf;
    info.size = (size_t)sz;
    if (!retro_load_game(&info)) {
        fprintf(stderr, "rom: retro_load_game failed for %s\n", path);
        free(buf);
        return false;
    }
    *out_buf = buf;

    struct retro_system_av_info av;
    retro_get_system_av_info(&av);
    g_core_fps = av.timing.fps > 1.0 ? av.timing.fps : 60.0988;
    g_core_rate = av.timing.sample_rate > 1000.0 ? av.timing.sample_rate : 48000.0;
    printf("rom: loaded %s (%ld bytes) core=%ux%u fps=%.3f rate=%.1f\n",
           g_rom_label, sz, av.geometry.base_width, av.geometry.base_height,
           g_core_fps, g_core_rate);
    fflush(stdout);
    g_last_src_w = g_last_src_h = 0;
    return true;
}

int main(int argc, char **argv) {
    const char *disp_dev = NULL;
    const char *roms[16];
    int num_roms = 0;
    uint64_t max_frames = 0;

    for (int i = 1; i < argc; i++) {
        if ((strcmp(argv[i], "--dev") == 0 || strcmp(argv[i], "--fb") == 0) && i + 1 < argc)
            disp_dev = argv[++i];
        else if (strcmp(argv[i], "--audio") == 0 && i + 1 < argc)
            g_audio_dev = argv[++i];
        else if (strcmp(argv[i], "--no-audio") == 0)
            g_audio_disabled = true;
        else if (strcmp(argv[i], "--frames") == 0 && i + 1 < argc)
            max_frames = strtoull(argv[++i], NULL, 10);
        else if (num_roms < 16)
            roms[num_roms++] = argv[i];
    }

    if (num_roms == 0) {
        fprintf(stderr, "usage: %s [--dev /dev/dri/card0|/dev/fb0] [--audio hw:1,0|--no-audio] [--frames N] <rom.nes> [rom2.nes ...]\n", argv[0]);
        return 1;
    }

    signal(SIGINT, on_sig);
    signal(SIGTERM, on_sig);
    signal(SIGUSR1, on_sig);
    signal(SIGUSR2, on_sig);

    if (fb_init(disp_dev) < 0)
        return 1;

    if (!g_audio_disabled) {
        if (audio_open() < 0) {
            usleep(200000);
            audio_open();
        }
    }

    input_scan();

    retro_set_environment(environ_cb);
    retro_set_video_refresh(video_refresh_cb);
    retro_set_audio_sample(audio_sample_cb);
    retro_set_audio_sample_batch(audio_sample_batch_cb);
    retro_set_input_poll(input_poll_cb);
    retro_set_input_state(input_state_cb);

    struct retro_system_info sysinfo;
    memset(&sysinfo, 0, sizeof(sysinfo));
    retro_get_system_info(&sysinfo);
    printf("core: %s %s (ext=%s)\n", sysinfo.library_name, sysinfo.library_version, sysinfo.valid_extensions);
    fflush(stdout);

    retro_init();

    int cur_rom = 0;
    uint8_t *rom_buf = NULL;
    if (!load_rom(roms[cur_rom], &rom_buf)) {
        retro_deinit();
        audio_close();
        input_close_all();
        fb_close();
        return 1;
    }

    uint64_t frame_period_us = (uint64_t)(1000000.0 / g_core_fps);
    uint64_t next_us = now_us();
    uint64_t stat_t0_us = next_us;
    uint64_t stat_f0 = 0;
    uint64_t last_hud_ms = 0;

    while (!g_quit) {
        if (g_reset_rom) {
            g_reset_rom = 0;
            retro_reset();
            printf("rom: reset %s\n", g_rom_label);
            fflush(stdout);
        }

        if (g_next_rom && num_roms > 1) {
            g_next_rom = 0;
            retro_unload_game();
            free(rom_buf);
            rom_buf = NULL;
            cur_rom = (cur_rom + 1) % num_roms;
            if (!load_rom(roms[cur_rom], &rom_buf))
                break;
            frame_period_us = (uint64_t)(1000000.0 / g_core_fps);
            next_us = now_us();
        } else if (g_next_rom) {
            g_next_rom = 0;
        }

        if (!g_audio_ok && !g_audio_disabled) {
            uint64_t tm = now_ms();
            if (tm - g_last_audio_retry_ms >= 5000) {
                g_last_audio_retry_ms = tm;
                audio_open();
            }
        }

        uint64_t te0 = now_us();
        retro_run();
        g_t_emu_us += now_us() - te0;
        g_stat_frames_acc++;

        uint64_t tm = now_ms();
        if (tm - last_hud_ms >= 200) {
            last_hud_ms = tm;
            fb_update_hud();
        }

        uint64_t cur_us = now_us();
        if (cur_us - stat_t0_us >= 5000000ULL) {
            double dt = (double)(cur_us - stat_t0_us) / 1000000.0;
            g_disp_fps = (double)(g_frames - stat_f0) / dt;
            double nf = g_stat_frames_acc ? (double)g_stat_frames_acc : 1.0;
            double nd = g_dirty_calls ? (double)g_dirty_calls : 1.0;
            printf("stats: fps=%.2f frames=%llu audio=%s audio_frames=%llu underruns=%llu pad=%s btns=0x%04x rom=%.32s [emu=%.2fms vid=%.2fms aud=%.2fms dirty=%.2fms]\n",
                   g_disp_fps, (unsigned long long)g_frames,
                   g_audio_ok ? "OK" : "OFF",
                   (unsigned long long)g_audio_frames,
                   (unsigned long long)g_audio_underruns,
                   g_primary_pad, g_btn_mask, g_rom_label,
                   (g_t_emu_us / nf) / 1000.0,
                   (g_t_vid_us / nf) / 1000.0,
                   (g_t_aud_us / nf) / 1000.0,
                   (g_t_dirty_us / nd) / 1000.0);
            fflush(stdout);
            g_t_emu_us = g_t_vid_us = g_t_aud_us = g_t_dirty_us = 0;
            g_stat_frames_acc = g_dirty_calls = 0;
            stat_t0_us = cur_us;
            stat_f0 = g_frames;
        }

        if (max_frames && g_frames >= max_frames)
            break;

        /* Audio hardware clock paces execution when active; monotonic fallback otherwise */
        if (g_audio_ok) {
            next_us = now_us();
        } else {
            next_us += frame_period_us;
            cur_us = now_us();
            if (next_us > cur_us + 500) {
                struct timespec ts;
                ts.tv_sec = (time_t)(next_us / 1000000ULL);
                ts.tv_nsec = (long)((next_us % 1000000ULL) * 1000ULL);
                clock_nanosleep(CLOCK_MONOTONIC, TIMER_ABSTIME, &ts, NULL);
            } else if (cur_us > next_us + 50000) {
                next_us = cur_us;
            }
        }
    }

    printf("exit: frames=%llu audio_frames=%llu underruns=%llu\n",
           (unsigned long long)g_frames, (unsigned long long)g_audio_frames,
           (unsigned long long)g_audio_underruns);
    fflush(stdout);

    retro_unload_game();
    free(rom_buf);
    retro_deinit();
    audio_close();
    input_close_all();
    fb_close();
    return 0;
}
