#ifndef RH_SERVICE_MAILBOX_H
#define RH_SERVICE_MAILBOX_H
#include "catalog.h"
#include <pthread.h>
typedef struct {
    pthread_mutex_t lock;
    uint64_t epoch,offered;
    RhServiceCatalog *pending;
} RhCatalogMailbox;
int rh_mailbox_init(RhCatalogMailbox *m);
void rh_mailbox_destroy(RhCatalogMailbox *m);
int rh_mailbox_begin(RhCatalogMailbox *m,uint64_t epoch);
/* Takes ownership on success AND failure. Only newest revision retained. */
int rh_mailbox_offer(RhCatalogMailbox *m,RhServiceCatalog *owned);
RhServiceCatalog *rh_mailbox_take(RhCatalogMailbox *m,uint64_t *epoch);
/* Renderer calls on its own thread; resets the session before switching profile.
 * Active storage remains alive until replacement is successfully published. */
int rh_service_apply(RhCatalogMailbox *m,RhRenderSession *session,RhServiceCatalog **active);
#endif
