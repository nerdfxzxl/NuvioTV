#include "art_cache.h"
#include <pthread.h>
#include <stdlib.h>
#include <string.h>
#include <limits.h>
#define CAP 512
#define BUCKETS 1024
#define QUEUE 128
#define HOT_FRAMES 8
#define HOT_MS 200
#define CARD_LIMIT 640
#define HERO_LIMIT 1920
#define WORKERS_MAX 4
enum {EMPTY,QUEUED,DECODING,DECODED,UPLOADING,READY,FAILED};
typedef struct {
    char *key;int state,priority,limit,loaded_limit,failures,y,next;
    uint64_t used,frame,seen,retry,queued;
    RhPixels px;RhArtTexture tex;GLuint upload;float focal_x;
    size_t bytes,reserved;
} Entry;
struct RhArtCache {
    RhGles *gl;RhArtDecode decode;void *user;
    pthread_mutex_t lock;pthread_cond_t cv;pthread_t workers[WORKERS_MAX];int stop,started;
    uint64_t now,frame,serial;size_t gpu,cpu,gpu_budget,cpu_budget;
    Entry e[CAP];int buckets[BUCKETS],pending;
};
static unsigned bucket(const char *key){
    uint32_t h=2166136261u;
    for(;*key;key++)h=(h^(unsigned char)*key)*16777619u;
    return h&(BUCKETS-1);
}
static int pending_state(int s){return s>=QUEUED&&s<=UPLOADING;}
static void state_set(RhArtCache *c,Entry *e,int s){
    c->pending+=pending_state(s)-pending_state(e->state);e->state=s;
}
static void unlink_entry(RhArtCache *c,Entry *e){
    if(!e->key)return;
    int *link=&c->buckets[bucket(e->key)],id=(int)(e-c->e)+1;
    while(*link&&*link!=id)link=&c->e[*link-1].next;
    if(*link)*link=e->next;
}
static size_t pix_bytes(int w,int h){
    return w>0&&h>0&&w<=4096&&h<=4096?(size_t)w*(size_t)h*4:0;
}
static void drop_px(RhArtCache *c,Entry *e){
    free(e->px.pixels);e->px=(RhPixels){0};c->cpu-=e->reserved;e->reserved=0;
    pthread_cond_broadcast(&c->cv);
}
static void drop_entry(RhArtCache *c,Entry *e){
    if(e->tex.tex)glDeleteTextures(1,&e->tex.tex);
    if(e->upload)glDeleteTextures(1,&e->upload);
    if(e->tex.tex)rh_gl_forget_texture(c->gl);
    else if(e->upload)c->gl->texture=~(GLuint)0;
    c->gpu-=e->bytes;unlink_entry(c,e);state_set(c,e,EMPTY);
    drop_px(c,e);free(e->key);memset(e,0,sizeof *e);
}
static int hot(RhArtCache *c,Entry *e){
    return c->frame-e->frame<=HOT_FRAMES||c->now-e->seen<=HOT_MS;
}
static int evict(RhArtCache *c,int exclude){
    int best=-1;
    for(int i=0;i<CAP;i++){
        Entry *e=&c->e[i];
        if(i==exclude||hot(c,e)||(e->state!=READY&&e->state!=FAILED))continue;
        if(best<0||e->used<c->e[best].used)best=i;
    }
    if(best>=0)drop_entry(c,&c->e[best]);
    return best;
}
static void fail(RhArtCache *c,Entry *e){
    drop_px(c,e);state_set(c,e,FAILED);if(e->failures<3)e->failures++;
    /* Match tex_cache.c network backoff: never abandon a visible title for
     * the whole session after a temporary provider/network failure. */
    e->retry=c->now+(e->failures==1?2000:e->failures==2?10000:60000);
}
static size_t reserve_bytes(RhArtCache *c,int limit){
    size_t n=(size_t)limit*(size_t)limit*4;
    return n<c->cpu_budget?n:c->cpu_budget;
}
static void enqueue(RhArtCache *c,Entry *e){state_set(c,e,QUEUED);e->queued=++c->serial;
}
/* Estimate an interesting horizontal region once, off the render thread.
 * Local color contrast in the upper/middle image is a lightweight saliency proxy. */
static float focal_x(RhPixels p){
    if(!p.pixels||p.w<16||p.h<16||p.w<=p.h)return .5f;
    float weight=0,weighted=0;
    for(int y=2;y<13;y++)for(int x=1;x<23;x++){
        size_t a=((size_t)(y*p.h/16)*p.w+x*p.w/24)*4;
        size_t b=((size_t)(y*p.h/16)*p.w+(x+1)*p.w/24)*4;
        size_t d=((size_t)((y+1)*p.h/16)*p.w+x*p.w/24)*4;
        float w=0;for(int c=0;c<3;c++)w+=abs(p.pixels[a+c]-p.pixels[b+c])+abs(p.pixels[a+c]-p.pixels[d+c]);
        w*=w;weight+=w;weighted+=w*(x+.5f)/24.f;
    }
    float f=weight>0?weighted/weight:.5f;return f<.15f?.15f:f>.85f?.85f:f;
}
static void *worker(void *arg){
    RhArtCache *c=arg;pthread_mutex_lock(&c->lock);
    while(!c->stop){
        int best=-1;
        for(int i=0;i<CAP;i++){
            Entry *e=&c->e[i];
            if(e->state!=QUEUED||reserve_bytes(c,e->limit)>c->cpu_budget-c->cpu)continue;
            /* Legacy tirarFila: urgency first, stable FIFO on ties. */
            int level=hot(c,e)*8+e->priority;
            if(best<0||level>hot(c,&c->e[best])*8+c->e[best].priority||
                (level==hot(c,&c->e[best])*8+c->e[best].priority&&e->queued<c->e[best].queued))best=i;
        }
        if(best<0){pthread_cond_wait(&c->cv,&c->lock);continue;}
        Entry *e=&c->e[best];int limit=e->limit;const char *key=e->key;
        e->reserved=reserve_bytes(c,limit);c->cpu+=e->reserved;
        state_set(c,e,DECODING);pthread_mutex_unlock(&c->lock);
        RhPixels px=c->decode(c->user,key,limit);
        float focal=pix_bytes(px.w,px.h)&&px.w<=limit&&px.h<=limit?focal_x(px):.5f;
        pthread_mutex_lock(&c->lock);
        size_t bytes=pix_bytes(px.w,px.h);
        if(!px.pixels||!bytes||px.w>limit||px.h>limit||bytes>e->reserved){
            free(px.pixels);fail(c,e);continue;
        }
        c->cpu-=e->reserved-bytes;e->px=px;e->focal_x=focal;e->reserved=bytes;e->loaded_limit=limit;state_set(c,e,DECODED);e->y=0;
        pthread_cond_broadcast(&c->cv);
    }
    pthread_mutex_unlock(&c->lock);return NULL;
}
RhArtCache *rh_art_create(RhGles *gl,size_t gpu,size_t cpu,RhArtDecode decode,void *user){
    if(!gl||!gpu||!cpu||!decode)return NULL;
    RhArtCache *c=calloc(1,sizeof *c);if(!c)return NULL;
    c->gl=gl;c->gpu_budget=gpu;c->cpu_budget=cpu;c->decode=decode;c->user=user;
    if(pthread_mutex_init(&c->lock,NULL)){free(c);return NULL;}
    if(pthread_cond_init(&c->cv,NULL)){pthread_mutex_destroy(&c->lock);free(c);return NULL;}
    /* Legacy uses 2 decode / up to 4 network threads. Coil combines the
     * stages in one callback; adapt the pool to the bounded Android budget. */
    int count=cpu>=48u*1024u*1024u?4:cpu>=16u*1024u*1024u?2:1;
    for(int i=0;i<count;i++){
        if(pthread_create(&c->workers[i],NULL,worker,c))break;
        c->started++;
    }
    if(!c->started){pthread_cond_destroy(&c->cv);pthread_mutex_destroy(&c->lock);free(c);return NULL;}
    return c;
}
void rh_art_destroy_context(RhArtCache *c,int valid){
    if(!c)return;
    pthread_mutex_lock(&c->lock);c->stop=1;pthread_cond_broadcast(&c->cv);pthread_mutex_unlock(&c->lock);
    for(int i=0;i<c->started;i++)pthread_join(c->workers[i],NULL);
    for(int i=0;i<CAP;i++){
        if(!valid){c->e[i].tex.tex=0;c->e[i].upload=0;}
        drop_entry(c,&c->e[i]);
    }
    pthread_cond_destroy(&c->cv);pthread_mutex_destroy(&c->lock);free(c);
}
void rh_art_destroy(RhArtCache *c){rh_art_destroy_context(c,1);}
void rh_art_begin(RhArtCache *c,uint64_t now){
    pthread_mutex_lock(&c->lock);c->now=now;c->frame++;
    /* Cold queued work is abandoned before spending network/decode time. */
    for(int i=0;i<CAP;i++)if(c->e[i].state!=EMPTY&&!hot(c,&c->e[i])){
        if(c->e[i].state==QUEUED)drop_entry(c,&c->e[i]);
        else c->e[i].priority=0;
    }
    pthread_mutex_unlock(&c->lock);
}
RhArtTexture rh_art_request(RhArtCache *c,const char *key,int hero,int priority){
    RhArtTexture out={0};if(!c||!key||!*key||strlen(key)>8192)return out;
    pthread_mutex_lock(&c->lock);
    unsigned hash=bucket(key);int slot=-1;
    for(int link=c->buckets[hash];link;link=c->e[link-1].next)
        if(!strcmp(c->e[link-1].key,key)){slot=link-1;break;}
    int limit=hero?HERO_LIMIT:CARD_LIMIT;
    if(slot<0){
        if(c->pending>=QUEUE){
            int victim=-1;
            if(priority>=3)for(int i=0;i<CAP;i++){
                Entry *v=&c->e[i];
                if(v->state==QUEUED&&v->priority<priority&&!v->tex.tex&&
                    (victim<0||v->priority<c->e[victim].priority||
                    (v->priority==c->e[victim].priority&&v->queued<c->e[victim].queued)))victim=i;
            }
            if(victim<0)goto done;
            drop_entry(c,&c->e[victim]);
        }
        for(int i=0;i<CAP;i++)if(c->e[i].state==EMPTY){slot=i;break;}
        if(slot<0)slot=evict(c,-1);
        if(slot<0)goto done;
        Entry *e=&c->e[slot];size_t len=strlen(key)+1;e->key=malloc(len);if(!e->key)goto done;
        memcpy(e->key,key,len);e->next=c->buckets[hash];c->buckets[hash]=slot+1;e->limit=limit;enqueue(c,e);
    }
    Entry *e=&c->e[slot];e->used=++c->serial;e->frame=c->frame;e->seen=c->now;
    if(priority>e->priority)e->priority=priority;
    if(limit>e->limit)e->limit=limit;
    if(e->state==READY&&e->loaded_limit<e->limit&&c->pending<QUEUE)enqueue(c,e);
    if(e->state==FAILED&&c->now>=e->retry&&c->pending<QUEUE)enqueue(c,e);
    if(e->state==QUEUED)pthread_cond_broadcast(&c->cv);
    out=e->tex;
done:pthread_mutex_unlock(&c->lock);return out;
}
int rh_art_pump(RhArtCache *c,size_t budget){
    if(!c||!budget||pthread_mutex_trylock(&c->lock))return 0;
    int best=-1;
    for(int i=0;i<CAP;i++){
        Entry *e=&c->e[i];if(e->state!=DECODED&&e->state!=UPLOADING)continue;
        if(e->state==UPLOADING){best=i;break;}
        if(best<0||e->priority>c->e[best].priority||(e->priority==c->e[best].priority&&e->queued<c->e[best].queued))best=i;
    }
    if(best<0){pthread_mutex_unlock(&c->lock);return 0;}
    Entry *e=&c->e[best];size_t bytes=e->reserved;
    if(e->state==DECODED){
        while(bytes>c->gpu_budget-c->gpu&&evict(c,best)>=0){}
        if(bytes>c->gpu_budget-c->gpu){fail(c,e);pthread_mutex_unlock(&c->lock);return 0;}
        glGenTextures(1,&e->upload);glBindTexture(GL_TEXTURE_2D,e->upload);
        glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA,e->px.w,e->px.h,0,GL_RGBA,GL_UNSIGNED_BYTE,NULL);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
        state_set(c,e,UPLOADING);
    }
    glBindTexture(GL_TEXTURE_2D,e->upload);
    size_t stride=(size_t)e->px.w*4;int lines=(int)(budget/stride);
    if(lines<1)lines=1;
    if(lines>e->px.h-e->y)lines=e->px.h-e->y;
    glTexSubImage2D(GL_TEXTURE_2D,0,0,e->y,e->px.w,lines,GL_RGBA,GL_UNSIGNED_BYTE,e->px.pixels+(size_t)e->y*stride);
    /* An unpublished partial upload cannot change visible glass content. */
    c->gl->texture=~(GLuint)0;
    if(glGetError()!=GL_NO_ERROR||!e->upload){
        if(e->upload)glDeleteTextures(1,&e->upload);
        e->upload=0;fail(c,e);pthread_mutex_unlock(&c->lock);return 0;
    }
    e->y+=lines;
    if(e->y==e->px.h){
        if(e->tex.tex)glDeleteTextures(1,&e->tex.tex);
        c->gpu-=e->bytes;e->bytes=bytes;c->gpu+=bytes;
        e->tex=(RhArtTexture){e->upload,e->px.w,e->px.h,e->focal_x};e->upload=0;
        drop_px(c,e);state_set(c,e,READY);e->failures=0;rh_gl_forget_texture(c->gl);
    }
    pthread_mutex_unlock(&c->lock);return 1;
}
size_t rh_art_gpu_bytes(RhArtCache *c){pthread_mutex_lock(&c->lock);size_t bytes=c->gpu;pthread_mutex_unlock(&c->lock);return bytes;}
