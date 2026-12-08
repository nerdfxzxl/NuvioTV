#include "catalog_mailbox.h"
#include <pthread.h>
#include <string.h>
static pthread_mutex_t lock=PTHREAD_MUTEX_INITIALIZER;
static uint64_t generation, offered, applied;
static RebornCatalog pending;
int rb_catalog_begin(uint64_t g) {
    RebornCatalog old={0};
    pthread_mutex_lock(&lock);
    int ok=g>generation && g<=INT64_MAX;
    if(ok) {
        old=pending; memset(&pending,0,sizeof pending);
        generation=g; offered=applied=0;
    }
    pthread_mutex_unlock(&lock);
    reborn_catalog_free(&old);
    return ok;
}
int rb_catalog_offer(RebornCatalog *owned) {
    if(!owned) return 0;
    RebornCatalog old={0};
    pthread_mutex_lock(&lock);
    int ok=generation && owned->generation==generation &&
        owned->sequence>offered && owned->sequence<=INT64_MAX;
    if(ok) {
        old=pending; pending=*owned;
        memset(owned,0,sizeof *owned);
        offered=pending.sequence;
    }
    pthread_mutex_unlock(&lock);
    reborn_catalog_free(&old);
    return ok;
}
int rb_catalog_take(uint64_t *g,RebornCatalog *out) {
    pthread_mutex_lock(&lock);
    *g=generation;
    int ok=pending.sequence!=0;
    if(ok) { *out=pending; memset(&pending,0,sizeof pending); }
    pthread_mutex_unlock(&lock);
    return ok;
}
void rb_catalog_ack(uint64_t g,uint64_t seq) {
    pthread_mutex_lock(&lock);
    if(g==generation && seq<=offered && seq>applied) applied=seq;
    pthread_mutex_unlock(&lock);
}
void rb_catalog_applied(uint64_t *g,uint64_t *seq) {
    pthread_mutex_lock(&lock);
    *g=generation; *seq=applied;
    pthread_mutex_unlock(&lock);
}
