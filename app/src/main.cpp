// McSkin - sube tu skin desde el telefono e instalala en Minecraft Bedrock (PS4).
// Copyright (c) 2026 Y4ll - Licencia MIT (ver LICENSE y NOTICE).
#include <algorithm>
#include <string>
#include <vector>

#include "gfx.h"
#include "mcpath.h"
#include "server.h"
#include "update.h"

static std::vector<std::string> g_skins;
static int g_sel = 0;
static char g_status[160] = "";
static uint32_t g_statusColor = 0;

static void status(uint32_t c, const char *s) {
    g_statusColor = c;
    snprintf(g_status, sizeof(g_status), "%s", s);
}

#define PV_W 512
#define PV_H 256
static uint32_t g_pv[PV_W * PV_H];
static std::string g_pvName;  // skin cuya vista previa esta cargada
static bool g_pvOk = false;

static void load_preview() {
    const std::string &name = g_skins[g_sel];
    if (name == g_pvName) return;
    g_pvName = name;
    g_pvOk = false;
    char dir[200], path[300];
    skins_dir(dir, sizeof(dir));
    snprintf(path, sizeof(path), "%s/%.*s.raw", dir, (int)name.size() - 7, name.c_str());
    FILE *f = fopen(path, "rb");
    if (!f) return;
    int i = 0;
    unsigned char rgb[3];
    while (i < PV_W * PV_H && fread(rgb, 1, 3, f) == 3) g_pv[i++] = (rgb[0] == 38 && rgb[1] == 42 && rgb[2] == 51) ? RGB(255, 255, 255) : RGB(rgb[0], rgb[1], rgb[2]);
    fclose(f);
    g_pvOk = i == PV_W * PV_H;
}

static void draw_preview(int x, int y) {
    for (int yy = 0; yy < PV_H; yy++)
        for (int xx = 0; xx < PV_W; xx++) fill(x + xx, y + yy, 1, 1, g_pv[yy * PV_W + xx]);
}

static void add_skin(const char *name, void *) {
    size_t n = strlen(name);
    if (n > 7 && !strcmp(name + n - 7, ".mcpack")) g_skins.push_back(name);
}

static void rescan() {
    char dir[200];
    skins_dir(dir, sizeof(dir));
    g_skins.clear();
    plat_listdir(dir, add_skin, NULL);
    std::sort(g_skins.begin(), g_skins.end());
    g_pvName.clear();
    if (g_sel >= (int)g_skins.size()) g_sel = g_skins.empty() ? 0 : (int)g_skins.size() - 1;
}

static bool copy_file(const char *src, const char *dst) {
    FILE *in = fopen(src, "rb");
    if (!in) return false;
    FILE *out = fopen(dst, "wb");
    if (!out) { fclose(in); return false; }
    char buf[4096];
    size_t n;
    bool ok = true;
    while (ok && (n = fread(buf, 1, sizeof(buf), in)) > 0) ok = fwrite(buf, 1, n, out) == n;
    fclose(in);
    if (fclose(out) != 0) ok = false;
    if (!ok) remove(dst);
    return ok;
}

// install = true copia el pack a Minecraft; false lo quita. Los archivos llevan el prefijo mcskin_.
static void apply(bool install) {
    if (g_skins.empty()) return;
    McTargets t;
    if (!mc_detect(&t)) {
        status(RGB(190, 20, 20), "Abre Minecraft primero, sin cerrarlo vuelve a McSkin.");
        return;
    }
    char dir[200], src[300], dst[460];
    skins_dir(dir, sizeof(dir));
    snprintf(src, sizeof(src), "%s/%s", dir, g_skins[g_sel].c_str());
    int done = 0;
    for (int i = 0; i < t.n; i++) {
        snprintf(dst, sizeof(dst), "%s/resource_packs/mcskin_%s", t.path[i], g_skins[g_sel].c_str());
        if (install ? copy_file(src, dst) : remove(dst) == 0) done++;
    }
    if (!done) status(RGB(190, 20, 20), install ? "No se pudo copiar el paquete." : "Ese paquete no estaba instalado.");
    else status(RGB(20, 120, 30), install ? "Instalado. Cierra Minecraft, abrelo de nuevo y activalo en Ajustes > Recursos globales."
                                           : "Quitado de Minecraft.");
}

// Borra la skin elegida (paquete y vista previa) y, si Minecraft esta abierto, tambien su copia.
static void delete_skin() {
    const std::string name = g_skins[g_sel];
    char dir[200], path[300], dst[460];
    skins_dir(dir, sizeof(dir));
    McTargets t;
    int removed = 0;
    bool open = mc_detect(&t) > 0;
    for (int i = 0; i < t.n; i++) {
        snprintf(dst, sizeof(dst), "%s/resource_packs/mcskin_%s", t.path[i], name.c_str());
        if (remove(dst) == 0) removed++;
    }
    snprintf(path, sizeof(path), "%s/%s", dir, name.c_str());
    if (remove(path) != 0) { status(RGB(190, 20, 20), "No se pudo borrar la skin."); return; }
    snprintf(path, sizeof(path), "%s/%.*s.raw", dir, (int)name.size() - 7, name.c_str());
    remove(path);
    rescan();
    if (removed) status(RGB(20, 120, 30), "Skin borrada de McSkin y de Minecraft.");
    else if (open) status(RGB(20, 120, 30), "Skin borrada de McSkin.");
    else status(RGB(20, 120, 30), "Skin borrada de McSkin. Si la instalaste, sigue en Minecraft.");
}

#ifndef WALL_PATH
#define WALL_PATH "/app0/Media/wall.bin"
#endif
static unsigned char *g_wall = NULL;  // fondo en grises, 1920x1080

static void load_wall() {
    FILE *f = fopen(WALL_PATH, "rb");
    if (!f) return;
    const size_t n = (size_t)SCREEN_W * SCREEN_H;
    g_wall = (unsigned char *)malloc(n);
    if (g_wall && fread(g_wall, 1, n, f) != n) { free(g_wall); g_wall = NULL; }
    fclose(f);
}

static void draw_wall() {
    if (!g_wall) { fill(0, 0, SCREEN_W, SCREEN_H, RGB(255, 255, 255)); return; }
    for (size_t i = 0; i < (size_t)SCREEN_W * SCREEN_H; i++) FB[i] = RGB(g_wall[i], g_wall[i], g_wall[i]);
}

// Texto partido en lineas cortas para no pisar el dibujo del fondo. Devuelve la siguiente y.
static int text_wrap(int x, int y, const char *s, uint32_t c) {
    const int cols = 66;
    while (*s) {
        int n = (int)strlen(s);
        if (n > cols) {
            n = cols;
            while (n > 0 && s[n] != ' ') n--;
            if (!n) n = cols;
        }
        char line[80];
        snprintf(line, sizeof(line), "%.*s", n, s);
        text(x, y, line, 2, c);
        y += 36;
        s += n;
        while (*s == ' ') s++;
    }
    return y;
}

// Cuadro blanco con borde negro
static void box(int x, int y, int w, int h, uint32_t inside) {
    fill(x, y, w, h, RGB(0, 0, 0));
    fill(x + 3, y + 3, w - 6, h - 6, inside);
}

static void draw() {
    const uint32_t white = RGB(255, 255, 255), black = RGB(0, 0, 0), dim = RGB(90, 90, 90),
                   green = RGB(20, 120, 30), red = RGB(190, 20, 20), orange = RGB(160, 90, 0);
    gfx_begin();
    draw_wall();
    text(100, 60, "McSkin", 6, black);
    text(400, 110, "version " APP_VERSION, 2, dim);
    char s[200];
    if (g_port) snprintf(s, sizeof(s), "En el telefono abre:  http://%s:%d", g_ip, (int)g_port);
    else snprintf(s, sizeof(s), "Abriendo el servidor...");
    text(100, 180, s, 3, black);
    snprintf(s, sizeof(s), "PIN: %s   (misma red wifi)", g_pin);
    text(100, 245, s, 3, black);

    const int rows = 8;
    int top = g_sel >= rows ? g_sel - rows + 1 : 0;
    if (g_skins.empty()) text(100, 340, "Todavia no hay skins.", 3, dim);
    for (int i = top; i < (int)g_skins.size() && i < top + rows; i++) {
        int y = 320 + (i - top) * 64;
        box(100, y, 540, 56, i == g_sel ? black : white);
        text(120, y + 4, g_skins[i].substr(0, g_skins[i].size() - 7).c_str(), 3, i == g_sel ? white : black, 20);
    }
    if (!g_skins.empty()) {
        load_preview();
        box(674, 320, PV_W + 12, PV_H + 12, white);
        if (g_pvOk) draw_preview(680, 326);
        else text(720, 430, "Sin vista previa", 3, dim);
    }

    int y = 850;
    {
        std::lock_guard<std::mutex> lk(g_updMx);
        if (g_updMsg[0]) y = text_wrap(100, y, g_updMsg, orange);
    }
    if (g_status[0]) y = text_wrap(100, y, g_status, g_statusColor);
    if (plat_jb_status() != 0) text_wrap(100, y, "Aviso: sin acceso a las carpetas de Minecraft.", red);
    text(100, 990, "X: instalar   Cuadrado: quitar de Minecraft", 2, black);
    text(100, 1030, "Triangulo: borrar skin   L3: actualizar", 2, black);
    plat_present();
}

int main() {
    if (!plat_init()) return 1;
    load_wall();
    server_start();
    rescan();
    upd_start(true);
    uint32_t prev = 0;
    int seen = 0;
    bool confirm = false;  // Triangulo pide pulsarlo dos veces
    for (;;) {
        uint32_t cur = plat_buttons(), p = cur & ~prev;
        prev = cur;
        if (g_received.load() != seen) {
            seen = g_received.load();
            rescan();
            status(RGB(20, 120, 30), "Skin recibida.");
        }
        int n = (int)g_skins.size();
        if (confirm && (p & ~BTN_TRIANGLE)) { confirm = false; status(0, ""); }
        if ((p & BTN_TRIANGLE) && n) {
            if (confirm) delete_skin();
            else status(RGB(160, 90, 0), "Pulsa Triangulo otra vez para borrar esta skin.");
            confirm = !confirm;
            n = (int)g_skins.size();
        }
        if ((p & BTN_DOWN) && n) g_sel = (g_sel + 1) % n;
        if ((p & BTN_UP) && n) g_sel = (g_sel + n - 1) % n;
        if (p & BTN_L3) upd_start(false);
        if (p & BTN_CROSS) apply(true);
        if (p & BTN_SQUARE) apply(false);
        draw();
    }
}
