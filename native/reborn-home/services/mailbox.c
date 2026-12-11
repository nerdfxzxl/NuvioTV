#include "mailbox.h"
#include <string.h>
int rh_mailbox_init(RhCatalogMailbox *m){memset(m,0,sizeof *m);return pthread_mutex_init(&m->lock,NULL)==0;}
void rh_mailbox_destroy(RhCatalogMailbox *m){rh_catalog_free(m->pending);pthread_mutex_destroy(&m->lock);}
int rh_mailbox_begin(RhCatalogMailbox *m,uint64_t epoch){
    pthread_mutex_lock(&m->lock);
    if(!epoch||epoch<=m->epoch){pthread_mutex_unlock(&m->lock);return 0;}
    RhServiceCatalog *old=m->pending;m->pending=NULL;m->epoch=epoch;m->offered=0;
    pthread_mutex_unlock(&m->lock);rh_catalog_free(old);return 1;
}
int rh_mailbox_offer(RhCatalogMailbox *m,RhServiceCatalog *c){
    if(!c)return 0;
    pthread_mutex_lock(&m->lock);
    if(c->epoch!=m->epoch||c->revision<=m->offered){
        pthread_mutex_unlock(&m->lock);rh_catalog_free(c);return 0;
    }
    RhServiceCatalog *old=m->pending;m->pending=c;m->offered=c->revision;
    pthread_mutex_unlock(&m->lock);rh_catalog_free(old);return 1;
}
RhServiceCatalog *rh_mailbox_take(RhCatalogMailbox *m,uint64_t *epoch){
    pthread_mutex_lock(&m->lock);*epoch=m->epoch;RhServiceCatalog *c=m->pending;m->pending=NULL;
    pthread_mutex_unlock(&m->lock);return c;
}
int rh_service_apply(RhCatalogMailbox *m,RhRenderSession *s,RhServiceCatalog **active){
    uint64_t epoch;RhServiceCatalog *next=rh_mailbox_take(m,&epoch);
    if(*active&&(*active)->epoch!=epoch){
        RhRenderConfig cfg=s->config;rh_render_reset(s,&cfg);rh_catalog_free(*active);*active=NULL;
    }
    if(!next)return 0;
    if(!rh_catalog_prepare(next,&s->config)||!rh_render_publish(s,&next->home,next->configs)){
        rh_catalog_free(next);return 0;
    }
    if(next->restore_row>=0)(void)rh_render_restore(s,next->restore_row,next->restore_col);
    rh_catalog_free(*active);*active=next;return 1;
}
