// Copyright (c) 2026 Y4ll - Licencia MIT. Parte de McSkin, adaptado de McStore: https://github.com/Y4ll/Store-Mods-Ps4
#include "platform.h"

#include <orbis/libkernel.h>
#include <orbis/VideoOut.h>
#include <orbis/Pad.h>
#include <orbis/UserService.h>
#include <stdlib.h>
#include <string.h>

#ifndef ORBIS_PAD_BUTTON_R3
#define ORBIS_PAD_BUTTON_R3 0x00000004
#endif
#ifndef ORBIS_PAD_BUTTON_TOUCH_PAD
#define ORBIS_PAD_BUTTON_TOUCH_PAD 0x00100000
#endif

static int g_video = -1;
static OrbisKernelEqueue g_eq;
static uint32_t *g_fb[2];
static int g_cur = 0;
static int g_frame = 0;
static int g_pad = -1;

// Salir del sandbox de la app para poder leer /app_tmp (donde Minecraft monta sus datos).
// Mismo metodo que Homebrew Store (LightningMods/PS4-Store, GPLv3): se carga Media/jb.prx y se llama jailbreak_me().
static int g_jb = -100;
static void jailbreak_try() {
    int m = sceKernelLoadStartModule("/app0/Media/jb.prx", 0, NULL, 0, 0, 0);
    if (m < 0) { g_jb = m; return; }
    int (*fn)(void) = NULL;
    if (sceKernelDlsym(m, "jailbreak_me", (void **)&fn) < 0 || !fn) { g_jb = -101; return; }
    g_jb = fn();
}
int plat_jb_status() { return g_jb; }

bool plat_init() {
    jailbreak_try();  // si falla no es fatal: la app sigue, pero no podra instalar en Minecraft
    g_video = sceVideoOutOpen(ORBIS_VIDEO_USER_MAIN, ORBIS_VIDEO_OUT_BUS_MAIN, 0, 0);
    if (g_video < 0) return false;

    if (sceKernelCreateEqueue(&g_eq, "mcskin flip") < 0) return false;
    sceVideoOutAddFlipEvent(g_eq, g_video, 0);

    // Memoria de video: 2 buffers de 1920x1080x4 (~16,6 MB) dentro de 32 MB alineados a 2 MB.
    const size_t fbSize = (size_t)SCREEN_W * SCREEN_H * 4;
    const size_t total = 0x2000000;
    const size_t align = 0x200000;
    off_t off = 0;
    if (sceKernelAllocateDirectMemory(0, sceKernelGetDirectMemorySize(), total, align, 3, &off) < 0) return false;
    void *mem = NULL;
    if (sceKernelMapDirectMemory(&mem, total, 0x33, 0, off, align) < 0) return false;

    g_fb[0] = (uint32_t *)mem;
    g_fb[1] = (uint32_t *)((char *)mem + fbSize);

    OrbisVideoOutBufferAttribute attr;
    sceVideoOutSetBufferAttribute(&attr, 0x80000000, 1, 0, SCREEN_W, SCREEN_H, SCREEN_W);
    void *addrs[2] = {g_fb[0], g_fb[1]};
    if (sceVideoOutRegisterBuffers(g_video, 0, addrs, 2, &attr) != 0) return false;
    sceVideoOutSetFlipRate(g_video, 0);

    // Mando del usuario principal.
    if (scePadInit() != 0) return false;
    OrbisUserServiceInitializeParams p;
    p.priority = ORBIS_KERNEL_PRIO_FIFO_LOWEST;
    sceUserServiceInitialize(&p);
    int32_t uid = 0;
    sceUserServiceGetInitialUser(&uid);
    g_pad = scePadOpen(uid, 0, 0, NULL);
    return g_pad >= 0;
}

uint32_t plat_buttons() {
    OrbisPadData d;
    if (g_pad < 0 || scePadReadState(g_pad, &d) != 0) return 0;
    uint32_t b = d.buttons, m = 0;
    if (b & ORBIS_PAD_BUTTON_UP) m |= BTN_UP;
    if (b & ORBIS_PAD_BUTTON_DOWN) m |= BTN_DOWN;
    if (b & ORBIS_PAD_BUTTON_LEFT) m |= BTN_LEFT;
    if (b & ORBIS_PAD_BUTTON_RIGHT) m |= BTN_RIGHT;
    if (b & ORBIS_PAD_BUTTON_CROSS) m |= BTN_CROSS;
    if (b & ORBIS_PAD_BUTTON_CIRCLE) m |= BTN_CIRCLE;
    if (b & ORBIS_PAD_BUTTON_SQUARE) m |= BTN_SQUARE;
    if (b & ORBIS_PAD_BUTTON_TRIANGLE) m |= BTN_TRIANGLE;
    if (b & ORBIS_PAD_BUTTON_L1) m |= BTN_L1;
    if (b & ORBIS_PAD_BUTTON_R1) m |= BTN_R1;
    if (b & ORBIS_PAD_BUTTON_OPTIONS) m |= BTN_OPTIONS;
    if (b & ORBIS_PAD_BUTTON_R2) m |= BTN_R2;
    if (b & ORBIS_PAD_BUTTON_L2) m |= BTN_L2;
    if (b & ORBIS_PAD_BUTTON_L3) m |= BTN_L3;
    if (b & ORBIS_PAD_BUTTON_R3) m |= BTN_R3;
    if (b & ORBIS_PAD_BUTTON_TOUCH_PAD) m |= BTN_TOUCH;
    // stick izquierdo como cruceta (zona muerta amplia para que no se mueva solo)
    if (d.leftStick.y < 50) m |= BTN_UP;
    if (d.leftStick.y > 205) m |= BTN_DOWN;
    if (d.leftStick.x < 50) m |= BTN_LEFT;
    if (d.leftStick.x > 205) m |= BTN_RIGHT;
    return m;
}

uint32_t *plat_framebuffer() { return g_fb[g_cur]; }

void plat_present() {
    sceVideoOutSubmitFlip(g_video, g_cur, ORBIS_VIDEO_OUT_FLIP_VSYNC, g_frame);
    for (;;) {
        OrbisVideoOutFlipStatus st;
        sceVideoOutGetFlipStatus(g_video, &st);
        if (st.flipArg == g_frame) break;
        OrbisKernelEvent evt;
        int count;
        if (sceKernelWaitEqueue(g_eq, &evt, 1, &count, 0) != 0) break;
    }
    g_frame++;
    g_cur ^= 1;
}

void plat_sleep_ms(int ms) { sceKernelUsleep((uint32_t)ms * 1000u); }
uint64_t plat_ms() { return sceKernelGetProcessTime() / 1000u; }
const char *plat_data_dir() { return "/data/mcskin"; }
const char *plat_apptmp_dir() { return "/app_tmp"; }

bool plat_stat(const char *path, bool *isDir, long *size) {
    OrbisKernelStat st;
    if (sceKernelStat(path, &st) < 0) return false;
    *isDir = (st.st_mode & 0170000) == 0040000;
    *size = (long)st.st_size;
    return true;
}

// Listado de carpetas con las llamadas del kernel (la PS4 es FreeBSD 9: struct dirent antigua).
bool plat_listdir(const char *path, PlatDirCb cb, void *ctx) {
    int fd = sceKernelOpen(path, 0x00020000 /* O_RDONLY | O_DIRECTORY */, 0);
    if (fd < 0) return false;
    char *buf = (char *)malloc(8192);
    if (!buf) { sceKernelClose(fd); return false; }
    for (;;) {
        int n = sceKernelGetdents(fd, buf, 8192);
        if (n <= 0) break;
        int off = 0;
        while (off + 8 <= n) {
            // d_fileno (4) | d_reclen (2) | d_type (1) | d_namlen (1) | d_name
            unsigned short reclen = *(unsigned short *)(buf + off + 4);
            unsigned char namlen = *(unsigned char *)(buf + off + 7);
            if (reclen < 8) break;
            char name[256];
            if (namlen > 255) namlen = 255;
            memcpy(name, buf + off + 8, namlen);
            name[namlen] = 0;
            if (strcmp(name, ".") && strcmp(name, "..")) cb(name, ctx);
            off += reclen;
        }
    }
    free(buf);
    sceKernelClose(fd);
    return true;
}

