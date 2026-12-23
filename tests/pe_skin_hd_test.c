/* A costume's pages in HD (pe_skin_hd.h): put together from a model's columns, on a made-up model whose pieces
 * the builder has to move; what can't be HD; and a damaged record. No discs. */
#include <stdio.h>

#include "pe_imp.h"
#include "pe_skin_hd_check.h"

static int s_fail;
#define CHECK(c) do { if (!(c)) { fprintf(stderr, "%s:%d: CHECK(%s)\n", __FILE__, __LINE__, #c); s_fail = 1; } } while (0)

enum { COLUMNS = 3, W = COLUMNS * 128, H = 256, FACES = 24 };
static uint8_t s_image[W * H];
static uint16_t s_pal[COLUMNS][256];
static PeImpFace s_quad[FACES];
static PeImpPart s_part = {.quad = s_quad, .quads = FACES};
static const PeImpModel s_model = {.parts = 1, .part = &s_part, .pal_rows = COLUMNS, .pal = s_pal, .w = W, .h = H, .image = s_image};

static void make(void) {
    for (int c = 0; c < COLUMNS; c++)
        for (int i = 0; i < 256; i++) s_pal[c][i] = (uint16_t)(1 + (i % 31) + ((i / 8 + 7 * c) % 32 << 5) + ((9 * c + 3) % 32 << 10));
    for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) s_image[y * W + x] = (uint8_t)(x / 3 + y / 5);
    for (int i = 0; i < FACES; i++) {                          /* 8 to a column, apart: each is moved on its own */
        const int c = i / 8, u = i % 2 * 60 + 4, v = i % 8 / 2 * 60 + 3, w = 30 + i, h = 20 + i;
        s_quad[i] = (PeImpFace){.uv = {{(uint8_t)u, (uint8_t)v}, {(uint8_t)(u + w), (uint8_t)v}, {(uint8_t)u, (uint8_t)(v + h)}, {(uint8_t)(u + w), (uint8_t)(v + h)}},
                                .clut = (uint16_t)((480 + c) << 6), .page = (uint16_t)(0x80 | (6 + c))};
    }
}

int main(void) {
    long wrong, texels;
    double off;
    make();
    for (int zoom = 1; zoom <= 8; zoom *= 2) {                 /* columns smaller and larger than the page's scale */
        texels = hd_check_model(&s_model, zoom, &wrong, &off);
        printf("columns x%d: %ld texels, %ld wrong pixels, %.1f from the costume's colours\n", zoom, texels, wrong, off);
        CHECK(texels > 20000 && wrong == 0 && off < 12);
    }

    PeSkinFace fs[FACES] = {{0}};
    size_t size;
    int pages, count;
    char why[200];
    for (int i = 0; i < FACES; i++) fs[i].f = &s_quad[i], fs[i].corners = 4;
    CHECK(!pe_skin_atlas_fit(&s_model, fs, FACES, PE_SKIN_ATLAS_PAGES, &pages, why, sizeof why));
    int moved = 0;
    for (int i = 0; i < FACES; i++) moved += fs[i].dx || fs[i].dy;
    CHECK(moved > FACES / 2);
    uint8_t *rec = pe_skin_hd_record(fs, FACES, &size), *meta = rec ? calloc(8 + size, 1) : NULL;
    CHECK(meta != NULL);
    if (!meta) return 1;
    memcpy(meta + 8, rec, size);
    PeSkinHdRect *r = pe_skin_hd_read(meta, 8 + size, pages, &count);
    CHECK(r && count == FACES);

    /* a page with a column the pack hasn't got isn't HD at all */
    HdCheckSource src = {&s_model, 4, 1, NULL};
    PeImage out;
    CHECK(r && !pe_skin_hd_page(r, count, 0, hd_check_column, &src, &out) && !out.rgba);
    CHECK(r && !pe_skin_hd_page(r, count, 7, hd_check_column, &src, &out) && !out.rgba);       /* nothing on it */
    free(r), free(src.rgba);

    /* records that aren't sound: cut short, too many, a page the costume hasn't, off the page or the column */
    CHECK(!pe_skin_hd_read(NULL, 0, 1, &count) && !pe_skin_hd_read(meta, 8, 1, &count) && count == 0);
    for (size_t cut = 1; cut < size; cut++) { r = pe_skin_hd_read(meta, 8 + size - cut, pages, &count); CHECK(!r); free(r); }
    meta[12]++; CHECK(!pe_skin_hd_read(meta, 8 + size, pages, &count)); meta[12]--;
    meta[16] = 9; CHECK(!pe_skin_hd_read(meta, 8 + size, pages, &count)); meta[16] = 0;
    { const uint8_t was = meta[18]; meta[18] = 250; CHECK(!pe_skin_hd_read(meta, 8 + size, pages, &count)); meta[18] = was; }
    { const uint8_t was = meta[22]; meta[22] = 127; CHECK(!pe_skin_hd_read(meta, 8 + size, pages, &count)); meta[22] = was; }
    free(rec), free(meta);

    /* a face in another column's palette, or across two: the costume keeps its own picture */
    fs[0].row = 1;
    CHECK(!pe_skin_hd_record(fs, FACES, &size) && size == 0);
    fs[0].row = 0;
    s_quad[0].uv[1][0] = s_quad[0].uv[3][0] = 140;
    CHECK(!pe_skin_hd_record(fs, FACES, &size) && size == 0);
    if (!s_fail) printf("costume pages in HD passed\n");
    return s_fail;
}
