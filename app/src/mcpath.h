// Copyright (c) 2026 Y4ll - Licencia MIT. Parte de McSkin, adaptado de McStore: https://github.com/Y4ll/Store-Mods-Ps4
// Deteccion de la carpeta com.mojang (solo existe mientras Minecraft esta abierto).
#pragma once
#include <stdio.h>
#include <string.h>
#include "platform.h"

static const char *const MC_CUSA_LIST[] = {
    "CUSA00744",  // America (US / LATAM)
    "CUSA00265",  // Europa / Asia
    "CUSA00283",  // Japon
};
#define MC_CUSA_COUNT ((int)(sizeof(MC_CUSA_LIST) / sizeof(MC_CUSA_LIST[0])))

static bool mc_is_dir(const char *p) {
    bool d = false;
    long sz = 0;
    return plat_stat(p, &d, &sz) && d;
}
static bool mc_exists(const char *p) {
    bool d = false;
    long sz = 0;
    return plat_stat(p, &d, &sz);
}
// Tamano real leyendo con stdio: en la PS4 el st_size de plat_stat devuelve valores falsos (ej. 8 bytes).
static long mc_file_size(const char *p) {
    FILE *f = fopen(p, "rb");
    if (f) {
        long sz = -1;
        if (fseek(f, 0, SEEK_END) == 0) sz = ftell(f);
        fclose(f);
        if (sz >= 0) return sz;
    }
    bool d = false;
    long sz = 0;
    return plat_stat(p, &d, &sz) ? sz : -1;
}

// ---------------------------------------------------------------------------------------------
// 1) Deteccion de la ruta
// ---------------------------------------------------------------------------------------------
#define MC_MAX_TARGETS 8
struct McTargets {
    int n;
    char path[MC_MAX_TARGETS][300];  // cada una termina en ".../games/com.mojang"
};

struct McDirList {
    int n;
    char names[96][64];
};
static void mc_dirlist_cb(const char *name, void *ctx) {
    McDirList *d = (McDirList *)ctx;
    if (d->n < 96) snprintf(d->names[d->n++], sizeof(d->names[0]), "%s", name);
}
static bool mc_list(const char *dir, McDirList *out) {
    out->n = 0;
    return plat_listdir(dir, mc_dirlist_cb, out);
}

static void mc_add_target(McTargets *t, const char *base) {
    if (t->n >= MC_MAX_TARGETS) return;
    for (int i = 0; i < t->n; i++)
        if (!strcmp(t->path[i], base)) return;
    snprintf(t->path[t->n++], sizeof(t->path[0]), "%s", base);
}

// Devuelve cuantas carpetas com.mojang se encontraron (0 = Minecraft no esta abierto).
static int mc_detect(McTargets *t) {
    t->n = 0;
    const char *root = plat_apptmp_dir();
    static McDirList L, L2;  // estaticas: no caben comodas en la pila
    char dir[300], base[340], chk[400];

    // Pasos 1-3: carpetas conocidas (CUSA) -> user* -> games/com.mojang con resource_packs y behavior_packs.
    for (int c = 0; c < MC_CUSA_COUNT; c++) {
        snprintf(dir, sizeof(dir), "%s/%s", root, MC_CUSA_LIST[c]);
        if (!mc_list(dir, &L)) continue;
        for (int i = 0; i < L.n; i++) {
            if (strncmp(L.names[i], "user", 4)) continue;
            snprintf(base, sizeof(base), "%s/%s/games/com.mojang", dir, L.names[i]);
            snprintf(chk, sizeof(chk), "%s/resource_packs", base);
            if (!mc_is_dir(chk)) continue;
            snprintf(chk, sizeof(chk), "%s/behavior_packs", base);
            if (!mc_is_dir(chk)) continue;
            mc_add_target(t, base);
        }
    }
    if (t->n > 0) return t->n;

    // Paso 4: cualquier carpeta de /app_tmp que contenga games/com.mojang (directa o dentro de user*).
    if (!mc_list(root, &L)) return 0;
    for (int i = 0; i < L.n; i++) {
        snprintf(dir, sizeof(dir), "%s/%s", root, L.names[i]);
        snprintf(base, sizeof(base), "%s/games/com.mojang", dir);
        if (mc_is_dir(base)) mc_add_target(t, base);
        if (!mc_list(dir, &L2)) continue;
        for (int k = 0; k < L2.n; k++) {
            if (strncmp(L2.names[k], "user", 4)) continue;
            snprintf(base, sizeof(base), "%s/%s/games/com.mojang", dir, L2.names[k]);
            if (mc_is_dir(base)) mc_add_target(t, base);
        }
    }
    return t->n;
}

