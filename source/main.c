#include <nds.h>
#include <fat.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <dirent.h>
#include <sys/stat.h>
#include "pdf.h"
#include "font.h"

#define W 256
#define H 192
#define BLK 64
#define NBLK 16
#define MAXF 150
#define POR 4                       // tarjetas por pantalla
#define C(r,g,b) (RGB15(r,g,b) | BIT(15))
#define FONDO C(2,2,4)
#define CARTA C(5,5,9)
#define ACENTO C(17,11,31)
#define BLANCO C(31,31,31)
#define GRIS C(17,17,21)

static u16 cache[NBLK][BLK * W], *top, *bot;
static int tag[NBLK], n, sel;
typedef struct { char nombre[128]; int dir; } Item;
static Item it[MAXF];
static char dir[512] = "/";

// ---------- dibujo ----------
static void caja(u16 *v, int x, int y, int w, int h, int r, u16 c) {
    for (int j = 0; j < h; j++) {
        int dy = j < r ? r - j : j >= h - r ? j - (h - r - 1) : 0, m = 0;
        while (dy && (r - m) * (r - m) + dy * dy > r * r + r) m++;
        for (int i = m; i < w - m; i++) v[(y + j) * W + x + i] = c;
    }
}

static void texto(u16 *v, int x, int y, const char *s, u16 c, int maxx) {
    while (*s) {
        unsigned ch = (u8)*s++;
        if (ch >= 0xC2 && ch <= 0xC3 && (*s & 0xC0) == 0x80) ch = ((ch & 3) << 6) | (*s++ & 63);
        else if (ch >= 128) ch = '?';
        if (ch < 32) continue;
        int g = ch - 32;
        if (x + ancho[g] > maxx) break;
        for (int j = 0; j < 14; j++)
            for (int i = 0; i < 12; i++) {
                int a = glifo[g][j * 12 + i];
                if (!a) continue;
                u16 *p = &v[(y + j) * W + x + i], f = *p;
                int r = ((f & 31) * (15 - a) + (c & 31) * a) / 15;
                int gg = (((f >> 5) & 31) * (15 - a) + ((c >> 5) & 31) * a) / 15;
                int b = (((f >> 10) & 31) * (15 - a) + ((c >> 10) & 31) * a) / 15;
                *p = C(r, gg, b);
            }
        x += ancho[g];
    }
}

static void pantallas(int *ta, int *ba) {
    videoSetMode(MODE_5_2D);
    videoSetModeSub(MODE_5_2D);
    vramSetBankA(VRAM_A_MAIN_BG);
    vramSetBankC(VRAM_C_SUB_BG);
    lcdMainOnTop();
    *ta = bgInit(3, BgType_Bmp16, BgSize_B16_256x256, 0, 0);
    *ba = bgInitSub(3, BgType_Bmp16, BgSize_B16_256x256, 0, 0);
    bgSetScroll(*ta, 0, 0);
    bgSetScroll(*ba, 0, 0);
    bgUpdate();
    top = bgGetGfxPtr(*ta);
    bot = bgGetGfxPtr(*ba);
}

static void cabecera(const char *msg, const char *sub) {
    caja(top, 0, 0, W, H, 0, FONDO);
    caja(top, 16, 24, 224, 62, 12, ACENTO);
    texto(top, 32, 38, "Lector de manhwa", BLANCO, 230);
    texto(top, 32, 58, "Tu biblioteca en la DSi", BLANCO, 230);
    caja(top, 16, 100, 224, 68, 10, CARTA);
    texto(top, 28, 112, msg, BLANCO, 232);
    texto(top, 28, 132, sub, GRIS, 232);
}

static void menu(void) {
    cabecera(n ? it[sel].nombre : "Carpeta vacía", dir);
    texto(top, 28, 148, "A: abrir   B: atrás   START: salir", GRIS, 236);
    caja(bot, 0, 0, W, H, 0, FONDO);
    for (int k = 0, i = sel / POR * POR; k < POR && i < n; k++, i++) {
        int y = 6 + k * 46;
        caja(bot, 8, y, 240, 40, 9, i == sel ? ACENTO : CARTA);
        caja(bot, 16, y + 8, 30, 24, 5, it[i].dir ? C(30,22,6) : C(29,8,10));
        texto(bot, 19, y + 13, it[i].dir ? "DIR" : "LEE", BLANCO, 46);
        texto(bot, 54, y + 13, it[i].nombre, BLANCO, 242);
    }
}

// ---------- archivos ----------
static int comparar(const void *a, const void *b) {
    const Item *x = a, *y = b;
    return x->dir != y->dir ? y->dir - x->dir : strcasecmp(x->nombre, y->nombre);
}

static int termina(const char *s, const char *fin) {
    int a = strlen(s), b = strlen(fin);
    return a >= b && !strcasecmp(s + a - b, fin);
}

static void listar(void) {
    n = sel = 0;
    DIR *d = opendir(dir);
    if (!d) return;
    struct dirent *e;
    while ((e = readdir(d)) && n < MAXF) {
        const char *s = e->d_name;
        int esDir = e->d_type == DT_DIR;
        if (s[0] == '.' || strlen(s) > 127 || termina(s, ".pdf.mhw")) continue;
        if (!esDir && !termina(s, ".pdf") && !termina(s, ".mhw")) continue;
        strcpy(it[n].nombre, s);
        it[n++].dir = esDir;
    }
    closedir(d);
    qsort(it, n, sizeof(Item), comparar);
}

// ---------- lectura ----------
static const u16 *filaDe(FILE *f, int y) {
    int b = y / BLK, s = b % NBLK;
    if (tag[s] != b) {
        memset(cache[s], 0, sizeof(cache[s]));
        fseek(f, (long)b * BLK * W * 2, SEEK_SET);
        fread(cache[s], 2, BLK * W, f);
        tag[s] = b;
    }
    return &cache[s][(y % BLK) * W];
}

static void cargar(FILE *f, u16 *vram, int *hay, int y) {
    for (int r = y; r < y + H; r++) {
        int l = r & 255;
        if (hay[l] == r) continue;
        const u16 *src = filaDe(f, r);
        for (int x = 0; x < W; x++) vram[l * W + x] = src[x];
        hay[l] = r;
    }
}

static void leer(const char *ruta) {
    char save[800];
    snprintf(save, sizeof(save), "%s.sav", ruta);
    FILE *f = fopen(ruta, "rb");
    if (!f) return;
    fseek(f, 0, SEEK_END);
    int filas = ftell(f) / (W * 2), max = filas > H * 2 ? filas - H * 2 : 0;
    int y = 0, vel = 0, ultimo = 0, va[256], vb[256], ta, ba;
    FILE *s = fopen(save, "rb");
    if (s) { if (fread(&y, sizeof(y), 1, s) != 1) y = 0; fclose(s); }

    pantallas(&ta, &ba);
    bgWrapOn(ta);
    bgWrapOn(ba);
    memset(va, -1, sizeof(va));
    memset(vb, -1, sizeof(vb));
    memset(tag, -1, sizeof(tag));
    while (pmMainLoop()) {
        scanKeys();
        u32 down = keysDown(), held = keysHeld();
        if (down & KEY_B) break;
        touchPosition t;
        touchRead(&t);
        if (held & KEY_TOUCH) {
            vel = (down & KEY_TOUCH) ? 0 : ultimo - t.py;
            ultimo = t.py;
            y += vel;
        } else if (vel) { y += vel; vel = vel * 15 / 16; }
        if (held & KEY_DOWN) y += 4;
        if (held & KEY_UP) y -= 4;
        if (down & (KEY_R | KEY_A)) y += H * 2;
        if (down & KEY_L) y -= H * 2;
        if (y > max) y = max;
        if (y < 0) y = 0;
        cargar(f, top, va, y);
        cargar(f, bot, vb, y + H);
        swiWaitForVBlank();
        bgSetScroll(ta, 0, y & 255);
        bgSetScroll(ba, 0, (y + H) & 255);
        bgUpdate();
    }
    fclose(f);
    s = fopen(save, "wb");
    if (s) { fwrite(&y, sizeof(y), 1, s); fclose(s); }
}

static int progreso(int pct, int pags) {
    static int antes = -1;
    scanKeys();
    if (keysDown() & KEY_B) return 0;
    if (pct != antes) {
        char t[48];
        antes = pct;
        snprintf(t, sizeof(t), "%d %%  -  %d páginas", pct, pags);
        cabecera("Preparando PDF...", t);
        caja(top, 28, 150, 200, 8, 4, FONDO);
        caja(top, 28, 150, 8 + pct * 192 / 100, 8, 4, ACENTO);
    }
    return 1;
}

static void esperar(const char *a, const char *b) {
    cabecera(a, b);
    do { swiWaitForVBlank(); scanKeys(); } while (pmMainLoop() && !(keysDown() & (KEY_A | KEY_B)));
}

static void abrir(void) {
    char ruta[700], mhw[720], tmp[720];
    snprintf(ruta, sizeof(ruta), "%s%s", dir, it[sel].nombre);
    if (it[sel].dir) {
        if (strlen(ruta) < sizeof(dir) - 2) { snprintf(dir, sizeof(dir), "%.500s/", ruta); listar(); }
        return;
    }
    if (termina(ruta, ".pdf")) {
        struct stat st;
        snprintf(mhw, sizeof(mhw), "%s.mhw", ruta);
        snprintf(tmp, sizeof(tmp), "%s.tmp", ruta);
        if (stat(mhw, &st)) {
            int p = pdf_convertir(ruta, tmp, progreso);
            if (p <= 0 || rename(tmp, mhw)) {
                remove(tmp);
                esperar(p == 0 ? "PDF no compatible" : "No se completó", "Pulsa A para volver");
                return;
            }
        }
        leer(mhw);
    } else leer(ruta);
    int ta, ba;
    pantallas(&ta, &ba);
}

int main(void) {
    int ta, ba;
    pantallas(&ta, &ba);
    if (!fatInitDefault()) {
        esperar("No se pudo leer la SD", "Pulsa A para salir");
        return 1;
    }
    listar();
    menu();
    while (pmMainLoop()) {
        swiWaitForVBlank();
        scanKeys();
        u32 k = keysDown();
        if (k & KEY_START) break;
        if (n && (k & KEY_DOWN)) sel = (sel + 1) % n;
        if (n && (k & KEY_UP)) sel = (sel + n - 1) % n;
        if (n && (k & KEY_RIGHT)) sel = sel + POR < n ? sel + POR : n - 1;
        if (k & KEY_LEFT) sel = sel > POR ? sel - POR : 0;
        if (k & KEY_TOUCH) {
            touchPosition t;
            touchRead(&t);
            int i = sel / POR * POR + (t.py - 6) / 46;
            if (t.py >= 6 && i < n && i < sel / POR * POR + POR) { sel = i; k |= KEY_A; }
        }
        if (n && (k & KEY_A)) abrir();
        if ((k & KEY_B) && strlen(dir) > 1) {
            dir[strlen(dir) - 1] = 0;
            strrchr(dir, '/')[1] = 0;
            listar();
        }
        if (k) menu();
    }
    return 0;
}
