// Actualizacion desde la app (como en McStore): mira app_update.json del repo y baja el PKG a /data/pkg.
// Copyright (c) 2026 Y4ll - Licencia MIT (ver LICENSE y NOTICE).
#pragma once
#include <atomic>
#include <mutex>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <thread>

#include "platform.h"

#ifndef APP_VERSION
#define APP_VERSION "1.00"
#endif
#define UPD_BASE "https://raw.githubusercontent.com/Y4ll/McSkin/main/"

static std::atomic<bool> g_updBusy(false);
static std::atomic<bool> g_updReady(false);  // hay version nueva: el siguiente L3 la descarga
static std::mutex g_updMx;
static char g_updMsg[200] = "";
static char g_updVer[16] = "";

static void upd_say(const char *fmt, const char *a) {
    std::lock_guard<std::mutex> lk(g_updMx);
    snprintf(g_updMsg, sizeof(g_updMsg), fmt, a);
}

static bool upd_newer(const char *v) {
    int a = 0, b = 0, c = 0, d = 0;
    sscanf(v, "%d.%d", &a, &b);
    sscanf(APP_VERSION, "%d.%d", &c, &d);
    return a > c || (a == c && b > d);
}

static bool upd_progress(long done, long total, void *) {
    if (total > 0) {
        char pct[8];
        snprintf(pct, sizeof(pct), "%d%%", (int)((long long)done * 100 / total));
        upd_say("Descargando actualizacion... %s", pct);
    }
    return true;
}

static void upd_check(bool silent) {
    char *buf = NULL;
    long len = 0;
    char err[120] = "";
    if (plat_https_get(UPD_BASE "app_update.json", &buf, &len, 4096, NULL, NULL, NULL, err, sizeof(err)) != 200) {
        if (!silent) upd_say("No se pudo buscar actualizacion: %s", err);
        return;
    }
    const char *n = strstr(buf, "\"name\"");
    char ver[16] = "";
    if (n && (n = strchr(n + 6, '"'))) {
        size_t o = 0;
        for (n++; ((*n >= '0' && *n <= '9') || *n == '.') && o + 1 < sizeof(ver); n++) ver[o++] = *n;
        ver[o] = 0;
    }
    free(buf);
    if (ver[0] && upd_newer(ver)) {
        snprintf(g_updVer, sizeof(g_updVer), "%s", ver);
        g_updReady = true;
        upd_say("Hay version nueva %s. Pulsa L3 para descargarla.", ver);
    } else if (!silent) upd_say("McSkin %s esta al dia.", APP_VERSION);
}

#ifndef UPD_PKG_DIR
#define UPD_PKG_DIR "/data/pkg"
#endif

// Al abrir: borra de /data/pkg los PKG de McSkin que ya estan instalados (misma version o anterior),
// para que no queden en Package Installer. No toca archivos de otras apps.
static void upd_clean_cb(const char *name, void *) {
    int a = 0, b = 0, end = 0;
    if (sscanf(name, "McSkin-%d.%d.pkg%n", &a, &b, &end) != 2 || end == 0) return;
    if (name[end] && strcmp(name + end, ".part")) return;
    char ver[24], path[300];
    snprintf(ver, sizeof(ver), "%d.%d", a, b);
    if (!name[end] && upd_newer(ver)) return;  // descargada pero aun sin instalar
    snprintf(path, sizeof(path), "%s/%s", UPD_PKG_DIR, name);
    remove(path);
}

static void upd_clean() { plat_listdir(UPD_PKG_DIR, upd_clean_cb, NULL); }

static void upd_download() {
    char path[80], part[90], err[120] = "";
    mkdir(UPD_PKG_DIR, 0777);
    snprintf(path, sizeof(path), UPD_PKG_DIR "/McSkin-%s.pkg", g_updVer);
    snprintf(part, sizeof(part), "%s.part", path);
    FILE *f = fopen(part, "wb");
    if (!f) { upd_say("%s", "No se pudo escribir en /data/pkg."); return; }
    bool ok = plat_https_get(UPD_BASE "McSkin.pkg", NULL, NULL, 0, f, upd_progress, NULL, err, sizeof(err)) == 200;
    if (fclose(f) != 0) ok = false;
    if (ok) {  // debe ser un PKG de PS4 (empieza por 7F 'CNT')
        char magic[4] = {0};
        FILE *c = fopen(part, "rb");
        ok = c && fread(magic, 1, 4, c) == 4 && !memcmp(magic, "\x7F" "CNT", 4);
        if (c) fclose(c);
        if (!ok) snprintf(err, sizeof(err), "el archivo no es un PKG");
    }
    if (ok) { remove(path); ok = rename(part, path) == 0; }
    if (!ok) { remove(part); upd_say("Fallo la descarga: %s", err); return; }
    g_updReady = false;
    upd_say("Descargada %s. Instalala desde Package Installer.", g_updVer);
}

// silent = busqueda al abrir la app: solo avisa si hay version nueva.
static void upd_start(bool silent) {
    if (g_updBusy.exchange(true)) return;
    if (!silent) upd_say("%s", "Conectando...");
    std::thread([silent] {
        if (!silent && g_updReady) upd_download();
        else upd_check(silent);
        g_updBusy = false;
    }).detach();
}
