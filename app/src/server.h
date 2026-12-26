// Copyright (c) 2026 Y4ll - Licencia MIT. Servidor web minimo, basado en upload.h de McStore.
#pragma once
#include <arpa/inet.h>
#include <atomic>
#include <netinet/in.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <thread>
#include <unistd.h>

#include "page.h"
#include "platform.h"

#define SRV_PORT 8080
#define SRV_MAX_BYTES (4L * 1024L * 1024L)

static std::atomic<int> g_received(0);
static std::atomic<int> g_port(0);
static char g_ip[24] = "?";

#define SRV_MAX_SKINS 50

// PIN nuevo cada vez que se abre la app; solo se ve en la pantalla de la PS4.
static char g_pin[8] = "0000";
static int g_fails = 0;
static uint64_t g_lockUntil = 0;

static void make_pin() {
    uint32_t r = 0;
    FILE *f = fopen("/dev/urandom", "rb");
    if (!f || fread(&r, sizeof(r), 1, f) != 1) r = (uint32_t)plat_ms() * 2654435761u;
    if (f) fclose(f);
    snprintf(g_pin, sizeof(g_pin), "%06u", (unsigned)(r % 1000000u));
}

// 200 = correcto, 403 = PIN malo, 429 = demasiados intentos (espera 60 s)
static int check_pin(const char *line) {
    if (plat_ms() < g_lockUntil) return 429;
    const char *p = strstr(line, "&pin=");
    if (p && !strncmp(p + 5, g_pin, 6) && p[11] == ' ') { g_fails = 0; return 200; }
    if (++g_fails >= 5) { g_fails = 0; g_lockUntil = plat_ms() + 60000; }
    return 403;
}

static void find_ip() {
    int fd = socket(AF_INET, SOCK_DGRAM, 0);
    if (fd < 0) return;
    struct sockaddr_in a, me;
    memset(&a, 0, sizeof(a));
    a.sin_family = AF_INET;
    a.sin_port = htons(53);
    a.sin_addr.s_addr = inet_addr("8.8.8.8");  // UDP: no envia nada, solo elige la interfaz
    socklen_t l = sizeof(me);
    if (connect(fd, (struct sockaddr *)&a, sizeof(a)) == 0 && getsockname(fd, (struct sockaddr *)&me, &l) == 0) {
        unsigned char *m = (unsigned char *)&me.sin_addr;
        snprintf(g_ip, sizeof(g_ip), "%d.%d.%d.%d", m[0], m[1], m[2], m[3]);
    }
    close(fd);
}

static void send_bytes(int fd, const void *p, size_t n) {
    const char *c = (const char *)p;
    while (n) {
        ssize_t w = send(fd, c, n, 0);
        if (w <= 0) return;
        c += w;
        n -= (size_t)w;
    }
}

static void reply(int fd, int code, const char *type, const void *body, size_t len) {
    char h[600];
    int n = snprintf(h, sizeof(h), "HTTP/1.0 %d %s\r\nContent-Type: %s\r\nContent-Length: %d\r\nConnection: close\r\n"
                     "X-Content-Type-Options: nosniff\r\nX-Frame-Options: DENY\r\nReferrer-Policy: no-referrer\r\n"
                     "Content-Security-Policy: default-src 'none'; script-src 'unsafe-inline'; style-src 'unsafe-inline'; "
                     "img-src blob: data:; connect-src 'self' https://raw.githubusercontent.com; frame-ancestors 'none'\r\n\r\n",
                     code, code == 200 ? "OK" : "ERR", type, (int)len);
    send_bytes(fd, h, (size_t)n);
    send_bytes(fd, body, len);
}

static int hexv(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

// Deja solo letras, numeros, espacio, - y _ (sin rutas); extension .mcpack o .raw (vista previa)
static bool safe_name(const char *q, char *out, size_t cap) {
    char raw[128];
    size_t o = 0;
    for (; *q && *q != ' ' && *q != '&' && o + 1 < sizeof(raw); q++) {
        if (*q == '%' && hexv(q[1]) >= 0 && hexv(q[2]) >= 0) { raw[o++] = (char)(hexv(q[1]) * 16 + hexv(q[2])); q += 2; }
        else raw[o++] = *q;
    }
    raw[o] = 0;
    char *dot = strrchr(raw, '.');
    if (!dot || (strcmp(dot, ".mcpack") && strcmp(dot, ".raw"))) return false;
    const char *ext = strcmp(dot, ".raw") ? ".mcpack" : ".raw";
    *dot = 0;
    size_t n = 0;
    for (char *c = raw; *c && n < 30 && n + 8 < cap; c++)
        if ((*c >= 'a' && *c <= 'z') || (*c >= 'A' && *c <= 'Z') || (*c >= '0' && *c <= '9') || *c == ' ' || *c == '-' || *c == '_')
            out[n++] = *c;
    if (!n) return false;
    snprintf(out + n, cap - n, "%s", ext);
    return true;
}

static void skins_dir(char *out, size_t cap) { snprintf(out, cap, "%s/skins", plat_data_dir()); }

static void count_cb(const char *name, void *ctx) {
    if (strstr(name, ".mcpack")) (*(int *)ctx)++;
}
static bool room_for(const char *name) {
    char dir[200], path[300];
    skins_dir(dir, sizeof(dir));
    snprintf(path, sizeof(path), "%s/%s", dir, name);
    bool d = false;
    long sz = 0;
    if (plat_stat(path, &d, &sz)) return true;  // reemplazar una que ya existe
    int n = 0;
    plat_listdir(dir, count_cb, &n);
    return n < SRV_MAX_SKINS;
}

static bool save_body(int fd, const char *name, const char *first, long have, long total) {
    char dir[200], part[300], fin[300];
    mkdir(plat_data_dir(), 0777);
    skins_dir(dir, sizeof(dir));
    mkdir(dir, 0777);
    snprintf(part, sizeof(part), "%s/%s.part", dir, name);
    snprintf(fin, sizeof(fin), "%s/%s", dir, name);
    FILE *f = fopen(part, "wb");
    if (!f) return false;
    if (have > total) have = total;
    bool ok = fwrite(first, 1, (size_t)have, f) == (size_t)have;
    char buf[4096];
    while (ok && have < total) {
        ssize_t r = recv(fd, buf, total - have < (long)sizeof(buf) ? (size_t)(total - have) : sizeof(buf), 0);
        if (r <= 0) ok = false;
        else { ok = fwrite(buf, 1, (size_t)r, f) == (size_t)r; have += r; }
    }
    if (fclose(f) != 0) ok = false;
    // el contenido debe coincidir con la extension
    if (ok && strstr(name, ".mcpack")) {
        char magic[4] = {0};
        FILE *c = fopen(part, "rb");
        ok = c && fread(magic, 1, 4, c) == 4 && !memcmp(magic, "PK\3\4", 4);
        if (c) fclose(c);
    } else if (ok) ok = total == 512L * 256L * 3L;
    if (ok) { remove(fin); ok = rename(part, fin) == 0; }
    if (!ok) remove(part);
    return ok;
}

static void serve_client(int fd) {
    struct timeval tv = {10, 0};
    setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
    setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof(tv));
    char buf[8193];
    int have = 0;
    char *end = NULL;
    while (have < 8192 && !end) {
        ssize_t r = recv(fd, buf + have, (size_t)(8192 - have), 0);
        if (r <= 0) break;
        have += (int)r;
        buf[have] = 0;
        end = strstr(buf, "\r\n\r\n");
    }
    if (end) {
        int body = (int)(end - buf) + 4;
        char name[64];
        if (!strncmp(buf, "GET / ", 6)) {
            reply(fd, 200, "text/html; charset=utf-8", PAGE, sizeof(PAGE));
        } else if (!strncmp(buf, "PUT /up?name=", 13) && safe_name(buf + 13, name, sizeof(name))) {
            const char *cl = strstr(buf, "Content-Length:");
            if (!cl) cl = strstr(buf, "content-length:");
            long total = cl && cl < end ? strtol(cl + 15, NULL, 10) : 0;
            char *eol = strstr(buf, "\r\n");
            *eol = 0;
            int auth = check_pin(buf);
            *eol = '\r';
            if (auth != 200) {
                reply(fd, auth, "text/plain", "pin", 3);
            } else if (total > 0 && total <= SRV_MAX_BYTES && room_for(name) && save_body(fd, name, buf + body, have - body, total)) {
                if (strstr(name, ".mcpack")) g_received++;
                reply(fd, 200, "text/plain", "ok", 2);
            } else reply(fd, 500, "text/plain", "error", 5);
        } else reply(fd, 404, "text/plain", "no", 2);
    }
    close(fd);
}

static void server_loop() {
    int l = socket(AF_INET, SOCK_STREAM, 0);
    if (l < 0) return;
    int one = 1;
    setsockopt(l, SOL_SOCKET, SO_REUSEADDR, &one, sizeof(one));
    struct sockaddr_in a;
    memset(&a, 0, sizeof(a));
    a.sin_family = AF_INET;
    a.sin_port = htons(SRV_PORT);
    if (bind(l, (struct sockaddr *)&a, sizeof(a)) != 0 || listen(l, 4) != 0) { close(l); return; }
    g_port = SRV_PORT;
    for (;;) {
        int c = accept(l, NULL, NULL);
        if (c >= 0) serve_client(c);
        else plat_sleep_ms(100);
    }
}

static void server_start() {
    make_pin();
    find_ip();
    std::thread(server_loop).detach();
}
