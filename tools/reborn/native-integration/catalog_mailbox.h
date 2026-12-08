#ifndef REBORN_CATALOG_MAILBOX_H
#define REBORN_CATALOG_MAILBOX_H
#include "catalog_wire.h"
/* Single newest decoded snapshot, owned by the mailbox until taken.
 * Producer may decode off the render thread. Only the renderer takes,
 * publishes, and acknowledges. Profile changes invalidate old submissions. */
int rb_catalog_begin(uint64_t generation);
int rb_catalog_offer(RebornCatalog *owned);
int rb_catalog_take(uint64_t *generation, RebornCatalog *out);
void rb_catalog_ack(uint64_t generation,uint64_t sequence);
void rb_catalog_applied(uint64_t *generation,uint64_t *sequence);
#endif
