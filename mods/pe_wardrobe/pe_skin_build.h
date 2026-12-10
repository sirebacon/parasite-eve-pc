#ifndef PE_SKIN_BUILD_H
#define PE_SKIN_BUILD_H
/* The skins module's builder target: a source model fitted onto Aya's skeleton, written as the
 * skin loader's files. Import mode only. Ported from tools/re2-skin/build_re2_skin.py (PR #4);
 * every file but texture.bin comes out byte for byte the same (texture.bin differs only in the
 * colour reduction: ours replaces Pillow's median cut). */
#include "pe_imp.h"
#include "pe_imp_pe.h"
#include "pe_imp_rig.h"

typedef struct {
    PeImpBuf model, texture, day[8], rooms, meta;
    int vertices, quads, tris, groups, room_rows;
    double stretch;          /* the most a limb part was stretched along its bone to fit, |log k| (0: none) */
    int bound;               /* vertices bound across a joint to the bone beyond it (PeSkinFitOptions.bind) */
    double narrowest;        /* the smallest width a part was narrowed to, share of its own (1: none) */
    char log[512];
} PeSkinOut;

/* Aya's skeleton by joint, g_pe1_skeleton, is declared in pe_imp_pe.h. */

/* rig: a guest's (joints), resolved onto g_pe1_skeleton here. normals: Aya's 240-entry normal table (g_RenderNormalTable: x, y, z, pad). prog may be NULL:
 * it hears each step and the room scan, the slow part. */
int pe_skin_build(PeImpPe *pe, const PeImpModel *src, const PeImpRig *rig, const int16_t (*normals)[4],
                  const PeImpProgress *prog, PeSkinOut *out, char *why, size_t n);
/* How the fit is made (pe_skin_build_with). Zeroed (or NULL): as pe_skin_build, the rigid fit
 * tools/re2-skin makes, every part stretched to Aya's bone lengths. */
typedef struct {
    /* 1: the costume keeps its own proportions. Its upper arms, forearms, thighs and shins get their
     * lengths from the model (at the fit's scale), written into model.bin, and the parts
     * are fitted onto that skeleton; Aya's animations play on it as they are. Her hip height is
     * kept (each leg's thigh and shin share her leg's length), so she stands on the floor. */
    int proportions;
    double min, max;      /* each length within these shares of Aya's (0: 0.7 and 1.4) */
    /* 1: vertices are bound across joints (stage 5). A part's vertices past a joint go to the bone
     * beyond it, so the faces between them stretch as Aya bends instead of the parts opening:
     * elbows and knees both ways, a forearm's or shin's end onto the hand or foot, and the top of an
     * upper arm or thigh onto the body. The renderer draws a face from vertices on any bones. */
    int bind;
    /* 1: the body and limb parts are sized across to Aya's (stage 6): a part wider than her mesh for
     * its bone, by more than `clearance` (0: 1.15), is narrowed on that axis to it, toward her
     * mesh's middle, never below 0.6 of its own width. Wider parts are what her arms clip into;
     * narrower ones are left as they are. The head, hands and feet keep their size. */
    int width;
    double clearance;
} PeSkinFitOptions;
int pe_skin_build_with(PeImpPe *pe, const PeImpModel *src, const PeImpRig *rig, const int16_t (*normals)[4],
                       const PeSkinFitOptions *opt, const PeImpProgress *prog, PeSkinOut *out, char *why, size_t n);
void pe_skin_files_free(PeSkinOut *f);
/* The files in a folder (model.bin, texture.bin, day1-8.bin, rooms.bin, meta.bin). */
int pe_skin_write(const PeSkinOut *f, const char *folder, char *why, size_t n);
/* Register the skins builder target with the importer (the Wardrobe's init). */
int pe_skin_target_register(void);

#endif
