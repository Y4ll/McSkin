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
    while (i < PV_W * PV_H && fread(rgb, 1, 3, f) == 3) g_pv[i++] = RGB(rgb[0], rgb[1], rgb[2]);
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
        status(RGB(255, 120, 110), "Abre Minecraft primero, sin cerrarlo vuelve a McSkin.");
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
    if (!done) status(RGB(255, 120, 110), install ? "No se pudo copiar el paquete." : "Ese paquete no estaba instalado.");
    else status(RGB(111, 212, 90), install ? "Instalado. Cierra Minecraft, abrelo de nuevo y activalo en Ajustes > Recursos globales."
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
    if (remove(path) != 0) { status(RGB(255, 120, 110), "No se pudo borrar la skin."); return; }
    snprintf(path, sizeof(path), "%s/%.*s.raw", dir, (int)name.size() - 7, name.c_str());
    remove(path);
    rescan();
    if (removed) status(RGB(111, 212, 90), "Skin borrada de McSkin y de Minecraft.");
    else if (open) status(RGB(111, 212, 90), "Skin borrada de McSkin.");
    else status(RGB(111, 212, 90), "Skin borrada de McSkin. Si la instalaste, sigue en Minecraft.");
}

static void draw() {
    const uint32_t bg = RGB(22, 24, 29), panel = RGB(38, 42, 51), text_c = RGB(238, 238, 238),
                   dim = RGB(170, 175, 190), green = RGB(111, 212, 90);
    gfx_begin();
    fill(0, 0, SCREEN_W, SCREEN_H, bg);
    text(100, 60, "McSkin", 6, green);
    text(400, 110, "version " APP_VERSION, 2, dim);
    char s[200];
    if (g_port) snprintf(s, sizeof(s), "En el telefono abre:  http://%s:%d", g_ip, (int)g_port);
    else snprintf(s, sizeof(s), "Abriendo el servidor...");
    text(100, 190, s, 3, text_c);
    snprintf(s, sizeof(s), "PIN: %s   (misma red wifi)", g_pin);
    text(100, 250, s, 3, green);

    const int rows = 9;
    int top = g_sel >= rows ? g_sel - rows + 1 : 0;
    if (g_skins.empty()) text(100, 340, "Todavia no hay skins.", 3, dim);
    for (int i = top; i < (int)g_skins.size() && i < top + rows; i++) {
        int y = 320 + (i - top) * 64;
        fill(100, y, 1100, 56, i == g_sel ? green : panel);
        text(130, y + 4, g_skins[i].substr(0, g_skins[i].size() - 7).c_str(), 3, i == g_sel ? bg : text_c, 40);
    }
    if (!g_skins.empty()) {
        load_preview();
        if (g_pvOk) draw_preview(1280, 320);
        else text(1280, 320, "Sin vista previa", 3, dim);
    }
    if (g_status[0]) text(100, 930, g_status, 2, g_statusColor);
    {
        std::lock_guard<std::mutex> lk(g_updMx);
        if (g_updMsg[0]) text(100, 895, g_updMsg, 2, RGB(255, 200, 80));
    }
    if (plat_jb_status() != 0) text(100, 965, "Aviso: sin acceso a las carpetas de Minecraft.", 2, RGB(255, 120, 110));
    text(100, 1020, "X: instalar   Cuadrado: quitar de Minecraft   Triangulo: borrar skin   L3: actualizar", 2, dim);
    plat_present();
}

int main() {
    if (!plat_init()) return 1;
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
            status(RGB(111, 212, 90), "Skin recibida.");
        }
        int n = (int)g_skins.size();
        if (confirm && (p & ~BTN_TRIANGLE)) { confirm = false; status(0, ""); }
        if ((p & BTN_TRIANGLE) && n) {
            if (confirm) delete_skin();
            else status(RGB(255, 200, 80), "Pulsa Triangulo otra vez para borrar esta skin.");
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
