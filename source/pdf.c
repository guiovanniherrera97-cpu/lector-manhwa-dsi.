// Extrae las imágenes JPEG de un PDF y las une en una tira de 256 px
#include <stdio.h>
#include <string.h>
#include <stdint.h>
#include "tjpgd.h"
#include "pdf.h"

static FILE *img, *out;
static uint16_t tira[1024 * 16];
static int jw, jh, alto, fila, error;

static size_t entrada(JDEC *jd, uint8_t *buf, size_t n) {
    (void)jd;
    if (buf) return fread(buf, 1, n, img);
    return fseek(img, n, SEEK_CUR) ? 0 : n;
}

static int salida(JDEC *jd, void *datos, JRECT *r) {
    (void)jd;
    const uint16_t *s = datos;
    int w = r->right - r->left + 1, top = r->top;
    for (int y = r->top; y <= r->bottom; y++, s += w)
        memcpy(&tira[(y - top) * jw + r->left], s, w * 2);
    if (r->right != jw - 1) return 1;          // falta completar la tira

    for (; fila < alto; fila++) {
        int sy = fila * jw / 256;
        if (sy > r->bottom) break;
        const uint16_t *src = &tira[(sy - top) * jw];
        uint16_t linea[256];
        for (int x = 0; x < 256; x++) {        // promedio horizontal
            int a = x * jw / 256, b = (x + 1) * jw / 256, rr = 0, g = 0, az = 0;
            if (b <= a) b = a + 1;
            for (int i = a; i < b; i++) {
                rr += src[i] >> 11;
                g += (src[i] >> 6) & 31;
                az += src[i] & 31;
            }
            int n = b - a;
            linea[x] = (rr / n) | ((g / n) << 5) | ((az / n) << 10) | 0x8000;
        }
        if (fwrite(linea, 2, 256, out) != 256) { error = 1; return 0; }
    }
    return 1;
}

static int pagina(long pos) {
    static uint8_t pool[4096];
    JDEC jd = {0};
    fseek(img, pos, SEEK_SET);
    if (jd_prepare(&jd, entrada, pool, sizeof(pool), NULL) != JDR_OK) return 0;
    if (jd.width < 100) return 0;              // iconos y adornos
    int e = 0;
    while (e < 3 && (jd.width >> (e + 1)) >= 256) e++;
    jw = jd.width >> e;
    jh = jd.height >> e;
    if (jw > 1024 || !jh) return 0;
    alto = jh * 256 / jw;
    fila = 0;
    return jd_decomp(&jd, salida, e) == JDR_OK;
}

int pdf_convertir(const char *pdf, const char *destino, Progreso p) {
    static uint8_t b[4096 + 16];
    FILE *f = fopen(pdf, "rb");
    img = fopen(pdf, "rb");
    out = fopen(destino, "wb");
    int n = 0, guardados = 0;
    long base = 0, total = 1;
    error = !f || !img || !out;
    if (!error) { fseek(f, 0, SEEK_END); total = ftell(f) + 1; rewind(f); }

    while (!error) {
        size_t leidos = fread(b + guardados, 1, 4096, f);
        int len = guardados + leidos;
        int fin = leidos == 0;
        for (int i = 0; i + (fin ? 10 : 16) <= len && !error; i++) {
            if (memcmp(b + i, "stream", 6)) continue;
            int j = i + 6;
            if (b[j] == '\r') j++;
            if (b[j] == '\n') j++;
            if (b[j] == 0xFF && b[j+1] == 0xD8 && b[j+2] == 0xFF) n += pagina(base + j);
        }
        if (fin) break;
        if (p && !p((base + len) * 100 / total, n)) error = 1;
        guardados = len < 15 ? len : 15;
        memmove(b, b + len - guardados, guardados);
        base += len - guardados;
    }
    if (f) fclose(f);
    if (img) fclose(img);
    if (out && fclose(out)) error = 1;
    return error ? -1 : n;
}
