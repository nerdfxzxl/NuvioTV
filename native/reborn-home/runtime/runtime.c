#include "runtime.h"
#include "layout.h"
#include "gesture.h"
#include "special_geometry.h"
#include <stdio.h>
#include <time.h>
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
    RhGesture gesture;
    uint32_t now,ok_since;
    int ok_down,ok_long,gesture_enabled,clock_focus;
    int hit_count,focus_row,focus_col;
    int pointer_down,pointer_moved,pointer_long;
    float pointer_x,pointer_y,pointer_last_x,pointer_last_y;
    uint32_t pointer_since;
    struct {RhCardRect rect;int row,col;} hits[512];
    unsigned char load_requested[RH_HOME_MAX_ROWS],more_requested[RH_HOME_MAX_ROWS];
    uint32_t rank_requested[RH_HOME_MAX_ROWS],rank_ready[RH_HOME_MAX_ROWS];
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
    r->cb=cb;r->radius=12;r->focus_row=r->focus_col=-1;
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
    identity(r,epoch,0);r->hero=0;r->hero_since=0;r->hit_count=0;
    r->focus_row=r->focus_col=-1;r->ok_down=r->ok_long=r->clock_focus=0;
    memset(r->rank_requested,0,sizeof r->rank_requested);memset(r->rank_ready,0,sizeof r->rank_ready);
    memset(&r->gesture,0,sizeof r->gesture);
    memset(r->load_requested,0,sizeof r->load_requested);memset(r->more_requested,0,sizeof r->more_requested);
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
/* Legacy home.c numeraisAlfa/desenhaNumeral: request the visible history
 * window together, then reveal as a group rather than one glyph per frame. */
static float rank_alpha(RhRuntime *r,int row){
    if(!r->rank_requested[row])r->rank_requested[row]=r->now?r->now:1;
    if(!r->rank_ready[row]){
        const RhRowGeometry *m=&r->session.home.geometry[row];
        const RhGeometry *g=&r->session.config.geometry;
        int start=(int)fmaxf(0,floorf(r->session.home.scroll_x[row]/fmaxf(1,m->step))-2);
        int end=start+(int)ceilf(g->width/fmaxf(1,m->step))+4;
        int n=r->active->rows[row].count,missing=0;
        if(end>n)end=n;
        for(int c=start;c<end;c++){
            char rank[16];snprintf(rank,sizeof rank,"%d",c+1);
            if(!rh_text_line(r->text,TXT_RANK_GRANDE,rank,1,0xe8eaf0).tex)missing=1;
        }
        if(missing&&r->now-r->rank_requested[row]<400u)return 0;
        r->rank_ready[row]=r->now?r->now:1;
    }
    return r->session.config.reduced?1:fminf(1,(float)(r->now-r->rank_ready[row])/180.f);
}
static void numeral(RhRuntime *r,const RhRenderCard *card,float alpha){
    if(alpha<=.003f)return;
    char rank[16];snprintf(rank,sizeof rank,"%d",card->col+1);
    RhTextLine line=rh_text_line(r->text,TXT_RANK_GRANDE,rank,1,0xe8eaf0);
    if(!line.tex)return;
    const RhRowGeometry *m=&r->session.home.geometry[card->row];
    RhCardRect q=rh_rank_rect(card->rect,line.w,line.h,m->step-m->width-NV_TOP10_NUM_FOLGA);
    RhGlDraw d=draw(q,GFX_TEXTO,.86f*alpha,0);d.texture=line.tex;
    (void)rh_gl_draw(&r->gl,&d);
}
static void row_sink(void *user,const RhRenderRow *row){
    RhRuntime *r=user;const RhGeometry *g=&r->session.config.geometry;
    const RhServiceRow *s=&r->active->rows[row->row];
    label(r,s->title,TXT_ROW_TITULO,g->content_x,row->y,g->content_right-g->content_x,row->alpha);
    if(row->type==FILEIRA_TOP10_NUM)(void)rank_alpha(r,row->row);
    if(s->kind==RH_ROW_LOADING){
        if(!r->load_requested[row->row]){r->load_requested[row->row]=1;(void)rh_runtime_request(r,RH_ACTION_LOAD,row->row,-1);}
        const RhRowGeometry *m=&r->session.home.geometry[row->row];
        for(float x=g->content_x;x<g->content_right;x+=m->step)
            solid(r,(RhCardRect){x,row->card_y,m->width,m->height},r->radius,.10f,row->alpha);
    }
}
static void card_sink(void *user,const RhRenderCard *card){
    RhRuntime *r=user;const RhServiceRow *row=&r->active->rows[card->row];
    RhCardRect q=card->rect;float radius=r->radius,alpha=card->alpha;
    if(r->hit_count<512){int i=r->hit_count++;r->hits[i].rect=q;r->hits[i].row=card->row;r->hits[i].col=card->col;}
    if(card->type==FILEIRA_REDONDA)radius=fminf(q.w,q.h)*.5f;
    if(card->focused&&row->kind==RH_ROW_CATALOG&&row->view_all&&card->col>=row->count-5&&!r->more_requested[card->row]){
        r->more_requested[card->row]=1;(void)rh_runtime_request(r,RH_ACTION_MORE,card->row,-1);
    }
    if(card->view_all){
        solid(r,q,radius,.13f,alpha);
        label(r,"See all",TXT_BODY,q.x+16,q.y+16,q.w-32,alpha);
    } else {
        const RhServiceCard *s=&row->cards[card->col];
        if(card->type==FILEIRA_TOP10_NUM)numeral(r,card,alpha*rank_alpha(r,card->row));
        if(card->type==FILEIRA_FICHA){
            RhCardRect island=rh_ficha_island(q);
            float a=alpha*(.06f+.94f*card->focus);
            if(island.w>68&&island.h>44){
                solid(r,island,NV_FICHA_RAIO,.14f,a);
                float tx=island.x+34,tw=island.w-68,y=island.y+22;
                label(r,s->title,TXT_ILHA_NOME,tx,y,tw,a);
                y+=40;
                if(s->meta&&*s->meta){label(r,s->meta,TXT_ILHA_META,tx,y,tw,.78f*a);y+=30;}
                if(y+28<island.y+island.h-20)label(r,s->synopsis,TXT_ILHA_TEXTO,tx,y,tw,.66f*a);
            }
            q.w=q.h*2.f/3.f;
        }
        int wide=q.w>q.h||card->open>.15f;
        const char *key=wide?first(s->backdrop,s->poster):first(s->poster,s->backdrop);
        artwork(r,key,q,0,card->focused?3:1,alpha,card->focus,radius);
        if(card->type==FILEIRA_TOP10){
            char rank[16];snprintf(rank,sizeof rank,"%d",card->col+1);
            label(r,rank,TXT_RANK_GRANDE,q.x-36,q.y+q.h*.28f,q.w,alpha);
        }
        if(row->kind==RH_ROW_CONTINUE||row->kind==RH_ROW_UPCOMING||wide||card->type==FILEIRA_POSTER_GRANDE||card->type==FILEIRA_PALCO){
            RhGlDraw d=draw(q,GFX_VEU_CARD,alpha,radius);d.color[0]=d.color[1]=d.color[2]=0;
            (void)rh_gl_draw(&r->gl,&d);
            label(r,s->title,TXT_BODY,q.x+16,q.y+q.h-48,q.w-32,alpha);
        } else if(r->session.config.geometry.poster_labels)
            label(r,s->title,TXT_CAPTION,q.x,q.y+q.h+8,q.w,alpha);
        if(card->type==FILEIRA_LINHA_TEMPO){
            solid(r,(RhCardRect){q.x,q.y+q.h+16,q.w+24,2},1,.5f,alpha);
            label(r,s->meta,TXT_HERO_META,q.x,q.y+q.h+24,q.w,alpha);
        }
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
    RhArtTexture logo=rh_art_request(r->art,c->logo,0,4);
    if(logo.tex){
        float lh=NV_DIN_LOGO_H,lw=lh*logo.w/logo.h;
        if(lw>NV_DIN_LOGO_MAX_W){lh*=NV_DIN_LOGO_MAX_W/lw;lw=NV_DIN_LOGO_MAX_W;}
        RhGlDraw d=draw((RhCardRect){g->content_x,y+g->height*.64f,lw,lh},GFX_ARTE,1,0);
        d.texture=logo.tex;d.texture_aspect=logo.w/(float)logo.h;(void)rh_gl_draw(&r->gl,&d);
    }else label(r,c->title,TXT_TITULO1,g->content_x,y+g->height*.67f,g->content_right-g->content_x,1);
    label(r,c->meta,TXT_HERO_META,g->content_x,y+g->height*.80f,g->content_right-g->content_x,1);
    for(int i=0;i<r->active->hero_count;i++)solid(r,(RhCardRect){g->content_x+i*24,y+g->height*.89f,9,9},5,i==r->hero?1:.4f,1);
}
static void clock_draw(RhRuntime *r){
    const RhGeometry *g=&r->session.config.geometry;char value[32];time_t now=time(NULL);struct tm tm;
    if(!localtime_r(&now,&tm)||!strftime(value,sizeof value,"%H:%M",&tm))return;
    RhTextLine line=rh_text_line(r->text,TXT_PG_RELOGIO,value,1,0xffffff);
    if(!line.tex)return;
    float x=g->content_right-line.w-40;
    solid(r,(RhCardRect){x-18,12,line.w+36,line.h+16},24,.10f,.88f);
    (void)rh_text_draw(r->text,line,x,20,1);
}
static void gesture_emit(void *user,RhKey key,int down,int repeat);
static void send_focus(RhRuntime *r){
    if(!r->active||r->session.home.hero_focus)return;
    int row=r->session.home.focus.fileira,col=r->session.home.focus.coluna;
    if(row==r->focus_row&&col==r->focus_col)return;
    r->focus_row=row;r->focus_col=col;(void)rh_runtime_request(r,RH_ACTION_FOCUS,row,col);
}
int rh_runtime_frame(RhRuntime *r,int w,int h,uint32_t now,float dt,RhRuntimeFrame *out){
    if(!r||!r->attached||w<=0||h<=0||!out)return 0;
    *out=(RhRuntimeFrame){0};r->now=now;r->hit_count=0;
    rh_gesture_tick(&r->gesture,r->gesture_enabled,now,gesture_emit,r);
    if(r->ok_down&&!r->ok_long&&now-r->ok_since>=500u){r->ok_long=1;(void)rh_runtime_activate(r,1);}
    if(rh_service_apply(&r->mailbox,&r->session,&r->active)){
        identity(r,r->active->epoch,r->active->revision);out->epoch=r->active->epoch;out->revision=r->active->revision;
        r->focus_row=r->focus_col=-1;memset(r->rank_requested,0,sizeof r->rank_requested);memset(r->rank_ready,0,sizeof r->rank_ready);memset(r->load_requested,0,sizeof r->load_requested);memset(r->more_requested,0,sizeof r->more_requested);
    }
    const RhGeometry *g=&r->session.config.geometry;
    rh_gl_begin(&r->gl,w,h,g->width,g->height);
    glClearColor(0,0,0,1);glClear(GL_COLOR_BUFFER_BIT);
    rh_art_begin(r->art,now);rh_text_begin(r->text);
    (void)rh_art_pump(r->art,256u*1024u);
    if(r->active){
        hero(r,now);RhRenderSink sink={row_sink,card_sink};
        rh_render_frame(&r->session,now,fminf(.05f,fmaxf(0,dt)),&sink,r);
        clock_draw(r);send_focus(r);
    }
    out->draws=r->gl.draws;return glGetError()==GL_NO_ERROR;
}
RhHomeAction rh_runtime_key(RhRuntime *r,RhHomeKey key,int down,int repeat,int menu_top){
    if(!r||!r->active||key<RH_NAV_LEFT||key>RH_NAV_BACK)return RH_HOME_NONE;
    if(!down){rh_render_release(&r->session,key);return RH_HOME_NONE;}
    RhHomeAction a=rh_render_key(&r->session,key,repeat,menu_top);
    if(a==RH_HOME_MENU||a==RH_HOME_CLOCK||a==RH_HOME_BACK_AT_ROOT){
        RhServiceAction cmd={r->active->epoch,r->active->revision,RH_ACTION_HOST,-1,(int)a};
        if(r->cb.action)r->cb.action(r->cb.user,&cmd);
    }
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
    return rh_runtime_request(r,long_press?(s->kind==RH_ROW_CATALOG||s->kind==RH_ROW_FOLDER?RH_ACTION_STYLE:RH_ACTION_LONG):
        s->kind==RH_ROW_FOLDER?RH_ACTION_FOLDER:
        s->kind==RH_ROW_CONTINUE||s->kind==RH_ROW_UPCOMING?RH_ACTION_CONTINUE:RH_ACTION_OPEN,row,col);
}

void rh_runtime_cancel_input(RhRuntime *r){
    if(!r)return;
    r->ok_down=r->ok_long=0;r->gesture_enabled=0;r->pointer_down=r->pointer_moved=r->pointer_long=0;
    memset(&r->gesture,0,sizeof r->gesture);rh_render_release(&r->session,RH_NAV_LEFT);
}
static void gesture_emit(void *user,RhKey key,int down,int repeat){
    RhRuntime *r=user;
    if(key==RH_OK){
        if(down){r->ok_down=1;r->ok_since=r->now;r->ok_long=0;}
        else if(r->ok_down){int long_press=r->ok_long;r->ok_down=0;r->ok_long=0;if(!long_press)(void)rh_runtime_activate(r,0);}
        return;
    }
    if(key>=RH_LEFT&&key<=RH_DOWN)(void)rh_runtime_key(r,(RhHomeKey)(key-RH_LEFT),down,repeat,0);
}
void rh_runtime_touch(RhRuntime *r,int mode,int event,int64_t finger,float x,float y,uint32_t now){
    if(!r||!r->active)return;
    r->now=now;
    if(event==RH_TOUCH_CANCEL){rh_runtime_cancel_input(r);return;}
    if(mode){
        r->gesture_enabled=1;rh_gesture_event(&r->gesture,1,(RhTouch)event,finger,x,y,now,gesture_emit,r);return;
    }
    r->gesture_enabled=0;
    if(event==RH_TOUCH_DOWN){
        r->pointer_down=1;r->pointer_moved=r->pointer_long=0;r->pointer_since=now;
        r->pointer_x=r->pointer_last_x=x;r->pointer_y=r->pointer_last_y=y;return;
    }
    if(!r->pointer_down)return;
    if(event==RH_TOUCH_MOVE){
        float dx=x-r->pointer_last_x,dy=y-r->pointer_last_y;
        if(fabsf(x-r->pointer_x)>.035f||fabsf(y-r->pointer_y)>.035f)r->pointer_moved=1;
        if(fabsf(dx)>.055f||fabsf(dy)>.055f){
            RhHomeKey key=fabsf(dx)>fabsf(dy)?(dx<0?RH_NAV_RIGHT:RH_NAV_LEFT):(dy<0?RH_NAV_DOWN:RH_NAV_UP);
            (void)rh_runtime_key(r,key,1,1,0);(void)rh_runtime_key(r,key,0,0,0);
            r->pointer_last_x=x;r->pointer_last_y=y;
        }
        return;
    }
    if(event!=RH_TOUCH_UP)return;
    r->pointer_down=0;
    if(r->pointer_moved||r->pointer_long)return;
    int held=now-r->pointer_since>=500u;
    const RhGeometry *g=&r->session.config.geometry;x*=g->width;y*=g->height;
    for(int i=r->hit_count-1;i>=0;i--){
        RhCardRect q=r->hits[i].rect;
        if(x>=q.x&&x<=q.x+q.w&&y>=q.y&&y<=q.y+q.h){
            RhHomeSession *h=&r->session.home;int row=r->hits[i].row,col=r->hits[i].col;
            h->hero_focus=0;h->focus.fileira=row;h->focus.coluna=h->focus.colunaLembrada[row]=col;
            (void)rh_runtime_activate(r,held);return;
        }
    }
    if(r->session.home.hero_focus&&!held)(void)rh_runtime_activate(r,0);
}
void rh_runtime_top(RhRuntime *r){
    if(!r||!r->active)return;
    RhHomeSession *h=&r->session.home;h->focus.fileira=h->focus.coluna=0;
    h->hero_focus=r->active->home.hero_available;
    for(int i=0;i<h->focus.nFileiras;i++)h->focus.colunaLembrada[i]=0;
    r->focus_row=r->focus_col=-1;
}
