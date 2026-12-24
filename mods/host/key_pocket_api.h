#ifndef KEY_POCKET_API_H
#define KEY_POCKET_API_H

/* "key_pocket" v1 (pe_qol): set the key item pocket aside while something else is played.
 *
 * The pocket (F1 > Inventory > Key item pocket) keeps Aya's unique keys out of her bag. A game played
 * through PE whose own keys share the bag with everything else can ask for the pocket to be set aside
 * while it plays: pocketed keys go back into the bag as space allows, a key found with the bag full is
 * still pocketed (so none is lost), and the Key Items row leaves her menu. Story checks see every key,
 * in the bag or in the pocket, as always. The player's own setting is never changed: once no one sets
 * the pocket aside, it works again as they left it. Several owners can set it aside at once; each one
 * lets go with on = 0. Nothing is saved: an owner sets it aside again when its game plays again.
 * Main thread only. */

#include <stddef.h>

#define PE_KEY_POCKET_SERVICE "key_pocket"
#define PE_KEY_POCKET_SERVICE_VERSION 1

typedef struct PeKeyPocketApi {
    size_t struct_size;
    /* Set the pocket aside for `owner` (on = 1), or let go of it (on = 0; nothing held: nothing to do).
     * 0, or -1 for no owner or no room for another owner. */
    int (*set_aside)(const char *owner, int on);
    /* 1 while any owner sets the pocket aside. */
    int (*aside)(void);
} PeKeyPocketApi;

#endif
