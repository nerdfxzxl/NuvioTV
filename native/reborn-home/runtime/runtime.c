#include "runtime.h"
#include "layout.h"
#include <SDL_ttf.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
struct RhRuntime {
    RhRenderSession session;
    RhCatalogMailbox mailbox;
    RhServiceCatalog *active;
    RhGles gl;
    RhArtCache *art;
    RhTextCache *text;
    RhRuntimeCallbacks cb;
    pthread_mutex_t identity_lock;
    uint64_t epoch,revision;
    int attached,ttf,hero;
    uint32_t hero_since;
    float radius;
};
static void identity(RhRuntime *r,uint64_t epoch,uint64_t rev){
    pthread_mutex_lock(&r->identity_lock);r->epoch=epoch;r->revision=rev;pthread_mutex_unlock(&r->identity_lock);
}
static RhPixels decode(void *user,const char *key,int limit){
    RhRuntime *r=user;uint64_t epoch,revision;
    pthread_mutex_lock(&r->identity_lock);epoch=r->epoch;revision=r->revision;pthread_mutex_unlock(&r->identity_lock);
    if(!epoch||!revision||!r->cb.artwork)return (RhPixels){0};
    return r->cb.artwork(r->cb.user,epoch,revision,key,limit);
}
RhRuntime *rh_runtime_create(const RhRenderConfig *cfg,RhRuntimeCallbacks cb){
    if(!cfg)return NULL;
    RhRuntime *r=calloc(1,sizeof *r);if(!r)return NULL;
    r->cb=cb;r->radius=12;
    if(!rh_mailbox_init(&r->mailbox)){free(r);return NULL;}
    if(pthread_mutex_init(&r->identity_lock,NULL)){rh_mailbox_destroy(&r->mailbox);free(r);return NULL;}
    rh_render_reset(&r->session,cfg);return r;
}
int rh_runtime_attach(RhRuntime *r,const char *const fonts[6],size_t gpu,size_t cpu){
    if(!r||r->attached||!fonts||!fonts[0])return 0;
    if(!rh_gl_init(&r->gl))return 0;
    if(TTF_Init()!=0){rh_gl_destroy(&r->gl);return 0;}
    r->ttf=1;r->art=rh_art_create(&r->gl,gpu,cpu,decode,r);
    r->text=rh_text_create(&r->gl,fonts,16u*1024u*1024u);
    if(!r->art||!r->text){rh_runtime_detach(r,1);return 0;}
    r->attached=1;return 1;
}
void rh_runtime_detach(RhRuntime *r,int valid){
    if(!r)return;
    rh_art_destroy_context(r->art,valid);r->art=NULL;
    rh_text_destroy_context(r->text,valid);r->text=NULL;
    if(valid)rh_gl_destroy(&r->gl);else memset(&r->gl,0,sizeof r->gl);
    if(r->ttf){TTF_Quit();r->ttf=0;}
    r->attached=0;
}
void rh_runtime_destroy(RhRuntime *r,int valid){
    if(!r)return;
    identity(r,0,0);rh_runtime_detach(r,valid);
    rh_catalog_free(r->active);rh_mailbox_destroy(&r->mailbox);
    pthread_mutex_destroy(&r->identity_lock);free(r);
}
int rh_runtime_begin(RhRuntime *r,uint64_t epoch){
    if(!r||!rh_mailbox_begin(&r->mailbox,epoch))return 0;
    identity(r,epoch,0);r->hero=0;r->hero_since=0;
    /* A new profile immediately retires borrowed renderer storage. */
    (void)rh_service_apply(&r->mailbox,&r->session,&r->active);
    return 1;
}
int rh_runtime_submit(RhRuntime *r,const void *wire,size_t len){
    RhServiceCatalog *c=NULL;
    return r&&rh_catalog_decode(wire,len,&c)&&rh_mailbox_offer(&r->mailbox,c);
}
int rh_runtime_configure(RhRuntime *r,const RhRenderConfig *cfg){return r&&rh_render_configure(&r->session,cfg);}
static RhGlDraw draw(RhCardRect q,GfxModo mode,float alpha,float radius){
    RhGlDraw d={0};d.mode=mode;d.x=q.x;d.y=q.y;d.w=q.w;d.h=q.h;d.radius=radius;
    d.color[0]=d.color[1]=d.color[2]=1;d.color[3]=alpha;d.focus=1;return d;
}
static void solid(RhRuntime *r,RhCardRect q,float radius,float gray,float alpha){
    RhGlDraw d=draw(q,GFX_COR,alpha,radius);d.color[0]=d.color[1]=d.color[2]=gray;
    (void)rh_gl_draw(&r->gl,&d);
}
static void artwork(RhRuntime *r,const char *key,RhCardRect q,int hero,int priority,float alpha,float focus,float radius){
    RhArtTexture t=rh_art_request(r->art,key,hero,priority);
    if(!t.tex){solid(r,q,radius,.10f,alpha);return;}
    RhGlDraw d=draw(q,hero?GFX_HERO_CHEIO:GFX_CARD,alpha,radius);
    d.texture=t.tex;d.texture_aspect=t.w/(float)t.h;d.focus=focus;
    (void)rh_gl_draw(&r->gl,&d);
}
static void label(RhRuntime *r,const char *s,TxtEstilo style,float x,float y,float width,float alpha){
    if(!s||!*s||width<=0)return;
    RhTextLine l=rh_text_line(r->text,style,s,1,0xffffff);
    if(!l.tex)return;
    /* Clip the actual cached line; never stretch glyphs to fit a card. */
    rh_gl_clip(&r->gl,x,y,width,l.h);(void)rh_text_draw(r->text,l,x,y,alpha);rh_gl_unclip();
}
static const char *first(const char *a,const char *b){return a&&*a?a:b;}
static void row_sink(void *user,const RhRenderRow *row){
    RhRuntime *r=user;const RhGeometry *g=&r->session.config.geometry;
    const RhServiceRow *s=&r->active->rows[row->row];
    label(r,s->title,TXT_ROW_TITULO,g->content_x,row->y,g->content_right-g->content_x,row->alpha);
    if(s->kind==RH_ROW_LOADING){
        const RhRowGeometry *m=&r->session.home.geometry[row->row];
        for(float x=g->content_x;x<g->content_right;x+=m->step)
            solid(r,(RhCardRect){x,row->card_y,m->width,m->height},r->radius,.10f,row->alpha);
    }
}
static void card_sink(void *user,const RhRenderCard *card){
    RhRuntime *r=user;const RhServiceRow *row=&r->active->rows[card->row];
    RhCardRect q=card->rect;float radius=r->radius,alpha=card->alpha;
    if(card->view_all){
        solid(r,q,radius,.13f,alpha);
        label(r,"See all",TXT_BODY,q.x+16,q.y+16,q.w-32,alpha);
    } else {
        const RhServiceCard *s=&row->cards[card->col];
        int wide=q.w>q.h||card->open>.15f;
        const char *key=wide?first(s->backdrop,s->poster):first(s->poster,s->backdrop);
        artwork(r,key,q,0,card->focused?3:1,alpha,card->focus,radius);
        if(row->kind==RH_ROW_CONTINUE||row->kind==RH_ROW_UPCOMING||wide){
            RhGlDraw d=draw(q,GFX_VEU_CARD,alpha,radius);d.color[0]=d.color[1]=d.color[2]=0;
            (void)rh_gl_draw(&r->gl,&d);
            label(r,s->title,TXT_BODY,q.x+16,q.y+q.h-48,q.w-32,alpha);
        } else if(r->session.config.geometry.poster_labels)
            label(r,s->title,TXT_CAPTION,q.x,q.y+q.h+8,q.w,alpha);
        if(s->progress>0){
            solid(r,(RhCardRect){q.x+8,q.y+q.h-12,q.w-16,4},2,.35f,alpha);
            solid(r,(RhCardRect){q.x+8,q.y+q.h-12,(q.w-16)*s->progress/100.f,4},2,1,alpha);
        }
    }
    if(card->focused&&r->session.config.geometry.focus_border){
        RhGlDraw ring=draw(q,GFX_ANEL,alpha,radius);ring.par[0]=NV_ANEL_FOCO/q.h;(void)rh_gl_draw(&r->gl,&ring);
    }
}
static void hero(RhRuntime *r,uint32_t now){
    if(!r->active->home.hero_available||!r->active->hero_count)return;
    RhHomeSession *h=&r->session.home;const RhGeometry *g=&r->session.config.geometry;
    if(r->hero>=r->active->hero_count)r->hero=0;
    if(!r->hero_since)r->hero_since=now;
    if(h->hero_focus&&now-r->hero_since>=NV_HERO_INTERVALO_MS){
        r->hero=(r->hero+1)%r->active->hero_count;r->hero_since=now;
    }
    float y=rh_dynamic_hero_y(g,h->scroll_y);
    if(y+g->height<=0)return;
    const RhServiceCard *c=&r->active->heroes[r->hero];
    artwork(r,first(c->backdrop,c->poster),(RhCardRect){0,y,g->width,g->height},1,4,1,1,0);
    label(r,c->title,TXT_TITULO1,g->content_x,y+g->height*.67f,g->content_right-g->content_x,1);
    label(r,c->meta,TXT_HERO_META,g->content_x,y+g->height*.78f,g->content_right-g->content_x,1);
}
int rh_runtime_frame(RhRuntime *r,int w,int h,uint32_t now,float dt,RhRuntimeFrame *out){
    if(!r||!r->attached||w<=0||h<=0||!out)return 0;
    *out=(RhRuntimeFrame){0};
    if(rh_service_apply(&r->mailbox,&r->session,&r->active)){
        identity(r,r->active->epoch,r->active->revision);out->epoch=r->active->epoch;out->revision=r->active->revision;
    }
    const RhGeometry *g=&r->session.config.geometry;
    rh_gl_begin(&r->gl,w,h,g->width,g->height);
    glClearColor(0,0,0,1);glClear(GL_COLOR_BUFFER_BIT);
    rh_art_begin(r->art,now);rh_text_begin(r->text);
    (void)rh_art_pump(r->art,256u*1024u);
    if(r->active){
        hero(r,now);RhRenderSink sink={row_sink,card_sink};
        rh_render_frame(&r->session,now,fminf(.05f,fmaxf(0,dt)),&sink,r);
    }
    out->draws=r->gl.draws;return glGetError()==GL_NO_ERROR;
}
RhHomeAction rh_runtime_key(RhRuntime *r,RhHomeKey key,int down,int repeat,int menu_top){
    if(!r||!r->active||key<RH_NAV_LEFT||key>RH_NAV_BACK)return RH_HOME_NONE;
    if(!down){rh_render_release(&r->session,key);return RH_HOME_NONE;}
    RhHomeAction a=rh_render_key(&r->session,key,repeat,menu_top);
    if((a==RH_HOME_HERO_PREV||a==RH_HOME_HERO_NEXT)&&r->active->hero_count){
        int n=r->active->hero_count;r->hero=(r->hero+n+(a==RH_HOME_HERO_NEXT?1:-1))%n;r->hero_since=0;
    }
    return a;
}
int rh_runtime_request(RhRuntime *r,int kind,int row,int col){
    RhServiceAction a;
    if(!r||!rh_catalog_action(r->active,kind,row,col,&a)||!r->cb.action)return 0;
    r->cb.action(r->cb.user,&a);return 1;
}
int rh_runtime_activate(RhRuntime *r,int long_press){
    if(!r||!r->active)return 0;
    RhHomeSession *h=&r->session.home;
    if(h->hero_focus)return long_press?0:rh_runtime_request(r,RH_ACTION_HERO,-1,r->hero);
    int row=h->focus.fileira,col=h->focus.coluna;
    if(row<0||row>=r->active->count)return 0;
    const RhServiceRow *s=&r->active->rows[row];
    if(col==s->count&&s->view_all)return long_press?0:rh_runtime_request(r,RH_ACTION_SEE_ALL,row,col);
    return rh_runtime_request(r,long_press?RH_ACTION_LONG:
        s->kind==RH_ROW_FOLDER?RH_ACTION_FOLDER:
        s->kind==RH_ROW_CONTINUE||s->kind==RH_ROW_UPCOMING?RH_ACTION_CONTINUE:RH_ACTION_OPEN,row,col);
}
