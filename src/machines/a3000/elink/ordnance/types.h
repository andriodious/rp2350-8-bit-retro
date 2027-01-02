typedef struct {unsigned launches,active,ecm,received,cleared,impacts;} Weapons;
#ifdef LINK_SHIELD
#include "../shield/window.h"
#endif
static Weapons weapons,opponent;
static unsigned counted_a,counted_b;
