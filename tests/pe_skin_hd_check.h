/* A model's costume pages in HD against the pages themselves: with the model's own columns, enlarged, as the
 * HD ones, every texel a face draws must come out as the source has it, and near the costume's reduced colour.
 * Shared by the test without discs and the one that builds everyone on them. */
#ifndef PE_SKIN_HD_CHECK_H
#define PE_SKIN_HD_CHECK_H
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "pe_skin_hd.h"
#include "pe_skin_quant.h"

typedef struct { const PeImpModel *m; int zoom, missing; uint8_t *rgba; } HdCheckSource;

static int hd_check_column(void *ctx, int column, PeImage *out) {
    HdCheckSource *s = ctx;
    const PeImpModel *m = s->m;
    const int w = 128 * s->zoom, h = 256 * s->zoom;
    if (column == s->missing || column >= (int)m->pal_rows || (uint32_t)column * 128 >= m->w) return 0;
    free(s->rgba);
    if (!(s->rgba = calloc((size_t)w * (size_t)h, 4))) return 0;
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            const uint32_t sx = (uint32_t)(column * 128 + x / s->zoom), sy = (uint32_t)(y / s->zoom);
            const unsigned c = sx < m->w && sy < m->h ? m->pal[column][m->image[sy * m->w + sx]] : 0;
            uint8_t *p = s->rgba + ((size_t)y * (size_t)w + (size_t)x) * 4;
            for (int k = 0; k < 3; k++) p[k] = (uint8_t)((c >> 5 * k & 31) << 3);
        }
    *out = (PeImage){w, h, s->rgba};
    return 1;
}

static int hd_check_side(const int (*p)[2], int a, int b, int x, int y) {
    const int d = (p[b][0] - p[a][0]) * (y - p[a][1]) - (p[b][1] - p[a][1]) * (x - p[a][0]);
    return d > 0 ? 1 : d < 0 ? -1 : 0;
}
static int hd_check_in(const int (*p)[2], int a, int b, int c, int x, int y) {
    const int s[3] = {hd_check_side(p, a, b, x, y), hd_check_side(p, b, c, x, y), hd_check_side(p, c, a, x, y)};
    return (s[0] >= 0 && s[1] >= 0 && s[2] >= 0) || (s[0] <= 0 && s[1] <= 0 && s[2] <= 0);
}

/* Texels drawn; -1: can't be HD; -2: a fault. *wrong: HD pixels that aren't the source's colour. *off: mean
 * difference from the costume's own colours, 0-255. */
static long hd_check_model(const PeImpModel *m, int zoom, long *wrong, double *off) {
    int cap = 0, nf = 0, pages = 0, rects = 0;
    long texels = -2;
    double sum = 0;
    char why[200];
    HdCheckSource src = {m, zoom, -1, NULL};
    *wrong = 0, *off = 0;
    for (uint32_t p = 0; p < m->parts; p++) cap += (int)(m->part[p].tris + m->part[p].quads);
    PeSkinFace *fs = calloc((size_t)cap + 1, sizeof *fs), *on = calloc((size_t)cap + 1, sizeof *on);
    int *pal_of = calloc((size_t)cap + 1, sizeof *pal_of);
    static uint16_t words[64 * 255], pal[512];
    uint8_t *record = NULL;
    PeSkinHdRect *r = NULL;
    size_t size = 0;
    if (!fs || !on || !pal_of) goto done;
    for (uint32_t p = 0; p < m->parts; p++) {
        for (uint32_t i = 0; i < m->part[p].quads; i++) fs[nf].f = &m->part[p].quad[i], fs[nf++].corners = 4;
        for (uint32_t i = 0; i < m->part[p].tris; i++) fs[nf].f = &m->part[p].tri[i], fs[nf++].corners = 3;
    }
    if (pe_skin_atlas_fit(m, fs, nf, PE_SKIN_ATLAS_PAGES, &pages, why, sizeof why)) goto done;
    record = pe_skin_hd_record(fs, nf, &size);
    if (!record) { if (!size) texels = -1; goto done; }
    uint8_t *meta = calloc(8 + size, 1);
    if (!meta) goto done;
    memcpy(meta + 8, record, size);
    r = pe_skin_hd_read(meta, 8 + size, pages, &rects);
    free(meta);
    if (!r) goto done;
    texels = 0;
    for (int g = 0; g < pages; g++) {
        int n = 0, groups;
        PeImage hd;
        for (int i = 0; i < nf; i++) if (fs[i].page == g) on[n++] = fs[i];
        if (pe_skin_build_atlas_4bpp(m, on, n, words, pal, pal_of, &groups) || !pe_skin_hd_page(r, rects, g, hd_check_column, &src, &hd)) { texels = -2; goto done; }
        for (int i = 0; i < n; i++) {
            int p[4][2], lo[2] = {999, 999}, hi[2] = {-1, -1};
            for (int k = 0; k < on[i].corners; k++) {
                pe_skin_face_atlas_xy(&on[i], k, &p[k][0], &p[k][1]);
                for (int c = 0; c < 2; c++) lo[c] = p[k][c] < lo[c] ? p[k][c] : lo[c], hi[c] = p[k][c] > hi[c] ? p[k][c] : hi[c];
            }
            for (int y = lo[1]; y <= hi[1]; y++)
                for (int x = lo[0]; x <= hi[0]; x++) {
                    if (!hd_check_in((const int (*)[2])p, 0, 1, 2, x, y) &&
                        (on[i].corners == 3 || !hd_check_in((const int (*)[2])p, 1, 3, 2, x, y))) continue;
                    const unsigned from = m->pal[on[i].row][m->image[(size_t)(y - on[i].dy) * m->w + (size_t)(x - on[i].dx)]];
                    const unsigned own = pal[(pal_of[i] / 16) * 256 + (pal_of[i] % 16) * 16 + (words[y * 64 + x / 4] >> 4 * (x % 4) & 15)];
                    if (!from) continue;
                    texels++;
                    for (int s = 0; s < PE_SKIN_HD_SCALE * PE_SKIN_HD_SCALE; s++) {
                        const uint8_t *q = hd.rgba + ((size_t)(y * PE_SKIN_HD_SCALE + s / PE_SKIN_HD_SCALE) * (size_t)hd.w +
                                                      (size_t)(x * PE_SKIN_HD_SCALE + s % PE_SKIN_HD_SCALE)) * 4;
                        int bad = 0;
                        for (int k = 0; k < 3; k++) bad |= q[k] != (from >> 5 * k & 31) << 3;
                        *wrong += bad;
                        for (int k = 0; k < 3; k++) sum += abs((int)q[k] - (int)((own >> 5 * k & 31) << 3)) / (3.0 * PE_SKIN_HD_SCALE * PE_SKIN_HD_SCALE);
                    }
                }
        }
        free(hd.rgba);
    }
    if (texels) *off = sum / (double)texels;
done:
    free(fs), free(on), free(pal_of), free(record), free(r), free(src.rgba);
    return texels;
}
#endif
