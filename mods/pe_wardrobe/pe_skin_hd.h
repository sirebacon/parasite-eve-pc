#ifndef PE_SKIN_HD_H
#define PE_SKIN_HD_H
/* A built costume's texture pages in HD, from HD pictures of the model it was built from.
 *
 * A model's picture is columns 128 texels wide and 256 rows high, each with a palette of its own, and HD
 * pictures come one per column. The costume builder moves the pieces of that picture about and reduces their
 * colours, so an HD column doesn't lie over a costume page. The builder therefore records where each face's
 * texels came from, and the pages are put together again from the HD columns when the costume is worn.
 *
 * The record is a chunk at the end of meta.bin: "HDSR", a count (u32), then PeSkinHdRect's fields as 10 bytes
 * each. A costume without one, or with a face that isn't in its column's palette, stays as it is.
 *
 * No game, file or renderer in here. */
#include <stddef.h>
#include <stdint.h>

#include "pe_image.h"

struct PeSkinFace;                           /* pe_skin_quant.h, for the builder */

enum { PE_SKIN_HD_PAGE_W = 256, PE_SKIN_HD_PAGE_H = 255,    /* a page's texels: none is read from its last row */
       PE_SKIN_HD_SCALE = 4,                      /* HD pixels a texel, each way */
       PE_SKIN_HD_COLUMN = 128, PE_SKIN_HD_ROWS = 256 };

typedef struct {
    uint8_t page, column;    /* the costume's page; the model's column, from its first */
    int x, y, w, h;          /* texels of the page */
    int sx, sy;              /* where they came from, in the column */
} PeSkinHdRect;

/* The chunk for a costume's faces, each on its final page: malloc'd, *size bytes. NULL with *size 0: these
 * can't be shown in HD (a face with another column's palette, or across two); with *size 1: out of memory. */
uint8_t *pe_skin_hd_record(const struct PeSkinFace *fs, int nf, size_t *size);

/* The rects in a meta.bin (malloc'd, *count of them), or NULL: none, or not a sound chunk for `pages` pages. */
PeSkinHdRect *pe_skin_hd_read(const uint8_t *meta, size_t size, int pages, int *count);

/* The model's column in HD, the whole of it: 1 and *out, valid until the next call, or 0. */
typedef int (*PeSkinHdColumn)(void *ctx, int column, PeImage *out);

/* Page `page` in HD: PE_SKIN_HD_PAGE_W x PE_SKIN_HD_PAGE_H texels at PE_SKIN_HD_SCALE, malloc'd. 0 if a column it needs
 * isn't there (or no memory): a page is all HD or not at all. */
int pe_skin_hd_page(const PeSkinHdRect *rects, int count, int page, PeSkinHdColumn column, void *ctx, PeImage *out);

#endif
