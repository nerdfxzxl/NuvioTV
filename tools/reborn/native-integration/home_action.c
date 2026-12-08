#include "home_action.h"
#include <pthread.h>
#include <string.h>
static pthread_mutex_t lock=PTHREAD_MUTEX_INITIALIZER;
static RbHomeAction pending;
int rb_action_offer(const RbHomeAction *a) {
    if(!a || !a->generation || !a->sequence || !a->kind) return 0;
    pthread_mutex_lock(&lock);
    int ok=!pending.kind;
    if(ok) pending=*a;
    pthread_mutex_unlock(&lock);
    return ok;
}
int rb_action_take(RbHomeAction *a) {
    pthread_mutex_lock(&lock);
    int ok=pending.kind!=0;
    if(ok) { *a=pending; memset(&pending,0,sizeof pending); }
    pthread_mutex_unlock(&lock);
    return ok;
}
void rb_action_clear(void) {
    pthread_mutex_lock(&lock); memset(&pending,0,sizeof pending); pthread_mutex_unlock(&lock);
}
