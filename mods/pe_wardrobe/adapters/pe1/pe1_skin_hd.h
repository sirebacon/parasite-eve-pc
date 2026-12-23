#ifndef PE1_SKIN_HD_H
#define PE1_SKIN_HD_H
/* The worn costume in HD: when a mod has HD pictures of the model it was built from ("model_pictures",
 * host/pe_model_hd.h), its pages are put together from them (pe_skin_hd.h) and laid on its texture in the
 * shared texture memory. Nothing of the costume changes: with none, or at 1x, its own texture shows.
 *
 * A costume's page has up to 32 palettes in one area, so its picture is for whichever a face uses. All its
 * pages are HD or none is. Static, as pe1_skin_texture.h: included by the loader and by its test. */
#include "pe1_skin_rows.h"
#include "../../../host/pe_model_hd.h"
#include "../../pe_skin_hd.h"

enum { PE_SKIN_HD_AGAIN = 120 };             /* frames before asking for room again */

typedef struct { const PeModelPicturesApi *api; const char *asset; PeImage last; } PeSkinHdSource;

static int pe_skin_hd_column(void *ctx, int column, PeImage *out) {
    PeSkinHdSource *s = ctx;
    if (s->last.rgba) s->api->release(&s->last);
    s->last.rgba = NULL;
    if (!s->api->picture(s->asset, column, &s->last)) { s->last.rgba = NULL; return 0; }
    *out = s->last;
    return 1;
}

/* Each frame it is worn. Does its work once, and again when its texture, the renderer or the pictures change. */
static void pe_skin_hd_show(PeSkin *k) {
    const PeModelPicturesApi *api = (const PeModelPicturesApi *)pe_service_get(PE_MODEL_PICTURES, PE_MODEL_PICTURES_VERSION);
    PeModelHd *hd = &k->hd;
    const unsigned version = api && k->hd_rects && k->hd_asset[0] ? api->version() : 0;
    const int there = hd->texture == k->texture.handle && hd->version == version &&
                      (!hd->kept || pe_tex_hd_count(&k->texture) >= hd->kept);
    if (there && (!hd->wait || --hd->wait)) return;
    const int had = hd->texture == k->texture.handle && hd->kept;
    *hd = (PeModelHd){.texture = k->texture.handle, .version = version};
    if ((!had && !version) || !pe_tex_hd(&k->texture, NULL) || !version) return;
    PeImage page[PE_SKIN_PAGES_MAX] = {{0, 0, NULL}};
    PeSkinHdSource from = {api, k->hd_asset, {0, 0, NULL}};
    int made = 0;
    while (made < k->pages && pe_skin_hd_page(k->hd_rects, k->hd_count, made, pe_skin_hd_column, &from, &page[made])) ++made;
    if (from.last.rgba) api->release(&from.last);
    for (int p = 0; made == k->pages && p < made; ++p) {
        /* the texture is held as 8-bit: a page of 256 4-bit texels is 128 of its own */
        const PeTexHd part = {.struct_size = sizeof part, .x = p * PE_SKIN_PAGE_W * 2, .w = PE_SKIN_PAGE_W * 2, .h = PE_SKIN_HD_PAGE_H,
                              .clut_row = PE_TEX_HD_ANY_PALETTE, .rgba = page[p].rgba, .width = page[p].w, .height = page[p].h,
                              .pitch = page[p].w * 4};
        if (pe_tex_hd(&k->texture, &part) > 0) { ++hd->kept; continue; }
        pe_tex_hd(&k->texture, NULL);
        hd->kept = 0, hd->wait = PE_SKIN_HD_AGAIN;
        break;
    }
    for (int p = 0; p < made; ++p) free(page[p].rgba);
    pe_log("skin", "%s: %s", k->folder, hd->kept ? "in HD" : hd->wait ? "no room for its HD pictures now" : "no HD pictures of all of it");
}

static void pe_skin_hd_forget(PeSkin *k) {
    free(k->hd_rects);
    k->hd_rects = NULL, k->hd_count = 0, k->hd_asset[0] = 0;
    k->hd = (PeModelHd){0};
}
#endif
