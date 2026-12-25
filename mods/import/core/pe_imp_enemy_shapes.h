#ifndef PE_IMP_ENEMY_SHAPES_H
#define PE_IMP_ENEMY_SHAPES_H
/* An enemy model's shapes: the morph targets its own game bends parts of it toward (a mouth that
 * opens) and the groups of faces whose texture it slides (eyes that look around). A source game's
 * reader emits them as a Record (schema PE_IMP_ENEMY_SHAPES_SCHEMA, ID "<model ID>/shapes") next to
 * the model; the host's enemies builder carries them into its pack. Game-neutral: the reader knows
 * where its game keeps them, the builder only matches them to the model's faces.
 *
 * Points and faces are found by what they hold, not by number (fitting can drop faces): a point by
 * its part, its position (as the model's faces have it, the part's own frame, source units) and,
 * when given, the texel a face corner there has; a face by its part, its corners' texels and its
 * first corner's position. A point's `base` is where its game starts it (it may differ from the
 * model's own vertex), and `to[t]` where target t takes it, all in the same frame.
 *
 * The bytes (little-endian): u16 targets, points, faces, 0; per point u8 part, flags (1: has a
 * texel), u, v, s16 key x y z, base x y z, then targets * s16 x y z; per face u8 part, group,
 * corners (3 or 4), 0, u8 uv[4][2], s16 first corner x y z. Header only: the reader (an add-on)
 * writes with it, the builder reads with it. */
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#define PE_IMP_ENEMY_SHAPES_SCHEMA "enemy.shapes"
#define PE_IMP_ENEMY_SHAPES_VERSION 1u
#define PE_IMP_ENEMY_SHAPES_TARGETS 8
#define PE_IMP_ENEMY_SHAPES_GROUPS 8
#define PE_IMP_ENEMY_SHAPES_POINTS 4096
#define PE_IMP_ENEMY_SHAPES_FACES 4096

typedef struct {
    uint8_t part, has_uv, uv[2];
    int16_t key[3], base[3], to[PE_IMP_ENEMY_SHAPES_TARGETS][3];
} PeImpShapePoint;
typedef struct {
    uint8_t part, group, corners, uv[4][2];
    int16_t v0[3];
} PeImpShapeFace;
typedef struct {
    unsigned targets, points, faces;
    PeImpShapePoint *point;
    PeImpShapeFace *face;
} PeImpEnemyShapes;

static inline size_t pe_imp_enemy_shapes_size(const PeImpEnemyShapes *s) {
    return 8 + (size_t)s->points * (16 + 6 * s->targets) + (size_t)s->faces * 18;
}

/* Writes the bytes into out (pe_imp_enemy_shapes_size of them): 0, or -1 (too many, or no room). */
static inline int pe_imp_enemy_shapes_encode(const PeImpEnemyShapes *s, uint8_t *out, size_t cap) {
    if (s->targets > PE_IMP_ENEMY_SHAPES_TARGETS || s->points > PE_IMP_ENEMY_SHAPES_POINTS ||
        s->faces > PE_IMP_ENEMY_SHAPES_FACES || pe_imp_enemy_shapes_size(s) > cap) return -1;
    uint8_t *o = out;
#define PE_SHAPES_W16(v) (o[0] = (uint8_t)((uint16_t)(v) & 255), o[1] = (uint8_t)((uint16_t)(v) >> 8), o += 2)
    PE_SHAPES_W16(s->targets), PE_SHAPES_W16(s->points), PE_SHAPES_W16(s->faces), PE_SHAPES_W16(0);
    for (unsigned i = 0; i < s->points; i++) {
        const PeImpShapePoint *p = &s->point[i];
        *o++ = p->part, *o++ = p->has_uv ? 1 : 0, *o++ = p->uv[0], *o++ = p->uv[1];
        for (int c = 0; c < 3; c++) PE_SHAPES_W16(p->key[c]);
        for (int c = 0; c < 3; c++) PE_SHAPES_W16(p->base[c]);
        for (unsigned t = 0; t < s->targets; t++)
            for (int c = 0; c < 3; c++) PE_SHAPES_W16(p->to[t][c]);
    }
    for (unsigned i = 0; i < s->faces; i++) {
        const PeImpShapeFace *f = &s->face[i];
        *o++ = f->part, *o++ = f->group, *o++ = f->corners, *o++ = 0;
        memcpy(o, f->uv, 8), o += 8;
        for (int c = 0; c < 3; c++) PE_SHAPES_W16(f->v0[c]);
    }
#undef PE_SHAPES_W16
    return 0;
}

static inline void pe_imp_enemy_shapes_free(PeImpEnemyShapes *s) {
    free(s->point), free(s->face);
    memset(s, 0, sizeof *s);
}

/* The bytes back (s's arrays malloc'd: pe_imp_enemy_shapes_free): 0, or -1 if they are broken. */
static inline int pe_imp_enemy_shapes_decode(const uint8_t *b, size_t size, PeImpEnemyShapes *s) {
    memset(s, 0, sizeof *s);
    if (!b || size < 8) return -1;
#define PE_SHAPES_R16(at) ((int16_t)((unsigned)(at)[0] | (unsigned)(at)[1] << 8))
    s->targets = (uint16_t)PE_SHAPES_R16(b), s->points = (uint16_t)PE_SHAPES_R16(b + 2), s->faces = (uint16_t)PE_SHAPES_R16(b + 4);
    if (s->targets > PE_IMP_ENEMY_SHAPES_TARGETS || s->points > PE_IMP_ENEMY_SHAPES_POINTS || s->faces > PE_IMP_ENEMY_SHAPES_FACES ||
        !s->targets != !s->points || pe_imp_enemy_shapes_size(s) != size) {
        memset(s, 0, sizeof *s);
        return -1;
    }
    s->point = s->points ? calloc(s->points, sizeof *s->point) : NULL;
    s->face = s->faces ? calloc(s->faces, sizeof *s->face) : NULL;
    if ((s->points && !s->point) || (s->faces && !s->face)) { pe_imp_enemy_shapes_free(s); return -1; }
    const uint8_t *at = b + 8;
    for (unsigned i = 0; i < s->points; i++) {
        PeImpShapePoint *p = &s->point[i];
        p->part = at[0], p->has_uv = at[1] & 1, p->uv[0] = at[2], p->uv[1] = at[3], at += 4;
        for (int c = 0; c < 3; c++, at += 2) p->key[c] = PE_SHAPES_R16(at);
        for (int c = 0; c < 3; c++, at += 2) p->base[c] = PE_SHAPES_R16(at);
        for (unsigned t = 0; t < s->targets; t++)
            for (int c = 0; c < 3; c++, at += 2) p->to[t][c] = PE_SHAPES_R16(at);
    }
    for (unsigned i = 0; i < s->faces; i++) {
        PeImpShapeFace *f = &s->face[i];
        f->part = at[0], f->group = at[1], f->corners = at[2], at += 4;
        memcpy(f->uv, at, 8), at += 8;
        for (int c = 0; c < 3; c++, at += 2) f->v0[c] = PE_SHAPES_R16(at);
        if ((f->corners != 3 && f->corners != 4) || f->group >= PE_IMP_ENEMY_SHAPES_GROUPS) { pe_imp_enemy_shapes_free(s); return -1; }
    }
#undef PE_SHAPES_R16
    return 0;
}

#endif
