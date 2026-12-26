// Copyright (c) 2026 Y4ll - Licencia MIT. Parte de McSkin, adaptado de McStore: https://github.com/Y4ll/Store-Mods-Ps4
#pragma once
#include <stdint.h>
#include <stddef.h>
#include <stdio.h>

#define SCREEN_W 1920
#define SCREEN_H 1080

enum {
    BTN_UP = 1 << 0,
    BTN_DOWN = 1 << 1,
    BTN_LEFT = 1 << 2,
    BTN_RIGHT = 1 << 3,
    BTN_CROSS = 1 << 4,
    BTN_CIRCLE = 1 << 5,
    BTN_SQUARE = 1 << 6,
    BTN_TRIANGLE = 1 << 7,
    BTN_L1 = 1 << 8,
    BTN_R1 = 1 << 9,
    BTN_OPTIONS = 1 << 10,
    BTN_R2 = 1 << 11,
    BTN_L2 = 1 << 12,
    BTN_L3 = 1 << 13,
    BTN_R3 = 1 << 14,
    BTN_TOUCH = 1 << 15,
};

bool plat_init();
uint32_t plat_buttons();          // botones mantenidos ahora mismo
uint32_t *plat_framebuffer();     // buffer de dibujo actual, SCREEN_W*SCREEN_H, 0x80RRGGBB
void plat_present();              // muestra el buffer y espera al vsync
void plat_sleep_ms(int ms);
uint64_t plat_ms();
const char *plat_data_dir();      // /data/mcskin
const char *plat_apptmp_dir();    // carpeta donde Minecraft monta sus datos mientras esta abierto (/app_tmp)
int plat_jb_status();             // 0 = ok
// HTTPS GET: a memoria (out_buf, hasta max_len) o a archivo (fp). Devuelve 200, otro codigo HTTP o -1 (texto en err).
typedef bool (*PlatProgressCb)(long done, long total, void *ctx);
int plat_https_get(const char *url, char **out_buf, long *out_len, long max_len,
                   FILE *fp, PlatProgressCb cb, void *ctx, char *err, size_t errcap);
bool plat_stat(const char *path, bool *isDir, long *size);
typedef void (*PlatDirCb)(const char *name, void *ctx);
bool plat_listdir(const char *path, PlatDirCb cb, void *ctx);
