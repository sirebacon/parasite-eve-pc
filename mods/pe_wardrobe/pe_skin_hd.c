/* See pe_skin_hd.h. */
#include "pe_skin_hd.h"

#include <stdlib.h>
#include <string.h>

#include "pe_skin_quant.h"

enum { HEAD = 8, EACH = 10, PAD = 3 };       /* PAD: as far as the builder spreads a piece's edge */

static int inside(const PeSkinHdRect *a, const PeSkinHdRect *b) {      /* a is part of b, from the same place */
    return a->page == b->page && a->column == b->column && a->sx - a->x == b->sx - b->x && a->sy - a->y == b->sy - b->y &&
           a->x >= b->x && a->y >= b->y && a->x + a->w <= b->x + b->w && a->y + a->h <= b->y + b->h;
}

uint8_t *pe_skin_hd_record(const PeSkinFace *fs, int nf, size_t *size) {
    PeSkinHdRect *r = malloc((size_t)(nf > 0 ? nf : 1) * sizeof *r);
    uint8_t *out = NULL;
    int n = 0;
    *size = 1;
    if (!r) return NULL;
    for (int i = 0; i < nf; i++) {
        int x0 = 1 << 30, y0 = 1 << 30, x1 = -1, y1 = -1;
        for (int k = 0; k < fs[i].corners; k++) {
            int x, y;
            pe_skin_face_src_xy(&fs[i], k, &x, &y);
            if (x < x0) x0 = x;
            if (y < y0) y0 = y;
            if (x > x1) x1 = x;
            if (y > y1) y1 = y;
        }
        const int column = x0 / PE_SKIN_HD_COLUMN;
        const PeSkinHdRect one = {(uint8_t)fs[i].page, (uint8_t)column, x0 + fs[i].dx, y0 + fs[i].dy, x1 - x0 + 1, y1 - y0 + 1,
                                  x0 - column * PE_SKIN_HD_COLUMN, y0};
        if (x1 / PE_SKIN_HD_COLUMN != column || fs[i].row != column || one.x < 0 || one.y < 0 ||
            one.x + one.w > PE_SKIN_HD_PAGE_W || one.y + one.h > PE_SKIN_HD_PAGE_H) { *size = 0; goto done; }
        int kept = 0, known = 0;
        for (int k = 0; k < n && !known; k++) known = inside(&one, &r[k]);
        if (known) continue;
        for (int k = 0; k < n; k++) if (!inside(&r[k], &one)) r[kept++] = r[k];
        r[kept] = one, n = kept + 1;
    }
    if (!n) { *size = 0; goto done; }
    if (!(out = malloc(HEAD + (size_t)n * EACH))) goto done;
    memcpy(out, "HDSR", 4);
    for (int b = 0; b < 4; b++) out[4 + b] = (uint8_t)((unsigned)n >> 8 * b);
    for (int i = 0; i < n; i++) {
        const uint8_t each[EACH] = {r[i].page, r[i].column, (uint8_t)r[i].x, (uint8_t)r[i].y, (uint8_t)(r[i].w - 1),
                                    (uint8_t)(r[i].h - 1), (uint8_t)r[i].sx, (uint8_t)r[i].sy, 0, 0};
        memcpy(out + HEAD + (size_t)i * EACH, each, EACH);
    }
    *size = HEAD + (size_t)n * EACH;
done:
    free(r);
    return out;
}

PeSkinHdRect *pe_skin_hd_read(const uint8_t *meta, size_t size, int pages, int *count) {
    *count = 0;
    for (size_t at = 8; meta && size >= HEAD && at <= size - HEAD; at += 4) {
        if (memcmp(meta + at, "HDSR", 4)) continue;
        const uint8_t *b = meta + at;
        const uint32_t n = (uint32_t)b[4] | (uint32_t)b[5] << 8 | (uint32_t)b[6] << 16 | (uint32_t)b[7] << 24;
        if (!n || n != (size - at - HEAD) / EACH || (size - at - HEAD) % EACH) return NULL;
        PeSkinHdRect *r = malloc((size_t)n * sizeof *r);
        for (uint32_t i = 0; r && i < n; i++) {
            const uint8_t *e = b + HEAD + (size_t)i * EACH;
            r[i] = (PeSkinHdRect){e[0], e[1], e[2], e[3], e[4] + 1, e[5] + 1, e[6], e[7]};
            if (r[i].page >= pages || r[i].x + r[i].w > PE_SKIN_HD_PAGE_W || r[i].y + r[i].h > PE_SKIN_HD_PAGE_H ||
                r[i].sx + r[i].w > PE_SKIN_HD_COLUMN || r[i].sy + r[i].h > PE_SKIN_HD_ROWS) { free(r); return NULL; }
        }
        if (r) *count = (int)n;
        return r;
    }
    return NULL;
}

static int within(int v, int most) { return v < 0 ? 0 : v > most ? most : v; }

/* The picture's pixels under one HD pixel of a column, averaged. */
static void sample(const PeImage *im, int hx, int hy, uint8_t *to) {
    const int across = PE_SKIN_HD_COLUMN * PE_SKIN_HD_SCALE, down = PE_SKIN_HD_ROWS * PE_SKIN_HD_SCALE;
    const int x0 = (int)((long long)hx * im->w / across), y0 = (int)((long long)hy * im->h / down);
    int x1 = (int)(((long long)(hx + 1) * im->w + across - 1) / across), y1 = (int)(((long long)(hy + 1) * im->h + down - 1) / down);
    unsigned sum[3] = {0, 0, 0}, n = 0;
    if (x1 > im->w) x1 = im->w;
    if (y1 > im->h) y1 = im->h;
    for (int y = y0; y < y1; y++)
        for (int x = x0; x < x1; x++, n++) {
            const uint8_t *p = im->rgba + ((size_t)y * (size_t)im->w + (size_t)x) * 4;
            for (int c = 0; c < 3; c++) sum[c] += p[c];
        }
    for (int c = 0; c < 3; c++) to[c] = (uint8_t)(n ? (sum[c] + n / 2) / n : 0);
    to[3] = 255;
}

static void put(const PeSkinHdRect *r, int pad, const PeImage *im, PeImage *out) {
    const int s = PE_SKIN_HD_SCALE, x0 = within(r->x - pad, PE_SKIN_HD_PAGE_W) * s, x1 = within(r->x + r->w + pad, PE_SKIN_HD_PAGE_W) * s;
    const int y0 = within(r->y - pad, PE_SKIN_HD_PAGE_H) * s, y1 = within(r->y + r->h + pad, PE_SKIN_HD_PAGE_H) * s;
    for (int y = y0; y < y1; y++)
        for (int x = x0; x < x1; x++)
            sample(im, within(x + (r->sx - r->x) * s, PE_SKIN_HD_COLUMN * s - 1), within(y + (r->sy - r->y) * s, PE_SKIN_HD_ROWS * s - 1),
                   out->rgba + ((size_t)y * (size_t)out->w + (size_t)x) * 4);
}

int pe_skin_hd_page(const PeSkinHdRect *rects, int count, int page, PeSkinHdColumn column, void *ctx, PeImage *out) {
    PeImage im = {0, 0, NULL};
    int used = 0;
    *out = (PeImage){PE_SKIN_HD_PAGE_W * PE_SKIN_HD_SCALE, PE_SKIN_HD_PAGE_H * PE_SKIN_HD_SCALE, NULL};
    if (!(out->rgba = calloc((size_t)out->w * (size_t)out->h, 4))) return 0;
    /* First each piece with a little round it, for a pixel read just past its edge; then the pieces themselves,
     * over whatever a neighbour's edge put there. */
    for (int pad = PAD; pad >= 0; pad -= PAD)
        for (int c = 0; c < 256; c++) {
            int have = 0;
            for (int i = 0; i < count; i++) {
                if (rects[i].page != page || rects[i].column != c) continue;
                if (!have && (!column(ctx, c, &im) || !im.rgba || im.w <= 0 || im.h <= 0)) {
                    free(out->rgba), out->rgba = NULL;
                    return 0;
                }
                have = used = 1;
                put(&rects[i], pad, &im, out);
            }
        }
    if (!used) free(out->rgba), out->rgba = NULL;
    return used;
}
