#include "runtime.h"
#include "layout.h"
#include "gesture.h"
#include "special_geometry.h"
#include "sidebar_legacy.h"
#include "hero_legacy.h"
#include "context_legacy.h"
#include <stdio.h>
#include <time.h>
#include <SDL_ttf.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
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
    uint32_t hero_since,hero_request_since,hero_fade_since;
    int hero_pending,hero_previous,hero_slide_dir;
    float hero_slide_from,hero_dots,hero_logo_scale,hero_logo_from;
    int hero_visual_focus;uint32_t hero_focus_since;
    float frame_dt;
    uint32_t timeline_since[RH_HOME_MAX_ROWS];
    float timeline_col[RH_HOME_MAX_ROWS],timeline_year[RH_HOME_MAX_ROWS];
    float radius,depth_edge,depth_sheen,depth_coverage;
    int depth_mask;
    RhGesture gesture;
    uint32_t now,ok_since;
    int ok_down,ok_long,gesture_enabled,clock_focus;
    float clock_w,clock_h,clock_vw,clock_vh,clock_alpha,control_alpha,clock_modal_alpha;
    int control_open,control_focus,control_flags,control_edit,clock_state;
    unsigned control_order;
    uint32_t clock_notice_since;
    char clock_notice[96];
    int menu_open,menu_index,menu_mask,menu_stream_expanded; float menu_stream_t,menu_alpha,menu_t,menu_v,menu_scroll,menu_scroll_v,menu_panel_h,menu_focus[RH_TV_COUNT];
    int sidebar_only,sidebar_selected,sidebar_closing,sidebar_pill_only;GLuint sidebar_backdrop;
    RhCardRect sidebar_pill_rect;
    int aux_mode,aux_focus,aux_first;
    char profile_name[160],profile_avatar[65]; unsigned profile_color,accent_color;
    int host_hold;uint32_t host_hold_since,hold_fade_since;float hold_fade;
    int ctx_open,ctx_row,ctx_col,ctx_focus,cw_manual,clock_ctx;unsigned presentation;
    struct {char id[65];float shown;uint32_t seen;} cw_progress[64];
    float ctx_alpha,ctx_focus_a[FIL_TIPO_N];
    int ctx_style,ctx_base_style,ctx_sizes[FIL_TIPO_N],ctx_size_before,ctx_dp,ctx_reset,ctx_dir;
    uint32_t ctx_size_since,ctx_size_last;float ctx_size_fraction;RhCardRect ctx_track;char ctx_key[65],ctx_id[65],ctx_type[65];RhCardRect ctx_anchor;
    int hit_count,focus_row,focus_col,preview_row,preview_col;
    GLuint video_texture;float video_matrix[16],video_aspect;char video_token[65];int video_ready;
    int pointer_down,pointer_moved,pointer_long,pointer_target,pointer_scroll,pointer_axis;
    int pointer_row,pointer_col,pointer_stopped,pointer_inertia;
    float pointer_x,pointer_y,pointer_last_x,pointer_last_y,pointer_velocity,pointer_hero_dx;
    uint32_t pointer_since,pointer_move_ms,pointer_inertia_ms;
    uint64_t pointer_revision;
    int64_t pointer_finger;
    struct {RhCardRect rect;int row,col;} hits[512];
    /* Row-keyed request stamps survive unrelated snapshot revisions. */
    struct { char key[65]; int count,kind; uint32_t since; } requests[RH_HOME_MAX_ROWS];
    uint32_t rank_requested[RH_HOME_MAX_ROWS],rank_ready[RH_HOME_MAX_ROWS];
};
/* Allow one request per row/count within a bounded retry interval. A dropped
 * stale-revision action can retry, while style, focus and art updates cannot
 * trigger an immediate duplicate fetch. The host still owns in-flight guards. */
static void request_page(RhRuntime *r,int kind,int row){
    const RhServiceRow *s=&r->active->rows[row];
    int slot=-1;
    for(int i=0;i<RH_HOME_MAX_ROWS;i++){
        if(!strcmp(r->requests[i].key,s->key)){slot=i;break;}
        if(slot<0&&!r->requests[i].key[0])slot=i;
    }
    if(slot<0){
        slot=0;
        for(int i=1;i<RH_HOME_MAX_ROWS;i++)
            if((uint32_t)(r->now-r->requests[i].since)>(uint32_t)(r->now-r->requests[slot].since))slot=i;
    }
    if(!strcmp(r->requests[slot].key,s->key)&&r->requests[slot].kind==kind&&
       r->requests[slot].count==s->count&&(uint32_t)(r->now-r->requests[slot].since)<3000u)return;
    if(rh_runtime_request(r,kind,row,-1)){
        snprintf(r->requests[slot].key,sizeof r->requests[slot].key,"%s",s->key);
        r->requests[slot].count=s->count;r->requests[slot].kind=kind;r->requests[slot].since=r->now;
    }
}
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
    r->cb=cb;r->radius=12;r->menu_mask=63;r->profile_color=0x1e88e5;r->accent_color=0xffffff;r->focus_row=r->focus_col=-1;r->preview_row=r->preview_col=-3;r->hero_pending=r->hero_previous=-1;r->hero_dots=-1;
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
    r->attached=0;r->sidebar_backdrop=0;r->video_texture=0;r->video_ready=0;r->video_token[0]=0;
}
void rh_runtime_destroy(RhRuntime *r,int valid){
    if(!r)return;
    identity(r,0,0);rh_runtime_detach(r,valid);
    rh_catalog_free(r->active);rh_mailbox_destroy(&r->mailbox);
    pthread_mutex_destroy(&r->identity_lock);free(r);
}
int rh_runtime_begin(RhRuntime *r,uint64_t epoch){
    if(!r||!rh_mailbox_begin(&r->mailbox,epoch))return 0;
    identity(r,epoch,0);r->clock_ctx=0;memset(r->cw_progress,0,sizeof r->cw_progress);r->hero=0;r->hero_logo_scale=r->hero_logo_from=1;r->hero_visual_focus=0;r->hero_focus_since=0;r->hero_since=0;r->hero_pending=r->hero_previous=-1;r->hero_slide_dir=0;r->hero_dots=-1;r->hit_count=0;
    rh_runtime_cancel_input(r);
    memset(r->timeline_since,0,sizeof r->timeline_since);memset(r->timeline_col,0,sizeof r->timeline_col);memset(r->timeline_year,0,sizeof r->timeline_year);
    r->focus_row=r->focus_col=-1;r->preview_row=r->preview_col=-3;r->ok_down=r->ok_long=r->clock_focus=0;r->menu_open=0;r->menu_index=0;r->menu_alpha=r->menu_t=r->menu_v=r->menu_scroll=r->menu_scroll_v=r->menu_panel_h=0;
    memset(r->menu_focus,0,sizeof r->menu_focus);r->menu_stream_expanded=0;r->menu_stream_t=1000.f;r->host_hold=0;r->hold_fade=0;
    r->clock_w=r->clock_h=r->clock_vw=r->clock_vh=r->clock_alpha=r->control_alpha=r->clock_modal_alpha=0;
    r->control_open=r->control_focus=r->control_edit=r->clock_state=0;r->clock_notice[0]=0;
    r->aux_mode=r->aux_focus=r->aux_first=0;
    r->ctx_open=0;r->ctx_alpha=0;r->ctx_dir=0;
    r->video_token[0]=0;r->video_texture=0;r->video_ready=0;
    memset(r->rank_requested,0,sizeof r->rank_requested);memset(r->rank_ready,0,sizeof r->rank_ready);
    memset(&r->gesture,0,sizeof r->gesture);
    memset(r->requests,0,sizeof r->requests);
    /* A new profile immediately retires borrowed renderer storage. */
    (void)rh_service_apply(&r->mailbox,&r->session,&r->active);
    return 1;
}
int rh_runtime_submit(RhRuntime *r,const void *wire,size_t len){
    RhServiceCatalog *c=NULL;
    return r&&rh_catalog_decode(wire,len,&c)&&rh_mailbox_offer(&r->mailbox,c);
}
int rh_runtime_configure(RhRuntime *r,const RhRenderConfig *cfg){return r&&rh_render_configure(&r->session,cfg);}
void rh_runtime_presentation(RhRuntime *r,unsigned flags){if(r)r->presentation=flags&7u;}
void rh_runtime_depth(RhRuntime *r,int mask,int edge,int sheen,int coverage){
    if(!r)return;
    r->depth_mask=mask&3;r->depth_edge=anim_clamp(edge/100.f,0,1);r->depth_sheen=anim_clamp(sheen/100.f,0,1);r->depth_coverage=anim_clamp(coverage/100.f,0,1);
}
static RhGlDraw draw(RhCardRect q,GfxModo mode,float alpha,float radius){
    RhGlDraw d={0};d.mode=mode;d.x=q.x;d.y=q.y;d.w=q.w;d.h=q.h;d.radius=radius;
    d.color[0]=d.color[1]=d.color[2]=1;d.color[3]=alpha;
    /* These modes use focus as darkening/veil, not card selection. */
    d.focus=(mode==GFX_TEXTO||mode==GFX_ARTE)?0:1;return d;
}
static void solid(RhRuntime *r,RhCardRect q,float radius,float gray,float alpha){
    RhGlDraw d=draw(q,GFX_COR,alpha,radius);d.color[0]=d.color[1]=d.color[2]=gray;
    (void)rh_gl_draw(&r->gl,&d);
}
/* NuvioTV CardDepthEffect.kt: vertical white edge gradient and a
 * 22% top sheen, with the original profile strengths and surface toggles. */
static void card_depth(RhRuntime *r,RhCardRect q,float radius,float a,int surface){
    if(!(r->depth_mask&surface)||q.h<=1||q.w<=1||a<=.004f)return;
    if(r->depth_edge>0){
        RhGlDraw d=draw(q,GFX_ANEL,r->depth_edge*a,radius);
        d.par[0]=1.5f/q.h;d.focus=-1;d.border=r->depth_coverage;(void)rh_gl_draw(&r->gl,&d);
    }
    if(r->depth_sheen>0){
        RhGlDraw d=draw(q,GFX_BRILHO_TOPO,r->depth_sheen*a,radius);
        d.par[0]=.22f;d.focus=-1;(void)rh_gl_draw(&r->gl,&d);
    }
}
static void artwork(RhRuntime *r,const char *key,RhCardRect q,int hero,int priority,float alpha,float focus,float radius){
    RhArtTexture t=rh_art_request(r->art,key,hero,priority);
    if(!t.tex){solid(r,q,radius,.10f,alpha);return;}
    RhGlDraw d=draw(q,hero?GFX_HERO_CHEIO:GFX_CARD,alpha,radius);
    d.texture=t.tex;d.texture_aspect=t.w/(float)t.h;d.focus=focus;d.cover=1;
    (void)rh_gl_draw(&r->gl,&d);
}
void rh_runtime_video(RhRuntime *r,const char *token,GLuint texture,const float matrix[16],float aspect,int ready){
    if(!r)return;
    r->video_ready=0;r->video_texture=0;r->video_token[0]=0;
    if(!token||strlen(token)!=64||!texture||!matrix||!isfinite(aspect)||aspect<=0)return;
    for(int i=0;i<16;i++)if(!isfinite(matrix[i]))return;
    memcpy(r->video_token,token,65);memcpy(r->video_matrix,matrix,sizeof r->video_matrix);
    r->video_texture=texture;r->video_aspect=aspect;r->video_ready=!!ready;
}
static int video_matches(RhRuntime *r,const RhServiceCard *c){return r->video_texture&&c&&!strcmp(r->video_token,c->id);}
static void video_draw(RhRuntime *r,const RhServiceCard *c,RhCardRect q,float radius,float alpha){
    if(r->video_ready&&video_matches(r,c))
        (void)rh_gl_video(&r->gl,r->video_texture,r->video_matrix,r->video_aspect,q.x,q.y,q.w,q.h,radius,alpha);
}
static void label(RhRuntime *r,const char *s,TxtEstilo style,float x,float y,float width,float alpha){
    if(!s||!*s||width<=0)return;
    RhTextLine l=rh_text_line(r->text,style,s,1,0xffffff);
    if(!l.tex)return;
    /* Clip the actual cached line; never stretch glyphs to fit a card. */
    rh_gl_push_clip(&r->gl,x,y,width,l.h);(void)rh_text_draw(r->text,l,x,y,alpha);rh_gl_pop_clip(&r->gl);
}
static const char *first(const char *a,const char *b){return a&&*a?a:b;}
static void block(RhRuntime *r,const char *s,TxtEstilo style,float x,float y,float w,float h,float alpha){
    if(!s||!*s||w<=0||h<=0||alpha<.004f)return;
    RhTextLine l=rh_text_block(r->text,style,s,1,0xffffff,w);
    if(!l.tex)return;
    rh_gl_push_clip(&r->gl,x,y,w,fminf(h,l.h));(void)rh_text_draw(r->text,l,x,y,alpha);rh_gl_pop_clip(&r->gl);
}
/* Legacy text is measured per complete line. Never clip half a glyph row. */
static void bounded_synopsis(RhRuntime *r,const char *s,TxtEstilo style,float x,float y,float w,float h,int maxlines,float a){
    if(!s||!*s||w<=0||h<=0)return;
    for(int lines=maxlines;lines>0;lines--){
        RhTextLine t=rh_text_bounded(r->text,style,s,w,lines,0xffffff);
        if(!t.tex)return;
        if(t.h<=h+2){(void)rh_text_draw(r->text,t,x,y,a);return;}
    }
}
static void centered(RhRuntime *r,const char *s,TxtEstilo style,float x,float y,float w,float alpha){
    RhTextLine l=rh_text_line(r->text,style,s,1,0xffffff);
    if(!l.tex||w<=0)return;
    rh_gl_push_clip(&r->gl,x,y,w,l.h);(void)rh_text_draw(r->text,l,x+fmaxf(0,(w-l.w)*.5f),y,alpha);rh_gl_pop_clip(&r->gl);
}
static void logo_or_title(RhRuntime *r,const RhServiceCard *c,float x,float bottom,float w,float h,float alpha,int priority){
    if(w<=0||h<=0)return;
    RhArtTexture l=rh_art_request(r->art,c->logo,0,priority);
    if(l.tex&&l.h>0&&l.w>0){
        float aspect=l.w/(float)l.h,ww=fminf(w,h*aspect),hh=ww/aspect;
        RhGlDraw d=draw((RhCardRect){x,bottom-hh,ww,hh},GFX_ARTE,alpha,0);
        d.texture=l.tex;d.texture_aspect=aspect;(void)rh_gl_draw(&r->gl,&d);
    }else{
        RhTextLine t=rh_text_line(r->text,TXT_ROW_TITULO,c->title,1,0xffffff);
        if(t.tex)label(r,c->title,TXT_ROW_TITULO,x,bottom-t.h,w,alpha);
    }
}
/* home.c desenhaLogoCartao: 42/31% wide, 80/24% portrait,
 * centered when compact and left aligned when wide. */
static void imdb_badge(RhRuntime *r,float x,float y,float h,const char *rating,TxtEstilo style,float alpha){
    float w=h*190.f/96.f;
    RhArtTexture t=rh_art_request(r->art,"8a67d4390ce4dff3c993a7d5fde93fffbb8ecb1c000000000000000000000000",0,5);
    if(t.tex){RhGlDraw d=draw((RhCardRect){x,y,w,h},GFX_ARTE,alpha,0);d.texture=t.tex;d.texture_aspect=t.w/(float)t.h;(void)rh_gl_draw(&r->gl,&d);}
    RhTextLine val=rh_text_line(r->text,style,rating,1,0xf3f2ef);
    if(val.tex)(void)rh_text_draw(r->text,val,x+w+10,y+(h-val.h)*.5f,alpha);
}
/* Interpolate endpoint rectangles, not an alignment computed from a card
 * already expanding. This keeps logo motion reversible and avoids the
 * quadratic sideways overshoot as focus travels right to left. */
static void card_title_logo(RhRuntime *r,const RhServiceCard *c,RhCardRect q,float a,int priority,float open,float compact_w){
    float p=anim_clamp(open,0,1);
    float closed=compact_w>0?compact_w:q.w,expanded=compact_w>0?q.h*16.f/9.f:q.w;
    RhArtTexture t=rh_art_request(r->art,c->logo,0,priority);
    if(t.tex&&t.w>0&&t.h>0){
        float aspect=t.w/(float)t.h;
        float w0=fminf(closed*.80f,q.h*.24f*aspect),w1=fminf(expanded*.42f,q.h*.31f*aspect);
        float x=anim_mistura((closed-w0)*.5f,expanded*.055f,p);
        float w=anim_mistura(w0,w1,p),h=w/aspect;
        float bottom=q.y+q.h-q.h*anim_mistura(.075f,.065f,p);
        RhGlDraw d=draw((RhCardRect){q.x+x,bottom-h,w,h},GFX_ARTE,a,0);
        d.texture=t.tex;d.texture_aspect=aspect;(void)rh_gl_draw(&r->gl,&d);
    }else{
        /* Stable two/three-line bold title treatment, scaled as a single logo
         * texture. No clipped glyphs or realignment during poster expansion. */
        RhTextLine l=rh_text_block(r->text,TXT_ROW_TITULO,c->title,1,0xf6f7f9,fmaxf(120,closed*.88f));
        if(!l.tex||l.w<=0||l.h<=0)return;
        float aspect=l.w/(float)l.h;
        float w0=fminf(closed*.86f,q.h*.27f*aspect),w1=fminf(expanded*.48f,q.h*.32f*aspect);
        float x=anim_mistura((closed-w0)*.5f,expanded*.055f,p),w=anim_mistura(w0,w1,p),h=w/aspect;
        float bottom=q.y+q.h-q.h*anim_mistura(.075f,.065f,p);
        RhGlDraw d=draw((RhCardRect){q.x+x,bottom-h,w,h},GFX_TEXTO,a,0);
        d.texture=l.tex;d.texture_aspect=aspect;(void)rh_gl_draw(&r->gl,&d);
    }
}
static void round_card(RhRuntime *r,const RhServiceCard *s,RhCardRect q,float focus,float alpha){
    float pad=r->session.config.geometry.focus_border?5.f*focus:0;
    if(pad>0)solid(r,q,q.w*.5f,1,alpha*focus);
    RhCardRect inner={q.x+pad,q.y+pad,q.w-2*pad,q.h-2*pad};
    solid(r,inner,inner.w*.5f,.1f,alpha);
    RhArtTexture t=rh_art_request(r->art,first(s->poster,s->backdrop),0,focus>.5f?3:1);
    if(t.tex){
        RhGlDraw d=draw(inner,GFX_AVATAR,alpha,0);d.texture=t.tex;d.texture_aspect=t.w/(float)t.h;
        d.par[1]=.10f;(void)rh_gl_draw(&r->gl,&d);
    }
    centered(r,s->title,TXT_CAPTION2,q.x,q.y+q.h+NV_POSTER_COPY_PADT,q.w,alpha);
}
static int row_col(RhRuntime *r,int row){
    RhHomeSession *h=&r->session.home;int c=h->focus.fileira==row?h->focus.coluna:h->focus.colunaLembrada[row];
    int n=r->active->rows[row].count;return c<0?0:c>=n?n-1:c;
}
static int meta_year(const char *s){
    if(!s)return 0;
    for(size_t i=0;s[i];i++){
        if(s[i]<'0'||s[i]>'9'||(i&&s[i-1]>='0'&&s[i-1]<='9'))continue;
        if(strlen(s+i)<4)break;
        int v=0,j;
        for(j=0;j<4&&s[i+j]>='0'&&s[i+j]<='9';j++)v=v*10+s[i+j]-'0';
        if(j==4&&(s[i+4]<'0'||s[i+4]>'9')&&v>=1800&&v<=2200)return v;
    }
    return 0;
}
static void timeline(RhRuntime *r,const RhRenderRow *row){
    int i=row->row,c=row_col(r,i);const RhServiceRow *s=&r->active->rows[i];
    if(c<0)return;
    const RhGeometry *g=&r->session.config.geometry;const RhRowGeometry *m=&r->session.home.geometry[i];
    uint32_t now=r->now;
    if(!r->timeline_since[i]){r->timeline_since[i]=now?now:1;r->timeline_col[i]=0;}
    float p=r->session.config.reduced?1:fminf(1,(float)(now-r->timeline_since[i])/900.f);p=1-(1-p)*(1-p)*(1-p);
    float focus=r->timeline_col[i]=r->session.config.reduced?(float)c:anim_mola(r->timeline_col[i],(float)c,r->frame_dt,NV_MOLA_FOCO);
    float x0=g->content_x-r->session.home.scroll_x[i]+m->width*.5f+m->x_offset;
    float end=x0+(s->count==1?m->width:(s->count-1)*m->step)*p,y=row->card_y+m->height+26;
    float a=row->alpha;
    float l=fmaxf(0,x0),rr=fminf(g->width,end);
    if(rr>l)solid(r,(RhCardRect){l,y-1,rr-l,2},1,1,.22f*a);
    float head=fminf(end,x0+focus*m->step);
    if(fminf(g->width,head)>l)solid(r,(RhCardRect){l,y-2,fminf(g->width,head)-l,4},2,1,(row->focused?.95f:.55f)*a);
    int start=(int)fmaxf(0,floorf((-60-x0)/m->step));
    int endcol=(int)fminf(s->count-1,ceilf((g->width+60-x0)/m->step));
    if(start>=s->count||endcol<start)return;
    int previous=start>0?meta_year(s->cards[start-1].meta):0;
    for(int j=start;j<=endcol;j++){
        float x=x0+j*m->step;int yr=meta_year(s->cards[j].meta),active=row->focused&&j==c;
        if(x>end+1){previous=yr;continue;}
        if(j&&yr&&previous&&yr/10!=previous/10)solid(r,(RhCardRect){x-m->step*.5f-1,y-12,2,24},0,1,.3f*a);
        float d=active?18:10;solid(r,(RhCardRect){x-d*.5f,y-d*.5f,d,d},d*.5f,j<=focus+.01f?1:.57f,a);
        if(yr&&(yr!=previous||active)){
            char str[8];snprintf(str,sizeof str,"%d",yr);
            if(active){
                RhTextLine line=rh_text_line(r->text,TXT_HERO_META,str,1,0x101014);
                if(line.tex){solid(r,(RhCardRect){x-line.w*.5f-14,y+16,line.w+28,line.h+8},(line.h+8)*.5f,1,a);
                    (void)rh_text_draw(r->text,line,x-line.w*.5f,y+20,a);}
            }else centered(r,str,TXT_CAPTION,x-m->step*.5f,y+18,m->step,.72f*a);
        }
        previous=yr;
    }
    int year=meta_year(s->cards[c].meta);
    if(year&&row->focused){
        if(r->timeline_year[i]<1000)r->timeline_year[i]=(float)year;
        r->timeline_year[i]=r->session.config.reduced?(float)year:anim_mola(r->timeline_year[i],(float)year,r->frame_dt,NV_MOLA_FOCO*.6f);
        char str[8];snprintf(str,sizeof str,"%d",(int)(r->timeline_year[i]+.5f));
        label(r,str,TXT_ROW_TITULO,g->content_right-160,row->y,160,a);
    }
}
static void stage_text(RhRuntime *r,const RhServiceCard *c,RhCardRect p,float a){
    if(a<.004f)return;
    block(r,c->title,TXT_TITULO3,p.x,p.y,p.w,110,a);
    label(r,c->meta,TXT_CW_META,p.x,p.y+116,p.w,.82f*a);
    block(r,c->synopsis,TXT_DET_SIN,p.x,p.y+160,p.w,fminf(114,p.h-160),.95f*a);
}
static void stage_panel(RhRuntime *r,const RhRenderRow *row){
    int i=row->row,c=row_col(r,i);if(c<0)return;
    const RhServiceRow *s=&r->active->rows[i];const RhRowGeometry *m=&r->session.home.geometry[i];const RhGeometry *g=&r->session.config.geometry;
    const RhStage *st=&r->session.state[i].stage;
    float x=g->content_x-r->session.home.scroll_x[i]+st->position*m->step+m->width+NV_PALCO_INFO_VAO;
    RhCardRect p={x,row->card_y,NV_PALCO_INFO_W,m->height};
    if(p.x+p.w<=0||p.x>=g->width)return;
    if(st->previous>=0&&st->previous<s->count&&st->previous!=c&&st->text<1)stage_text(r,&s->cards[st->previous],p,row->alpha*(1-st->text));
    stage_text(r,&s->cards[c],p,row->alpha*(st->previous==c?1:st->text));
}
static void split_panel(RhRuntime *r,const RhRenderRow *row){
    int i=row->row,c=row_col(r,i);if(c<0)return;
    const RhGeometry *g=&r->session.config.geometry;const RhRowGeometry *m=&r->session.home.geometry[i];
    const RhServiceCard *s=&r->active->rows[i].cards[c];
    RhCardRect p={g->content_x,row->card_y,m->x_offset-NV_DIV_VAO,m->height};
    if(p.w<=0||p.h<=0)return;
    artwork(r,first(s->backdrop,s->poster),p,0,row->focused?3:1,row->alpha,1,r->radius);
    RhGlDraw veil=draw(p,GFX_VEU_CARD,row->alpha,r->radius);veil.color[0]=veil.color[1]=veil.color[2]=0;(void)rh_gl_draw(&r->gl,&veil);
    logo_or_title(r,s,p.x+24,p.y+p.h-30,p.w*.65f,p.h*.36f,row->alpha,3);
    label(r,s->meta,TXT_HERO_META,p.x,p.y+p.h+18,p.w,row->alpha);
    block(r,s->synopsis,TXT_DET_SIN,p.x,p.y+p.h+56,p.w,72,row->alpha*.95f);
    if(row->focused&&r->hit_count<512){int k=r->hit_count++;r->hits[k].rect=p;r->hits[k].row=i;r->hits[k].col=c;}
}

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
    float k=roundf(anim_clamp(row->focus,0,1)*7.f)/7.f;
    unsigned cr=168+(unsigned)(77*k+.5f),cg=173+(unsigned)(73*k+.5f),cb=181+(unsigned)(68*k+.5f);
    float maxw=r->session.config.mobile&&g->height>g->width?g->content_right-g->content_x-76:g->width-g->content_x-180;
    RhTextLine title=rh_text_line(r->text,TXT_ROW_TITULO,s->title,1,(cr<<16)|(cg<<8)|cb);
    if(title.tex&&maxw>0){
        rh_gl_push_clip(&r->gl,g->content_x,row->y,maxw,title.h);
        (void)rh_text_draw(r->text,title,g->content_x,row->y,row->alpha);
        rh_gl_pop_clip(&r->gl);
    }
    if(row->type==FILEIRA_TOP10_NUM)(void)rank_alpha(r,row->row);
    if(row->type==FILEIRA_LINHA_TEMPO)timeline(r,row);
    if(row->type==FILEIRA_PALCO)stage_panel(r,row);
    if(row->type==FILEIRA_HEROI_DIVIDIDO)split_panel(r,row);
    if(s->kind==RH_ROW_LOADING){
        request_page(r,RH_ACTION_LOAD,row->row);
        const RhRowGeometry *m=&r->session.home.geometry[row->row];
        for(float x=g->content_x;x<g->content_right;x+=m->step)
            solid(r,(RhCardRect){x,row->card_y,m->width,m->height},r->radius,.10f,row->alpha);
    }
}
static void stack_card(RhRuntime *r,const RhServiceRow *row,RhCardRect q,float alpha,float focus){
    float k=fminf(q.w/680.f,q.h/320.f),w=178*k,h=q.h-72*k;
    int n=row->count<6?row->count:6;
    for(int i=0;i<n;i++){
        const RhServiceCard *s=&row->cards[i];
        RhCardRect p={q.x+(20+i*78)*k,q.y+18*k,w,h};
        artwork(r,first(s->poster,s->backdrop),p,0,focus>.5f?3:1,alpha,focus,r->radius);
    }
    char text[100];snprintf(text,sizeof text,"Ranking  ·  Explore the first %d",row->count);
    label(r,text,TXT_CAPTION,q.x+24*k,q.y+q.h-42*k,q.w-48*k,alpha);
    if(focus>.01f&&r->session.config.geometry.focus_border){
        RhGlDraw ring=draw(q,GFX_ANEL,alpha*focus,r->radius);ring.par[0]=NV_ANEL_FOCO/q.h;
        (void)rh_gl_draw(&r->gl,&ring);
    }
}
/* Legacy continuar.c: original card composition and no empty progress rail.
 * Presentation data arrives through the existing host snapshot (RBH5). */
static void cw_line(RhRuntime *r,const char *str,TxtEstilo style,float x,float y,float width,unsigned color,float a){
    if(width<=0||!str||!*str)return;
    RhTextLine line=rh_text_line(r->text,style,str,1,color);
    if(!line.tex)return;
    /* Use draw quad width to clip texture via parent card scissor; the
     * label helper handles truncation without changing the outer clip. */
    if(line.w>width){label(r,str,style,x,y,width,a);return;}
    (void)rh_text_draw(r->text,line,x,y,a);
}
static float cw_shown(RhRuntime *r,const RhServiceCard *s){
    int slot=-1,oldest=0;
    for(int i=0;i<64;i++){
        if(!strcmp(r->cw_progress[i].id,s->id)){slot=i;break;}
        if((uint32_t)(r->now-r->cw_progress[i].seen)>(uint32_t)(r->now-r->cw_progress[oldest].seen)||!r->cw_progress[i].id[0])oldest=i;
    }
    if(slot<0){slot=oldest;snprintf(r->cw_progress[slot].id,65,"%s",s->id);r->cw_progress[slot].shown=(float)s->progress;}
    r->cw_progress[slot].seen=r->now;
    return r->cw_progress[slot].shown=r->session.config.reduced?(float)s->progress:anim_mola(r->cw_progress[slot].shown,(float)s->progress,r->frame_dt,12);
}
static void cw_card(RhRuntime *r,const RhServiceCard *s,RhCardRect q,float a){
    float scale=q.w/NV_DESTAQUE_W,pad=NV_CW_PAD*scale,width=q.w-2*pad;
    char badge[160]={0};
    if(s->next_up){if(s->air_label&&*s->air_label)snprintf(badge,sizeof badge,"%s",s->air_label);else snprintf(badge,sizeof badge,"Next up");}
    else if(s->remaining_min>0){
        int hh=s->remaining_min/60,mm=s->remaining_min%60;
        if(hh)snprintf(badge,sizeof badge,"%dh %dm left",hh,mm);
        else snprintf(badge,sizeof badge,"%dm left",mm);
    }
    if(*badge){
        RhTextLine l=rh_text_line(r->text,TXT_CW_BADGE,badge,1,0xf5f5f7);
        float bw=l.w+q.w*.055f,bh=l.h+q.h*.045f;
        if(l.tex&&bw<=width){
            RhCardRect b={q.x+q.w-q.w*.028f-bw,q.y+q.h*.05f,bw,bh};
            solid(r,b,q.h*.022f,.035f,.85f*a);
            (void)rh_text_draw(r->text,l,b.x+(bw-l.w)*.5f,b.y+(bh-l.h)*.5f,a);
        }
    }
    int series=!strcmp(s->type,"series"),has_ep=series&&s->episode>0;
    float base=q.y+q.h-30*scale;
    char ep[512]={0};
    if(has_ep)snprintf(ep,sizeof ep,"S%dE%d%s%s",s->season,s->episode,s->meta&&*s->meta?" · ":"",s->meta?s->meta:"");
    RhTextLine episode=rh_text_line(r->text,TXT_CW_META,ep,1,0xe6e8ee);
    if(has_ep){base-=episode.h;cw_line(r,ep,TXT_CW_META,q.x+pad,base,width,0xe6e8ee,a);base-=6*scale;}
    RhArtTexture logo={0};
    if(r->presentation&4u)logo=rh_art_request(r->art,s->logo,0,3);
    if(logo.tex&&logo.w>0&&logo.h>0){
        float aspect=logo.w/(float)logo.h,ww=fminf(width*.78f,q.h*.29f*aspect),hh=ww/aspect;
        base-=hh;RhGlDraw d=draw((RhCardRect){q.x+pad,base,ww,hh},GFX_ARTE,a,0);d.texture=logo.tex;d.texture_aspect=aspect;(void)rh_gl_draw(&r->gl,&d);
    }else{
        RhTextLine title=rh_text_line(r->text,TXT_CW_TITULO,s->title,1,0xf7f8fa);
        base-=title.h;cw_line(r,s->title,TXT_CW_TITULO,q.x+pad,base,width,0xf7f8fa,a);
    }
    float shown=cw_shown(r,s);
    if(shown>.01f){
        float bh=NV_CW_BAR_H*scale,bw2=fminf(width,fmaxf(bh,width*shown/100.f));
        solid(r,(RhCardRect){q.x+pad,q.y+q.h-NV_CW_BAR_BOTTOM*scale-bh,bw2,bh},bh*.5f,.98f,.98f*a);
    }
}
static void card_sink(void *user,const RhRenderCard *card){
    RhRuntime *r=user;const RhServiceRow *row=&r->active->rows[card->row];
    RhCardRect q=card->rect;float radius=r->radius,alpha=card->alpha;
    const RhGeometry *g=&r->session.config.geometry;
    if(card->type==FILEIRA_HEROI_DIVIDIDO){
        float left=g->content_x+r->session.home.geometry[card->row].x_offset;
        if(card->focused||q.x<left-1)return;
    }
    if(q.x+q.w<0||q.x>g->width||q.y+q.h+NV_TEMPO_FAIXA_H<0||q.y>g->height)return;
    int portrait=r->session.config.mobile&&g->height>g->width;
    float cut=portrait&&!g->hero_enabled?132.f:r->session.stage_split?fmaxf(0,(NV_SHELF_TOP-96.f)*g->anchor_k):0;
    if(r->hit_count<512&&q.y+q.h>cut){int i=r->hit_count++;RhCardRect visible=q;if(visible.y<cut){visible.h-=cut-visible.y;visible.y=cut;}r->hits[i].rect=visible;r->hits[i].row=card->row;r->hits[i].col=card->col;}
    if(card->type==FILEIRA_TOP10&&r->session.rows[card->row].stacked){stack_card(r,row,q,alpha,card->focus);return;}
    if(card->type==FILEIRA_REDONDA)radius=fminf(q.w,q.h)*.5f;
    if(card->focused&&row->kind==RH_ROW_CATALOG&&row->view_all&&card->col>=row->count-5)
        request_page(r,RH_ACTION_MORE,card->row);
    if(card->view_all){
        float f=card->focus,lum=(card->type==FILEIRA_PALCO?.035f:.06f)+.10f*f;
        solid(r,q,radius,1,lum*alpha);
        if(card->type!=FILEIRA_PALCO){
            RhGlDraw border=draw(q,GFX_ANEL,(.12f+.70f*f)*alpha,radius);border.par[0]=2.f/q.h;(void)rh_gl_draw(&r->gl,&border);
        }
        RhTextLine arrow=rh_text_line(r->text,TXT_TITULO2,"\xe2\x86\x92",1,0xecedf2);
        RhTextLine caption=rh_text_line(r->text,TXT_ROW_TITULO,"See all",1,f>.5f?0xffffff:0xbec2cb);
        float by=q.y+(q.h-arrow.h-14-caption.h)*.5f;
        if(arrow.tex)(void)rh_text_draw(r->text,arrow,q.x+(q.w-arrow.w)*.5f,by,.95f*alpha);
        if(caption.tex)(void)rh_text_draw(r->text,caption,q.x+(q.w-caption.w)*.5f,by+arrow.h+14,alpha);
    } else {
        const RhServiceCard *s=&row->cards[card->col];
        if(card->type==FILEIRA_REDONDA){round_card(r,s,q,card->focus,alpha);card_depth(r,q,radius,alpha,1);return;}
        if(card->type==FILEIRA_TOP10_NUM)numeral(r,card,alpha*rank_alpha(r,card->row));
        if(card->type==FILEIRA_FICHA){
            RhCardRect island=rh_ficha_island(q);
            float a=alpha*(.06f+.94f*card->focus);
            if(island.w>68&&island.h>44){
                if(!rh_gl_glass(&r->gl,island.x,island.y,island.w,island.h,NV_FICHA_RAIO,.60f,a,0,card->focused))
                    solid(r,island,NV_FICHA_RAIO,.14f,a);
                float tx=island.x+34,tw=island.w-68,y=island.y+22;
                label(r,s->title,TXT_ILHA_NOME,tx,y,tw,a);
                y+=40;
                if(s->meta&&*s->meta){label(r,s->meta,TXT_ILHA_META,tx,y,tw,.78f*a);y+=30;}
                if(y+28<island.y+island.h-20)block(r,s->synopsis,TXT_ILHA_TEXTO,tx,y,tw,fminf(112,island.y+island.h-20-y),.66f*a);
            }
            q.w=q.h*2.f/3.f;
        }
        int wide=q.w>q.h||card->open>.15f;
        int expandable=rh_expansion_allowed(card->type,g->landscape_posters,r->session.config.mobile&&g->height>g->width,r->session.config.expand);
        const RhRowGeometry *m=&r->session.home.geometry[card->row];
        int art_wide=rh_expansion_art_wide(card->type,g->landscape_posters,r->session.config.mobile&&g->height>g->width,r->session.config.expand,m->width,m->height);
        const char *key=row->kind==RH_ROW_FOLDER?first(s->poster,s->backdrop):
            art_wide?first(s->backdrop,s->poster):first(s->poster,s->backdrop);
        if(card->focused&&expandable)(void)rh_art_request(r->art,s->logo,0,3);
        int priority=card->focused?3:1;
        RhArtTexture ready=rh_art_request(r->art,key,0,priority);
        const char *alternate=row->kind==RH_ROW_FOLDER?s->backdrop:art_wide?s->poster:s->backdrop;
        if(!ready.tex&&alternate&&*alternate&&(!key||strcmp(key,alternate))){
            RhArtTexture fallback=rh_art_request(r->art,alternate,0,priority);
            if(fallback.tex)ready=fallback;
        }
        /* Reuse the texture already requested, avoiding a second cache scan per card. */
        if(ready.tex){RhGlDraw d=draw(q,GFX_CARD,alpha,radius);d.texture=ready.tex;d.texture_aspect=ready.w/(float)ready.h;d.focus=card->focus;d.cover=1;if(q.w<q.h&&d.texture_aspect>q.w/q.h){float visible=(q.w/q.h)/d.texture_aspect;d.par[1]=anim_clamp((ready.focal_x-.5f)/fmaxf(.001f,1-visible),-.5f,.5f);}(void)rh_gl_draw(&r->gl,&d);}
        else solid(r,q,radius,.10f,alpha);
        if(!ready.tex && !wide && row->kind!=RH_ROW_CONTINUE && row->kind!=RH_ROW_UPCOMING)
            block(r,s->title,TXT_BODY,q.x+12,q.y+q.h*.40f,q.w-24,q.h*.50f,alpha*.84f);
        if(card->focused&&expandable&&card->open>.95f&&!r->clock_focus)video_draw(r,s,q,radius,alpha);
        if(card->type==FILEIRA_TOP10){
            char rank[16];snprintf(rank,sizeof rank,"%d",card->col+1);
            label(r,rank,TXT_RANK_GRANDE,q.x-36,q.y+q.h*.28f,q.w,alpha);
        }
        if(card->type==FILEIRA_POSTER_GRANDE){
            int pref=r->session.rows[card->row].preference;
            int lines=pref==FIL_TIPO_POSTER_GRANDE_P?1:pref==FIL_TIPO_POSTER_GRANDE_G?3:2;
            float pad=lines==1?26:34,y=q.y+q.h-pad-30*lines;
            RhGlDraw veil=draw(q,GFX_VEU_CARD,alpha,radius);veil.color[0]=veil.color[1]=veil.color[2]=0;(void)rh_gl_draw(&r->gl,&veil);
            block(r,s->synopsis,TXT_HERO_SIN,q.x+pad,y,q.w-2*pad,30*lines,alpha*.95f);
            label(r,s->meta,TXT_CW_META,q.x+pad,y-46,q.w-2*pad,alpha);
            logo_or_title(r,s,q.x+pad,y-64,q.w-2*pad,fmaxf(26,q.h*.24f),alpha,card->focused?3:1);
        }else if(card->type==FILEIRA_HEROI){
            RhGlDraw veil=draw(q,GFX_VEU_CARD,alpha,radius);veil.color[0]=veil.color[1]=veil.color[2]=0;(void)rh_gl_draw(&r->gl,&veil);
            float pad=NV_HEROI_PAD,tw=q.w*.44f;
            logo_or_title(r,s,q.x+pad,q.y+q.h*.48f,tw,q.h*.28f,alpha,card->focused?3:1);
            label(r,s->meta,TXT_HERO_META,q.x+pad,q.y+q.h*.54f,tw,alpha);
            block(r,s->synopsis,TXT_HERO_SIN,q.x+pad,q.y+q.h*.65f,tw,q.h*.24f,alpha*.95f);
        }else if(row->kind==RH_ROW_CONTINUE||row->kind==RH_ROW_UPCOMING){
            cw_card(r,s,q,alpha);
        }else if(row->kind==RH_ROW_FOLDER){
            /* Collection artwork often already contains its title. No duplicate label. */
            if(!ready.tex)card_title_logo(r,s,q,alpha,priority,1,0);
        }else if(art_wide||wide||!strcasecmp(row->title,"Latest Malayalam")||!strcasecmp(row->title,"Latest Indian")||!strcasecmp(row->title,"Latest Malayalam - Movies")||!strcasecmp(row->title,"Latest Indian - Movies")){
            if((s->logo&&*s->logo)||!ready.tex||!strcasecmp(row->title,"Latest Malayalam")||!strcasecmp(row->title,"Latest Indian")||!strcasecmp(row->title,"Latest Malayalam - Movies")||!strcasecmp(row->title,"Latest Indian - Movies")||(art_wide&&s->backdrop&&*s->backdrop&&strcmp(s->backdrop,s->poster)))card_title_logo(r,s,q,alpha,priority,expandable?card->open:(q.w>q.h?1.f:0.f),expandable?q.h*m->width/fmaxf(1,m->height):0);
        }else if(r->session.config.geometry.poster_labels&&(!ready.tex||!s->poster||!*s->poster))
            label(r,s->title,TXT_CAPTION,q.x,q.y+q.h+8,q.w,alpha);
        if(row->kind==RH_ROW_CATALOG&&s->rating_tenths>0&&((r->presentation&2u)||((r->presentation&1u)&&card->focused&&m->width<m->height))){
            char score[16];snprintf(score,sizeof score,"%d.%d",s->rating_tenths/10,s->rating_tenths%10);
            float h=fminf(23,q.h*.11f);
            RhTextLine val=rh_text_line(r->text,TXT_MINI,score,1,0xf3f2ef);
            float w=h*190.f/96.f+10+val.w;
            if(q.w>w+16)imdb_badge(r,q.x+q.w-w-12,q.y+q.h-h-(s->progress>0?19:12),h,score,TXT_MINI,alpha);
        }
        if(s->progress>0&&row->kind!=RH_ROW_CONTINUE&&row->kind!=RH_ROW_UPCOMING){
            solid(r,(RhCardRect){q.x+8,q.y+q.h-12,q.w-16,4},2,.35f,alpha);
            solid(r,(RhCardRect){q.x+8,q.y+q.h-12,(q.w-16)*s->progress/100.f,4},2,1,alpha);
        }
    }
    if(!card->view_all)card_depth(r,q,radius,alpha,(row->kind==RH_ROW_CONTINUE||row->kind==RH_ROW_UPCOMING)?2:1);
    if(card->focus>.01f&&g->focus_border&&!(r->ctx_open&&r->ctx_row==card->row&&r->ctx_col==card->col)){
        float pad=NV_ANEL_FOCO*.75f;
        RhCardRect outer={q.x-pad,q.y-pad,q.w+2*pad,q.h+2*pad};
        RhGlDraw ring=draw(outer,GFX_ANEL,alpha*card->focus,radius+pad);ring.par[0]=pad/outer.h;(void)rh_gl_draw(&r->gl,&ring);
    }
}
static void select_hero(RhRuntime *r,int direction,uint32_t now,int manual){
    int n=r->active->hero_count;if(n<2)return;
    int base=r->hero_pending>=0?r->hero_pending:r->hero;
    r->hero_pending=(base+n+direction)%n;r->hero_request_since=now;
    if(manual){
        /* Explicit user selection bypasses the automatic artwork readiness gate. */
        r->hero_previous=r->hero;r->hero=r->hero_pending;r->hero_pending=-1;
        r->hero_slide_dir=direction;r->hero_slide_from=0;
        if(r->pointer_scroll==RH_SCROLL_HERO&&fabsf(r->pointer_hero_dx)>1)
            r->hero_slide_from=anim_clamp(fabsf(r->pointer_hero_dx)/r->session.config.geometry.width,0,1);
        r->hero_fade_since=r->hero_since=now;
    }
}
static void hero_art(RhRuntime *r,const RhServiceCard *c,RhCardRect q,float alpha,float text_h){
    if(alpha<=.001f)return;
    RhArtTexture t=rh_art_request(r->art,first(c->backdrop,c->poster),1,4);
    if(!t.tex&&c->poster&&*c->poster&&strcmp(first(c->backdrop,c->poster),c->poster))t=rh_art_request(r->art,c->poster,0,3);
    if(!t.tex)return;
    RhGlDraw d=draw(q,GFX_VITRINE,alpha,0);d.texture=t.tex;d.texture_aspect=t.w/(float)t.h;
    /* VITRINE's negative-focus path retains cover positioning without its veil. */
    (void)text_h;d.focus=-1.f;d.par[0]=.28f;d.par[1]=0;
    (void)rh_gl_draw(&r->gl,&d);
}
static void hero_meta(const char *input,char *out,size_t cap,char rating[16]){
    snprintf(out,cap,"%s",input?input:"");rating[0]=0;
    char *p=strstr(out,"IMDb ");
    if(p){
        size_t i=0;const char *v=p+5;
        while(i<14&&((v[i]>='0'&&v[i]<='9')||v[i]=='.')){rating[i]=v[i];i++;}
        rating[i]=0;
        if(i){
            char *start=p;
            if(p-out>=4&&!memcmp(p-4," · ",4))start=p-4;
            char *after=p+5+i;
            if(start==out&&!strncmp(after," · ",4))after+=4;
            memmove(start,after,strlen(after)+1);
        }
    }
}
static RhHeroCopy hero_copy_draw(RhRuntime *r,const RhServiceCard *c,float x,float y,float text_h,float a,int compact,int button){
    const RhGeometry *g=&r->session.config.geometry;
    (void)button;
    float width=fminf(840,g->content_right-g->content_x),logoW=fminf(g->width*.22f*r->hero_logo_scale,width);
    float logoH=NV_DIN_LOGO_H*(compact?.75f:1.f)*r->hero_logo_scale;
    char meta[512],rating[16];hero_meta(c->meta,meta,sizeof meta,rating);
    int lines=4;
    RhTextLine syn=rh_text_bounded(r->text,TXT_HERO_SIN,c->synopsis,width,lines,0xffffff);
    float hSin=syn.tex?syn.h:0;
    float base=y+text_h-30;
    float gap=22,minTop=y+(compact?132:54);
    RhHeroCopy p=rh_hero_copy(base,hSin,*meta!=0,*rating!=0,0,logoH,0,gap,minTop,0,0);
    if(compact)while(p.logo<minTop&&hSin>0){
        hSin=fmaxf(0,hSin-NV_LD_HERO_SIN);p=rh_hero_copy(base,hSin,*meta!=0,*rating!=0,0,logoH,0,gap,minTop,0,0);
    }
    logo_or_title(r,c,x,p.logo+p.logoHeight,logoW,p.logoHeight,a,5);
    if(*meta){
        RhTextLine l=rh_text_line(r->text,TXT_HERO_META,meta,1,0xb3b3b3);
        if(l.tex){rh_gl_push_clip(&r->gl,x,p.meta,width,l.h);(void)rh_text_draw(r->text,l,x,p.meta,a);rh_gl_pop_clip(&r->gl);}
    }
    if(*rating)imdb_badge(r,x,p.secondary,28,rating,TXT_HERO_META,a);
    if(hSin>0&&syn.tex&&syn.h<=hSin+2)(void)rh_text_draw(r->text,syn,x,p.synopsis,a);
    return p;
}
static void hero_points(RhRuntime *r,float right,float cy,int n,int selected,float alpha){
    if(n<=1||alpha<=.004f)return;
    if(r->hero_dots<0||r->session.config.reduced||fabsf(r->hero_dots-selected)>1.5f)r->hero_dots=(float)selected;
    else r->hero_dots=anim_mola(r->hero_dots,(float)selected,r->frame_dt,14);
    float w=(n-1)*18+26,x=right-22-14-w;
    for(int i=0;i<2;i++){
        RhArtTexture t=rh_art_request(r->art,rh_hero_arrows[i],0,5);
        if(t.tex){RhGlDraw d=draw((RhCardRect){i?right-22:x-36,cy-11,22,22},GFX_MARCA,.55f*alpha,0);d.texture=t.tex;(void)rh_gl_draw(&r->gl,&d);}
    }
    for(int i=0;i<n;i++){
        float k=fmaxf(0,1-fabsf(i-r->hero_dots)),pw=8+18*k;
        solid(r,(RhCardRect){x,cy-4,pw,8},4,1,(.34f+.61f*k)*alpha);x+=pw+10;
    }
}
static void hero(RhRuntime *r,uint32_t now){
    if(!r->active->home.hero_available||!r->active->hero_count)return;
    RhHomeSession *h=&r->session.home;const RhGeometry *g=&r->session.config.geometry;
    int focused=h->hero_focus&&!r->menu_open&&!r->clock_focus&&!r->ctx_open&&!r->control_open&&!r->aux_mode;
    if(r->hero_logo_scale<=0)r->hero_logo_scale=r->hero_logo_from=1;
    if(focused!=r->hero_visual_focus){r->hero_visual_focus=focused;r->hero_logo_from=r->hero_logo_scale;r->hero_focus_since=now;}
    r->hero_logo_scale=rh_hero_focus_scale(r->hero_logo_from,focused,(float)(now-r->hero_focus_since),r->session.config.reduced);
    if(r->hero>=r->active->hero_count)r->hero=0;
    if(!r->hero_since)r->hero_since=now;
    if(h->hero_focus&&!r->ctx_open&&!r->menu_open&&!r->clock_focus&&r->hero_pending<0&&!video_matches(r,&r->active->heroes[r->hero])&&now-r->hero_since>=NV_HERO_INTERVALO_MS)select_hero(r,1,now,0);
    if(r->hero_pending>=0&&!r->ctx_open&&!r->menu_open&&!r->clock_focus){
        const RhServiceCard *p=&r->active->heroes[r->hero_pending];
        const char *key=first(p->backdrop,p->poster);
        RhArtTexture t=rh_art_request(r->art,key,1,4);
        if(t.tex||!key||!*key||now-r->hero_request_since>=1500u){
            r->hero_previous=r->hero;r->hero=r->hero_pending;r->hero_pending=-1;
            r->hero_fade_since=now;r->hero_since=now;r->hero_slide_dir=1;r->hero_slide_from=0;
        }
    }
    if(h->hero_focus&&r->active->hero_count>1){
        int n=r->active->hero_count;
        for(int dir=-1;dir<=1;dir+=2){
            const RhServiceCard *next=&r->active->heroes[(r->hero+n+dir)%n];
            (void)rh_art_request(r->art,next->logo,0,2);
            (void)rh_art_request(r->art,first(next->backdrop,next->poster),1,2);
        }
    }
    RhGeometryVariant variant={0};variant.mobile=r->session.config.mobile;variant.stage_split=r->session.stage_split;
    int compact=r->session.config.mobile&&g->height>g->width;
    float y=fminf(0,-(h->scroll_y+rh_dynamic_variant_hero_push(g,&variant)));
    float art_h=compact?600:g->height;
    float text_h=compact?art_h:fminf(art_h,fmaxf(NV_DIN_HERO_H,g->height-22));
    float slide=-y;
    float t=anim_clamp((slide-NV_DIN_ARTE_FADE_A)/(NV_DIN_ARTE_FADE_B-NV_DIN_ARTE_FADE_A),0,1);
    float artAlpha=1-t*t*(3-2*t),copyAlpha=anim_clamp(1-slide/320.f,0,1);
    if(y+art_h<=0||artAlpha<=.001f)return;
    int n=r->active->hero_count,current=r->hero,previous=r->hero_previous;
    float dAnt=0,dAtu=0,fade=1;int sliding=0;
    if(r->pointer_down&&r->pointer_moved&&r->pointer_scroll==RH_SCROLL_HERO&&n>1){
        float d=anim_clamp(r->pointer_hero_dx/g->width,-1,1);
        int dir=d<0?1:-1;previous=current;current=(current+n+dir)%n;
        dAnt=d*.04f*.72f;dAtu=(dir+d)*.07f*.72f;fade=fabsf(d);sliding=1;
    }else if(previous>=0&&previous<n&&previous!=current){
        if(r->hero_slide_dir){
            float time=r->session.config.reduced?1:fminf(1,(now-r->hero_fade_since)/RH_HERO_DESLIZA_MS);
            float p=anim_mistura(r->hero_slide_from,1,rh_hero_ease(time,.2f,.76f,.27f,1.f));
            if(time<1){dAnt=-r->hero_slide_dir*p*.04f*.72f;dAtu=r->hero_slide_dir*(1-p)*.07f*.72f;fade=anim_mistura(r->hero_slide_from,1,rh_hero_ease(time,.25f,.1f,.25f,1.f));sliding=1;}
            else r->hero_previous=-1;
        }else{
            fade=r->session.config.reduced?1:fminf(1,(now-r->hero_fade_since)/NV_HERO_FADE_MS);
            if(fade>=1)r->hero_previous=-1;
        }
    }
    RhCardRect bg={0,y,g->width,art_h};
    if(previous>=0&&previous<n&&(sliding||fade<1)){
        RhCardRect old=bg;old.x=dAnt*bg.w;hero_art(r,&r->active->heroes[previous],old,artAlpha,text_h);
    }
    bg.x=dAtu*bg.w;
    const RhServiceCard *c=&r->active->heroes[current];
    hero_art(r,c,bg,artAlpha*fade,text_h);
    if(focused&&!sliding)video_draw(r,c,bg,0,fade*artAlpha);
    if(copyAlpha<=.004f)return;
    float incoming=fade;
    if(previous>=0&&previous<n&&(sliding||fade<1))hero_copy_draw(r,&r->active->heroes[previous],g->content_x+dAnt*bg.w,y,text_h,copyAlpha*(1-incoming),compact,0);
    (void)hero_copy_draw(r,c,g->content_x+dAtu*bg.w,y,text_h,copyAlpha*incoming,compact,0);
    hero_points(r,g->width-g->content_x,y+text_h-14,n,current,copyAlpha);
}
void rh_runtime_menu_mask(RhRuntime *r,int mask){if(r){r->cw_manual=!!(mask&128);r->menu_mask=(mask&127)|((mask>>1)&384);if(r->menu_index<RH_TV_COUNT&&!(r->menu_mask&(1<<r->menu_index)))r->menu_index=0;}}
/* Legacy Dynamic layout moves Streaming folders out of the Home catalogue. */
static int streaming_count(const RhRuntime *r){return r->active?r->active->streaming_count:0;}
static int menu_move(const RhRuntime *r,int delta){
    int cur=r->menu_index,n=streaming_count(r);
    if(cur>=RH_TV_STREAM_FIRST){
        if(!n)return 4;
        if(delta<0&&cur==RH_TV_STREAM_FIRST)return 4;
        int next=cur+delta;return next<RH_TV_STREAM_FIRST?RH_TV_STREAM_FIRST:next>=RH_TV_STREAM_FIRST+n?RH_TV_STREAM_FIRST+n-1:next;
    }
    int next=rh_tv_move(r->menu_mask,cur,delta);
    return cur==4&&delta>0&&n>0?RH_TV_STREAM_FIRST:next;
}
static void menu_open(RhRuntime *r){r->control_open=0;r->menu_open=1;r->menu_index=r->sidebar_only?r->sidebar_selected:0;r->clock_focus=0;}
void rh_runtime_sidebar_mode(RhRuntime *r,int selected,GLuint backdrop){
    if(!r)return;
    r->sidebar_pill_only=selected>=16&&selected<16+RH_TV_COUNT;
    if(r->sidebar_pill_only)selected-=16;
    r->sidebar_only=selected>=0&&selected<RH_TV_COUNT;
    r->sidebar_selected=r->sidebar_only?selected:0;r->sidebar_backdrop=backdrop;r->sidebar_closing=0;
    if(r->sidebar_only){
        if(r->sidebar_pill_only){r->menu_open=0;r->menu_index=selected;r->menu_alpha=1;r->menu_t=r->menu_v=0;}
        else menu_open(r);
        rh_gl_forget_texture(&r->gl);
    }else r->menu_open=0;
}
int rh_runtime_sidebar_pill_bounds(RhRuntime *r,float bounds[4]){
    if(!r||!bounds||!r->attached||!r->sidebar_pill_only||!r->active||r->sidebar_pill_rect.w<=0)return 0;
    int id=r->sidebar_selected;
    if(rh_tv_icons[id]&&!rh_art_request(r->art,rh_tv_icons[id],0,5).tex)return 0;
    RhCardRect p=r->sidebar_pill_rect;
    bounds[0]=p.x;bounds[1]=p.y;bounds[2]=p.w;bounds[3]=p.h;return 1;
}
static void menu_dismiss(RhRuntime *r){r->menu_open=0;if(r->sidebar_only)r->sidebar_closing=1;}
static int menu_select(RhRuntime *r,int id){
    if(!r->active||id<0)return 0;
    if(id>=RH_TV_STREAM_FIRST){
        int col=id-RH_TV_STREAM_FIRST;
        if(col<0||col>=streaming_count(r))return 0;
        r->menu_open=0;return rh_runtime_request(r,RH_ACTION_FOLDER,-2,col);
    }
    if(!(r->menu_mask&(1<<id)))return 0;
    r->menu_open=0;
    int command=100+id;
    if(id==RH_TV_GUIDE||id==RH_TV_STATS){r->aux_mode=r->sidebar_only?0:id==RH_TV_GUIDE?1:2;r->aux_focus=r->aux_first=0;r->pointer_inertia=0;r->clock_focus=0;command=id==RH_TV_GUIDE?115:116;}
    RhServiceAction a={r->active->epoch,r->active->revision,RH_ACTION_HOST,-1,command};
    if(r->cb.action)r->cb.action(r->cb.user,&a);
    return 1;
}
void rh_runtime_open_aux(RhRuntime *r,int mode){
    if(!r||!r->active||mode<1||mode>2)return;
    r->aux_mode=mode;r->aux_focus=r->aux_first=0;
    r->menu_open=r->clock_focus=r->control_open=r->ctx_open=r->pointer_inertia=0;
}
/* Adapted from Legacy tvDesenhar/tvAtualizar. Draw coordinates below use
 * its menu layer scale (0.9 at the default interface scale). */
void rh_runtime_accent(RhRuntime *r,unsigned color){if(r)r->accent_color=color&0xffffffu;}
void rh_runtime_profile(RhRuntime *r,const char *name,const char *avatar,unsigned color){
    if(!r)return;
    snprintf(r->profile_name,sizeof r->profile_name,"%s",name?name:"");
    snprintf(r->profile_avatar,sizeof r->profile_avatar,"%s",avatar?avatar:"");
    r->profile_color=color&0xffffffu;
}
static void time_text(char *value,size_t n){
    time_t now=time(NULL);struct tm tm;
    if(!localtime_r(&now,&tm)||!strftime(value,n,"%I:%M %p",&tm)){value[0]=0;return;}
    if(value[0]=='0')memmove(value,value+1,strlen(value));
}
static void menu_hit(RhRuntime *r,RhCardRect q,int id){
    if(r->hit_count<512){int k=r->hit_count++;r->hits[k].rect=q;r->hits[k].row=-4;r->hits[k].col=id;}
}
static void menu_label(RhRuntime *r,const char *name,TxtEstilo style,float x,float cy,float w,float scale,unsigned color,float alpha){
    RhTextLine l=rh_text_line(r->text,style,name,scale,color);
    if(l.tex&&w>0){
        /* Existing parent scissor stays active. Reject excess width rather
         * than unclip its child and leak into the page. */
        if(l.w<=w)(void)rh_text_draw(r->text,l,x,cy-l.h*.5f,alpha);
        else{
            RhGlDraw d=draw((RhCardRect){x,cy-l.h*.5f,w,l.h},GFX_TEXTO,alpha,0);
            d.texture=l.tex;d.texture_aspect=l.w/l.h;(void)rh_gl_draw(&r->gl,&d);
        }
    }
}
static void menu_icon(RhRuntime *r,int id,float cx,float cy,float size,float focus,float alpha){
    if(id<0||id>=RH_TV_COUNT||!rh_tv_icons[id])return;
    RhArtTexture icon=rh_art_request(r->art,rh_tv_icons[id],0,5);
    if(!icon.tex)return;
    RhGlDraw d=draw((RhCardRect){cx-size*.5f,cy-size*.5f,size,size},GFX_MARCA,alpha*(focus>.5f?1:.85f),0);
    d.texture=icon.tex;d.color[0]=d.color[1]=d.color[2]=focus>.5f?.08f:1;
    (void)rh_gl_draw(&r->gl,&d);
}
static void menu_avatar(RhRuntime *r,RhCardRect q,float a,float scale){
    RhArtTexture tex=rh_art_request(r->art,r->profile_avatar,0,5);
    if(tex.tex){
        RhGlDraw d=draw(q,GFX_AVATAR,a,0);d.texture=tex.tex;d.texture_aspect=tex.w/(float)tex.h;d.par[1]=.10f;
        (void)rh_gl_draw(&r->gl,&d);return;
    }
    RhGlDraw d=draw(q,GFX_COR,a,q.h*.5f);
    d.color[0]=((r->profile_color>>16)&255)/255.f;d.color[1]=((r->profile_color>>8)&255)/255.f;d.color[2]=(r->profile_color&255)/255.f;
    (void)rh_gl_draw(&r->gl,&d);
    char initials[3]={'?',0,0};
    if(r->profile_name[0]&&(unsigned char)r->profile_name[0]<128){initials[0]=r->profile_name[0];const char *p=strchr(r->profile_name,' ');if(p&&p[1]&&(unsigned char)p[1]<128)initials[1]=p[1];}
    RhTextLine line=rh_text_line(r->text,TXT_CAPTION2,initials,scale,0xffffff);
    if(line.tex)(void)rh_text_draw(r->text,line,q.x+(q.w-line.w)*.5f,q.y+(q.h-line.h)*.5f,a);
}
static float menu_stream_ease(float t){t=anim_clamp(t,0,1);return t>=1?1:1-powf(2,-10*t);}
static void menu_draw(RhRuntime *r){
    const RhGeometry *g=&r->session.config.geometry;
    float dt=r->frame_dt;int reduced=r->session.config.reduced;
    float scale=.9f;
    float pill_target=r->sidebar_only||r->session.home.hero_focus?1:0;
    r->menu_alpha=reduced?pill_target:anim_mola(r->menu_alpha,pill_target,dt,RH_TV_MOLA_PILULA);
    float target=r->menu_open?1:0;
    r->menu_t=anim_mola2_reduzida(&r->menu_v,r->menu_t,target,dt,r->menu_open?RH_TV_MOLA_ABRE:RH_TV_MOLA_FECHA,reduced);
    if(!r->menu_open&&r->menu_t<.002f)r->menu_t=r->menu_v=r->menu_scroll=r->menu_scroll_v=r->menu_panel_h=0;
    float v=anim_clamp(r->menu_t,0,1),pa=r->menu_alpha;
    if(v<=.001f&&pa<=.01f)return;
    for(int i=0;i<RH_TV_COUNT;i++){
        float f=r->menu_open&&r->menu_index==i?1:0;
        r->menu_focus[i]=reduced?f:anim_mola(r->menu_focus[i],f,dt,f>r->menu_focus[i]?NV_MOLA_FOCO:60);
    }
    float ys[RH_TV_COUNT],base=rh_tv_layout(r->menu_mask,ys);
    int sn=streaming_count(r);
    if(r->menu_index>=RH_TV_STREAM_FIRST+sn)r->menu_index=4;
    int expanded=r->menu_index>=RH_TV_STREAM_FIRST;
    if(expanded!=r->menu_stream_expanded){r->menu_stream_expanded=expanded;r->menu_stream_t=0;}
    r->menu_stream_t=reduced?1000.f:fminf(1000.f,r->menu_stream_t+dt);
    float section=base-RH_TV_PAD_BASE,total=base+(sn?(expanded?RH_TV_STREAM_HEADER+sn*RH_TV_LINHA_H:RH_TV_STREAM_HINT):0);
    float vis=fminf(total,g->height/scale-2*RH_TV_PAINEL_Y);
    float y0=expanded?section+RH_TV_STREAM_HEADER+(r->menu_index-RH_TV_STREAM_FIRST)*RH_TV_LINHA_H:ys[r->menu_index],want=r->menu_scroll,fh=r->menu_index==6?RH_TV_CAB_H:RH_TV_LINHA_H,slack=RH_TV_LINHA_H*.5f;
    if(y0>=0){if(y0-slack<want)want=y0-slack;if(y0+fh+slack>want+vis)want=y0+fh+slack-vis;}
    want=anim_clamp(want,0,fmaxf(0,total-vis));
    if(v>.001f)r->menu_scroll=anim_mola2_reduzida(&r->menu_scroll_v,r->menu_scroll,want,dt,RH_TV_MOLA_ROLAR,reduced);
    int current=r->sidebar_only?r->sidebar_selected:0;
    RhTextLine home=rh_text_line(r->text,TXT_BODY,rh_tv_names[current],scale,0xf5f5f8);
    RhCardRect P={66*scale,44*scale,91*scale+home.w,60*scale};
    if(r->sidebar_pill_only)r->sidebar_pill_rect=P;
    RhCardRect Q={RH_TV_PAINEL_X*scale,RH_TV_PAINEL_Y*scale,RH_TV_PAINEL_W*scale,vis*scale};
    if(reduced||r->menu_panel_h<=0)r->menu_panel_h=Q.h;else r->menu_panel_h=Q.h+(r->menu_panel_h-Q.h)*expf(-RH_TV_STREAM_HEIGHT_SPEED*dt);
    RhCardRect R={anim_mistura(P.x,Q.x,v),anim_mistura(P.y,Q.y,v),anim_mistura(P.w,Q.w,v),anim_mistura(P.h,r->menu_panel_h,v)};
    float radius=anim_mistura(P.h*.5f,RH_TV_RAIO*scale,v);
    float alpha=pa+(1-pa)*fminf(1,v*3);
    if(v>.01f){
        float edge=Q.x+Q.w+12*scale;
        solid(r,(RhCardRect){0,0,edge,g->height},0,0,.22f*v);
        for(int i=1;i<=15;i++)solid(r,(RhCardRect){edge+(i-1)*20*scale,0,20*scale,g->height},0,0,.22f*v*(1-i/16.f));
    }
    if(r->menu_open){menu_hit(r,(RhCardRect){0,0,g->width,g->height},-2);menu_hit(r,R,-3);}
    if(!rh_gl_glass(&r->gl,R.x,R.y,R.w,R.h,radius,RH_TV_MIOLO_MIN,alpha,0,1))solid(r,R,radius,.1f,alpha);
    float ap=alpha*fmaxf(0,1-v*3);
    if(ap>.01f){
        menu_label(r,"‹",TXT_HEADLINE,40*scale,P.y+P.h*.5f,26*scale,scale,0xf5f5f8,ap*.9f);
        float cy=P.y+P.h*.5f,cx=P.x+30*scale;
        solid(r,(RhCardRect){cx-23*scale,cy-23*scale,46*scale,46*scale},23*scale,1,.22f*ap);
        menu_icon(r,current,cx,cy,24*scale,0,ap);
        if(home.tex)(void)rh_text_draw(r->text,home,P.x+67*scale,cy-home.h*.5f,ap);
        if(!r->menu_open&&pa>.5f)menu_hit(r,(RhCardRect){40*scale,P.y,P.x+P.w-40*scale,P.h},-1);
    }
    float ac=anim_clamp((v-.22f)/.70f,0,1);if(ac<=.01f)return;
    rh_gl_push_clip(&r->gl,R.x,R.y,R.w,R.h);
    float top=Q.y-r->menu_scroll*scale;
    for(int i=0;i<RH_TV_COUNT;i++){
        int id=rh_tv_order[i];if(ys[id]<0)continue;
        float cy=top+(id==6?50:ys[id]+RH_TV_LINHA_H*.5f)*scale;
        RhCardRect q={Q.x+RH_TV_PAD_X*scale,cy-RH_TV_PILULA_H*.5f*scale,Q.w-2*RH_TV_PAD_X*scale,RH_TV_PILULA_H*scale};
        if(q.y+q.h<Q.y||q.y>Q.y+Q.h)continue;
        float f=r->menu_focus[id],grow=RH_TV_FOCO_CRESC*f*scale;
        if(id==current&&f<.99f)solid(r,q,q.h*.5f,1,.12f*(1-f)*ac);
        if(f>.01f)solid(r,(RhCardRect){q.x-grow,q.y-grow,q.w+2*grow,q.h+2*grow},q.h*.5f+grow,.98f,f*ac);
        float cx=q.x+RH_TV_COL_CX*scale,tx=q.x+RH_TV_ROT_X*scale;
        unsigned color=f>.5f?0x161616:0xebebeb;
        if(id==6){
            menu_avatar(r,(RhCardRect){cx-22*scale,cy-22*scale,44*scale,44*scale},ac,scale);
            char clock[32];time_text(clock,sizeof clock);
            RhTextLine line=rh_text_line(r->text,TXT_DET_META2,clock,scale,f>.5f?0x464646:0xc8c8c8);
            float right=Q.x+Q.w-24*scale;
            if(line.tex)(void)rh_text_draw(r->text,line,right-line.w,cy-line.h*.5f,ac);
            menu_label(r,r->profile_name[0]?r->profile_name:"Profile",TXT_PG_RELOGIO,tx,cy,right-line.w-16*scale-tx,scale,color,ac);
        }else{
            float chip=RH_TV_CHIP*scale;
            solid(r,(RhCardRect){cx-chip*.5f,cy-chip*.5f,chip,chip},chip*.5f,1-f,anim_mistura(.16f,.07f,f)*ac);
            menu_icon(r,id,cx,cy,RH_TV_ICONE*scale,f,ac);
            menu_label(r,rh_tv_names[id],TXT_TV_ROTULO,tx,cy,q.x+q.w-tx-16*scale,scale,color,ac);
        }
        if(r->menu_open&&q.y>=Q.y-1&&q.y+q.h<=Q.y+Q.h+1&&q.y+q.h<=R.y+R.h+1&& (id!=6||(r->menu_mask&64)))menu_hit(r,q,id);
    }
    if(sn){
        float hx=Q.x+RH_TV_PAD_X*scale,hw=Q.w-2*RH_TV_PAD_X*scale;
        float e=menu_stream_ease((r->menu_stream_t-(expanded?RH_TV_STREAM_STEP:0))/RH_TV_STREAM_DUR);
        float hy=top+(section+(expanded?RH_TV_STREAM_HEADER:RH_TV_STREAM_HINT)*.5f)*scale+RH_TV_STREAM_DY*(1-e)*scale;
        menu_label(r,expanded?"STREAMING":"↓  Scroll down for streaming",expanded?TXT_TV_ROTULO:TXT_DET_META2,hx,hy,hw,scale,0xc8c8c8,ac*e);
        if(!expanded&&r->menu_open&&hy+RH_TV_STREAM_HINT*.5f*scale<=R.y+R.h)menu_hit(r,(RhCardRect){hx,hy-RH_TV_STREAM_HINT*.5f*scale,hw,RH_TV_STREAM_HINT*scale},RH_TV_STREAM_FIRST);
        if(expanded)for(int i=0;i<sn;i++){
            float rise=menu_stream_ease((r->menu_stream_t-(i+2)*RH_TV_STREAM_STEP)/RH_TV_STREAM_DUR);
            float opacity=ac*rise;
            float cy=top+(section+RH_TV_STREAM_HEADER+(i+.5f)*RH_TV_LINHA_H+RH_TV_STREAM_DY*(1-rise))*scale;
            RhCardRect q={hx,cy-RH_TV_PILULA_H*.5f*scale,hw,RH_TV_PILULA_H*scale};
            if(q.y+q.h<Q.y||q.y>Q.y+Q.h)continue;
            float f=r->menu_index==i+RH_TV_STREAM_FIRST?1:0;
            if(f>0)solid(r,q,q.h*.5f,.98f,opacity);
            const RhServiceCard *card=&r->active->streaming[i];
            float cx=q.x+RH_TV_COL_CX*scale,d=48*scale,tx=q.x+RH_TV_ROT_X*scale;
            RhArtTexture t=rh_art_request(r->art,card->poster,0,5);
            if(t.tex){RhGlDraw art=draw((RhCardRect){cx-d*.5f,cy-d*.5f,d,d},GFX_AVATAR,opacity,0);art.texture=t.tex;art.texture_aspect=t.w/(float)t.h;(void)rh_gl_draw(&r->gl,&art);}
            menu_label(r,card->title,TXT_TV_ROTULO,tx,cy,q.x+q.w-tx-16*scale,scale,f>.5f?0x161616:0xebebeb,opacity);
            if(rise>.8f&&r->menu_open&&q.y>=Q.y&&q.y+q.h<=Q.y+Q.h&&q.y+q.h<=R.y+R.h)menu_hit(r,q,RH_TV_STREAM_FIRST+i);
        }
    }
    rh_gl_pop_clip(&r->gl);
}
/* Native context island: real framebuffer glass, original Legacy geometry,
 * stable card identity across catalog publication; Android owns actual actions. */
enum {CTX_DETAILS,CTX_TITLE_OPTIONS,CTX_ROW_STYLE,CTX_RESUME,CTX_RESTART,CTX_STREAM,CTX_WATCHED,CTX_INSTANT,CTX_TITLE_HISTORY,CTX_DISMISS};
static int context_valid(RhRuntime *r){
    if(!r->active||r->ctx_col<0)return 0;
    if(r->ctx_row==-1)return r->ctx_col<r->active->hero_count;
    return r->ctx_row>=0&&r->ctx_row<r->active->count&&r->ctx_col<r->active->rows[r->ctx_row].count;
}
static const RhServiceCard *context_card(RhRuntime *r){
    if(!context_valid(r))return NULL;
    return r->ctx_row==-1?&r->active->heroes[r->ctx_col]:&r->active->rows[r->ctx_row].cards[r->ctx_col];
}
static void context_anchor(RhRuntime *r){
    if(!context_valid(r)||r->ctx_row==-1||r->clock_ctx)return;
    for(int i=r->hit_count-1;i>=0;i--)if(r->hits[i].row==r->ctx_row&&r->hits[i].col==r->ctx_col){
        r->ctx_anchor=r->hits[i].rect;return;
    }
}
static void context_hit(RhRuntime *r,RhCardRect q,int col){
    if(r->hit_count<512){int k=r->hit_count++;r->hits[k].rect=q;r->hits[k].row=-5;r->hits[k].col=col;}
}
enum {CTX_POSTER=1,CTX_STYLES=2,CTX_SIZE=3};
static void context_size_stop(RhRuntime *r){r->ctx_dir=0;r->ctx_size_since=r->ctx_size_last=0;r->ctx_size_fraction=0;}
static void context_preview(RhRuntime *r,int style,int milli){
    if(!context_valid(r))return;
    RhRowConfig cfg;TipoFileira type;
    if(rh_catalog_preview_style(r->active,r->ctx_row,style,milli,&cfg,&type)){
        (void)rh_render_preview_style(&r->session,r->ctx_row,type,&cfg,1);
        rh_render_touch_select(&r->session,r->ctx_row,cfg.stacked?0:r->ctx_col);
    }
}
static void context_restore(RhRuntime *r){
    if(!context_valid(r))return;
    const RhServiceCatalog *c=r->active;int i=r->ctx_row;
    if(c->rows[i].preference==r->ctx_base_style&&c->rows[i].size_milli==r->ctx_sizes[r->ctx_base_style]){
        (void)rh_render_preview_style(&r->session,i,c->home_rows[i].geometry.type,&c->configs[i],0);
        rh_render_touch_select(&r->session,i,c->configs[i].stacked?0:r->ctx_col);
    }else context_preview(r,r->ctx_base_style,r->ctx_sizes[r->ctx_base_style]);
}
static void context_close(RhRuntime *r){
    if(r->ctx_open>=CTX_STYLES){if(r->ctx_open==CTX_SIZE)r->ctx_sizes[r->ctx_style]=r->ctx_size_before;context_restore(r);}
    r->ctx_open=0;r->clock_ctx=0;r->ctx_alpha=0;r->preview_row=-3;context_size_stop(r);
}
static void context_choose_style(RhRuntime *r,int id){
    if(!rh_style_visible(id))return;
    r->ctx_style=id;r->ctx_focus=rh_style_index(id);context_preview(r,id,r->ctx_sizes[id]);
}
static int context_save(RhRuntime *r,int stay){
    if(!context_valid(r))return 0;
    if(!rh_runtime_request(r,RH_ACTION_STYLE_APPLY,r->ctx_row,r->ctx_style*10000+r->ctx_sizes[r->ctx_style]))return 0;
    r->ctx_base_style=r->ctx_style;context_size_stop(r);
    if(stay){r->ctx_open=CTX_STYLES;r->ctx_focus=rh_style_index(r->ctx_style);}
    else{r->ctx_open=0;r->ctx_alpha=0;r->preview_row=-3;}
    return 1;
}
static void context_resize(RhRuntime *r,int dp){
    int next=rh_dp_clamp(r->ctx_style,dp);
    if(next==r->ctx_dp)return;
    r->ctx_dp=next;r->ctx_reset=0;r->ctx_sizes[r->ctx_style]=rh_dp_to_milli(next);
    context_preview(r,r->ctx_style,r->ctx_sizes[r->ctx_style]);
}
static void context_resize_x(RhRuntime *r,float x){
    if(r->ctx_track.w<=0)return;
    float p=anim_clamp((x-r->ctx_track.x)/r->ctx_track.w,0,1);
    context_resize(r,(int)lroundf(RH_SIZE_MIN+p*(rh_style_max_dp(r->ctx_style)-RH_SIZE_MIN)));
}
static void context_tick(RhRuntime *r,uint32_t now){
    if(r->ctx_open!=CTX_SIZE||!r->ctx_dir)return;
    uint32_t elapsed=now-r->ctx_size_since,interval=now-r->ctx_size_last;r->ctx_size_last=now;
    if(elapsed<=350||!interval)return;
    float dt=(interval>80?80:interval)/1000.f,ramp=fminf(1,(elapsed-350)/1100.f);
    r->ctx_size_fraction+=(9+221*ramp*ramp)*dt;
    int steps=(int)r->ctx_size_fraction;
    if(steps){r->ctx_size_fraction-=steps;context_resize(r,r->ctx_dp+r->ctx_dir*steps);}
}
static void context_back(RhRuntime *r){
    if(r->ctx_open==CTX_SIZE){
        context_size_stop(r);r->ctx_sizes[r->ctx_style]=r->ctx_size_before;
        context_preview(r,r->ctx_style,r->ctx_size_before);r->ctx_open=CTX_STYLES;r->ctx_focus=rh_style_index(r->ctx_style);
    }else if(r->ctx_open==CTX_STYLES){
        context_restore(r);r->ctx_open=CTX_POSTER;
        r->ctx_focus=context_valid(r)&&r->active->rows[r->ctx_row].kind==RH_ROW_FOLDER?1:2;
        memset(r->ctx_focus_a,0,sizeof r->ctx_focus_a);
    }else context_close(r);
}
static int context_open(RhRuntime *r,int row,int col){
    if(!r->active||col<0)return 0;
    r->clock_ctx=0;
    if(row==-1){
        if(col>=r->active->hero_count)return 0;
        const RhServiceCard *c=&r->active->heroes[col];const RhGeometry *g=&r->session.config.geometry;
        r->ctx_row=-1;r->ctx_col=col;r->ctx_open=CTX_POSTER;r->ctx_focus=0;r->ctx_alpha=0;
        r->ctx_key[0]=0;snprintf(r->ctx_id,sizeof r->ctx_id,"%s",c->id);snprintf(r->ctx_type,sizeof r->ctx_type,"%s",c->type);
        r->ctx_anchor=(RhCardRect){g->content_x,g->height*.24f,fminf(500,g->width*.42f),fminf(480,g->height*.5f)};
        memset(r->ctx_focus_a,0,sizeof r->ctx_focus_a);r->control_open=r->menu_open=r->clock_focus=r->pointer_inertia=0;
        r->hero_pending=-1;r->preview_row=-3;
        (void)rh_runtime_request(r,RH_ACTION_TITLE_REFRESH,-1,col);return 1;
    }
    if(row<0||row>=r->active->count||col>=r->active->rows[row].count)return 0;
    const RhServiceRow *s=&r->active->rows[row];
    if(s->kind==RH_ROW_LOADING)return 0;
    r->ctx_row=row;r->ctx_col=col;r->ctx_open=1;r->ctx_focus=0;r->ctx_alpha=0;
    snprintf(r->ctx_key,sizeof r->ctx_key,"%s",s->key);
    snprintf(r->ctx_id,sizeof r->ctx_id,"%s",s->cards[col].id);
    snprintf(r->ctx_type,sizeof r->ctx_type,"%s",s->cards[col].type);
    const RhGeometry *g=&r->session.config.geometry;
    r->ctx_anchor=(RhCardRect){g->content_x,g->height*.3f,0,0};context_anchor(r);
    r->ctx_base_style=rh_style_visible(s->preference)?s->preference:0;r->ctx_style=r->ctx_base_style;
    memcpy(r->ctx_sizes,s->style_sizes,sizeof r->ctx_sizes);
    memset(r->ctx_focus_a,0,sizeof r->ctx_focus_a);
    r->control_open=r->menu_open=r->clock_focus=r->pointer_inertia=0;r->preview_row=-3;
    if(s->kind==RH_ROW_CATALOG)(void)rh_runtime_request(r,RH_ACTION_TITLE_REFRESH,row,col);
    return 1;
}
static void context_rebind(RhRuntime *r){
    if(!r->ctx_open)return;
    if(r->ctx_row==-1){
        for(int i=0;i<r->active->hero_count;i++)if(!strcmp(r->ctx_id,r->active->heroes[i].id)&&!strcmp(r->ctx_type,r->active->heroes[i].type)){r->ctx_col=i;return;}
        context_close(r);return;
    }
    int row=-1,col=-1;
    for(int i=0;i<r->active->count;i++)if(!strcmp(r->ctx_key,r->active->rows[i].key)){row=i;break;}
    if(row>=0)for(int i=0;i<r->active->rows[row].count;i++){
        const RhServiceCard *c=&r->active->rows[row].cards[i];
        if(!strcmp(r->ctx_id,c->id)&&!strcmp(r->ctx_type,c->type)){col=i;break;}
    }
    if(row<0||col<0){r->ctx_open=0;r->clock_ctx=0;r->ctx_alpha=0;context_size_stop(r);return;}
    if(r->clock_ctx&&(r->active->resume_row!=row||r->active->resume_col!=col)){r->ctx_open=0;r->clock_ctx=0;r->ctx_alpha=0;context_size_stop(r);return;}
    r->ctx_row=row;r->ctx_col=col;
    if(r->ctx_open>=CTX_STYLES)context_preview(r,r->ctx_style,r->ctx_sizes[r->ctx_style]);
}
static int context_options(RhRuntime *r,int ops[8]){
    if(!context_valid(r))return 0;
    if(r->clock_ctx){ops[0]=CTX_RESUME;ops[1]=CTX_DETAILS;ops[2]=CTX_DISMISS;return 3;}
    if(r->ctx_row==-1){ops[0]=CTX_DETAILS;ops[1]=CTX_TITLE_OPTIONS;ops[2]=CTX_TITLE_HISTORY;return 3;}
    const RhServiceRow *s=&r->active->rows[r->ctx_row];int n=0;
    if(s->kind==RH_ROW_CONTINUE||s->kind==RH_ROW_UPCOMING){
        ops[n++]=CTX_RESUME;ops[n++]=CTX_RESTART;ops[n++]=CTX_DETAILS;
        if(r->cw_manual)ops[n++]=CTX_STREAM;
        ops[n++]=CTX_WATCHED;
    }else{
        if(s->kind==RH_ROW_CATALOG){ops[n++]=CTX_TITLE_OPTIONS;ops[n++]=CTX_TITLE_HISTORY;}
        else ops[n++]=CTX_DETAILS;
        ops[n++]=CTX_ROW_STYLE;
    }
    return n;
}
static int context_activate(RhRuntime *r,int held){
    if(!context_valid(r)){context_close(r);return 0;}
    if(r->ctx_open==CTX_STYLES){
        if(held&&rh_style_resizable(r->ctx_style)){
            r->ctx_size_before=r->ctx_sizes[r->ctx_style];
            r->ctx_dp=rh_dp_clamp(r->ctx_style,rh_milli_to_dp(r->ctx_size_before));
            r->ctx_reset=0;context_size_stop(r);r->ctx_open=CTX_SIZE;return 1;
        }
        return held?0:context_save(r,0);
    }
    if(r->ctx_open==CTX_SIZE){
        if(held)return 0;
        if(r->ctx_reset){context_resize(r,RH_SIZE_DEFAULT);r->ctx_reset=0;return 1;}
        return context_save(r,1);
    }
    if(held)return 0;
    int ops[8],n=context_options(r,ops);
    if(r->ctx_focus<0||r->ctx_focus>=n)return 0;
    int op=ops[r->ctx_focus],row=r->ctx_row,col=r->ctx_col;
    if(op==CTX_DISMISS){context_close(r);if(r->cb.action){RhServiceAction a={r->active->epoch,r->active->revision,RH_ACTION_HOST,-1,118};r->cb.action(r->cb.user,&a);}return 1;}
    if(row==-1){
        int flags=context_card(r)->title_flags;
        if(op==CTX_TITLE_OPTIONS&&(flags&RH_TITLE_LIBRARY_PENDING))return 0;
        if(op==CTX_TITLE_HISTORY&&(flags&RH_TITLE_WATCHED_PENDING))return 0;
        if(op!=CTX_TITLE_OPTIONS&&op!=CTX_TITLE_HISTORY)context_close(r);
        return rh_runtime_request(r,op==CTX_TITLE_OPTIONS?RH_ACTION_TITLE_LIBRARY:op==CTX_TITLE_HISTORY?RH_ACTION_TITLE_WATCHED:RH_ACTION_HERO,-1,col);
    }
    const RhServiceRow *s=&r->active->rows[row];
    if(op==CTX_ROW_STYLE){
        r->ctx_open=CTX_STYLES;memset(r->ctx_focus_a,0,sizeof r->ctx_focus_a);
        context_choose_style(r,r->ctx_base_style);return 1;
    }
    if(op==CTX_INSTANT){
        RhServiceAction a={r->active->epoch,r->active->revision,RH_ACTION_HOST,-1,r->session.config.instant?107:108};
        if(r->cb.action)r->cb.action(r->cb.user,&a);
        return 1;
    }
    int flags=s->cards[col].title_flags;
    if(op==CTX_TITLE_OPTIONS&&(flags&RH_TITLE_LIBRARY_PENDING))return 0;
    if(op==CTX_TITLE_HISTORY&&(flags&RH_TITLE_WATCHED_PENDING))return 0;
    if(op==CTX_TITLE_OPTIONS)return rh_runtime_request(r,RH_ACTION_TITLE_LIBRARY,row,col);
    if(op==CTX_TITLE_HISTORY)return rh_runtime_request(r,RH_ACTION_TITLE_WATCHED,row,col);
    context_close(r);
    if(s->kind==RH_ROW_CONTINUE||s->kind==RH_ROW_UPCOMING){
        int sub=op==CTX_RESUME?0:op==CTX_RESTART?1:op==CTX_DETAILS?2:op==CTX_STREAM?3:4;
        return rh_runtime_request(r,RH_ACTION_CW_OPTION,row,col*8+sub);
    }
    int kind=op==CTX_ROW_STYLE?RH_ACTION_STYLE:op==CTX_TITLE_OPTIONS?RH_ACTION_LONG:s->kind==RH_ROW_FOLDER?RH_ACTION_FOLDER:RH_ACTION_OPEN;
    return rh_runtime_request(r,kind,row,col);
}
static RhHomeAction context_key(RhRuntime *r,RhHomeKey key,int down,int repeat){
    if(!down){
        if(r->ctx_open==CTX_SIZE&&((key==RH_NAV_LEFT&&r->ctx_dir==-1)||(key==RH_NAV_RIGHT&&r->ctx_dir==1)))context_size_stop(r);
        return RH_HOME_NONE;
    }
    if(key==RH_NAV_BACK){context_back(r);return RH_HOME_MOVED;}
    if(r->clock_ctx&&(key==RH_NAV_LEFT||key==RH_NAV_RIGHT)){int i=r->ctx_focus+(key==RH_NAV_LEFT?-1:1);if(i>=0&&i<3)r->ctx_focus=i;return RH_HOME_MOVED;}
    if(r->ctx_open==CTX_SIZE){
        if(key==RH_NAV_UP||key==RH_NAV_DOWN){if(!repeat){context_size_stop(r);r->ctx_reset=!r->ctx_reset;}}
        else if(key==RH_NAV_LEFT||key==RH_NAV_RIGHT){
            int dir=key==RH_NAV_LEFT?-1:1;
            if(r->ctx_dir!=dir){context_size_stop(r);r->ctx_dir=dir;r->ctx_size_since=r->ctx_size_last=r->now;context_resize(r,r->ctx_dp+dir);}
        }
        return RH_HOME_MOVED;
    }
    if(key==RH_NAV_UP||key==RH_NAV_DOWN){
        int ops[8],n=r->ctx_open==CTX_STYLES?18:context_options(r,ops),next=r->ctx_focus+(key==RH_NAV_UP?-1:1);
        if(next>=0&&next<n){
            r->ctx_focus=next;if(r->ctx_open==CTX_STYLES)context_choose_style(r,rh_styles[next]);
        }
        return RH_HOME_MOVED;
    }
    return RH_HOME_NONE;
}
static int context_touch(RhRuntime *r,int index,int held){
    if(index==-1){if(!held)context_back(r);return 1;}
    if(index<0)return 0;
    if(r->ctx_open==CTX_STYLES){context_choose_style(r,index);return context_activate(r,held);}
    if(r->ctx_open==CTX_SIZE){
        if(held)return 0;
        if(index==0){context_resize(r,RH_SIZE_DEFAULT);r->ctx_reset=0;}
        else if(index==1)context_resize(r,r->ctx_dp-1);
        else if(index==2)context_resize(r,r->ctx_dp+1);
        else if(index==3)context_resize_x(r,r->pointer_last_x);
        else if(index==4)return context_save(r,1);
        return 1;
    }
    if(held)return 0;
    r->ctx_focus=index;return context_activate(r,0);
}
static void context_icon(RhRuntime *r,int icon,RhCardRect q,float ink,float a){
    RhArtTexture t=rh_art_request(r->art,rh_ctx_icons[icon],0,5);if(!t.tex)return;
    RhGlDraw d=draw(q,GFX_MARCA,a,0);d.texture=t.tex;d.color[0]=d.color[1]=d.color[2]=ink;(void)rh_gl_draw(&r->gl,&d);
}
static void context_ink(RhRuntime *r,const char *value,TxtEstilo style,float x,float cy,float width,unsigned rgb,float a){
    if(width<=0||!value||!*value)return;
    RhTextLine l=rh_text_line(r->text,style,value,1,rgb);if(!l.tex)return;
    rh_gl_push_clip(&r->gl,x,cy-l.h*.5f,width,l.h);
    (void)rh_text_draw(r->text,l,x,cy-l.h*.5f,a);rh_gl_pop_clip(&r->gl);
}
static void context_glass(RhRuntime *r,RhCardRect q,float radius,float a){
    if(!rh_gl_glass(&r->gl,q.x,q.y,q.w,q.h,radius,.62f,a,0,1))solid(r,q,radius,.075f,.98f*a);
}
static void context_glyph(RhRuntime *r,RhCardRect q,int t,float ink,float a){
    float w=20,h=14,rad=4;
    switch(t){
    case FIL_TIPO_CARTAZ:case FIL_TIPO_TOP10:case FIL_TIPO_RANKING:case FIL_TIPO_LINHA_TEMPO:case FIL_TIPO_FICHA:case FIL_TIPO_PALCO:
    case FIL_TIPO_POSTER_GRANDE:case FIL_TIPO_POSTER_GRANDE_P:case FIL_TIPO_POSTER_GRANDE_G:w=14;h=20;break;
    case FIL_TIPO_DESTAQUE_QUADRADO:case FIL_TIPO_AUTO:w=20;h=16;break;
    case FIL_TIPO_REDONDA:w=h=18;rad=9;break;
    default:break;
    }
    solid(r,(RhCardRect){q.x+(q.w-w)*.5f,q.y+(q.h-h)*.5f,w,h},rad,ink,.9f*a);
}
static void context_styles_draw(RhRuntime *r,float a){
    const RhGeometry *g=&r->session.config.geometry;
    float hint=rh_style_resizable(r->ctx_style)?44:0;
    float available=g->height-2*RH_CTX_EDGE-2*RH_EST_PAD-hint;
    float lin=fminf(RH_EST_LINE,(available+RH_EST_GAP)/18-RH_EST_GAP);
    if(lin<12)return;
    float h=2*RH_EST_PAD+18*(lin+RH_EST_GAP)-RH_EST_GAP+hint;
    RhCardRect q=rh_ctx_rect(r->ctx_anchor,g->width,g->height,RH_EST_W,h,RH_EST_SIDE);
    q.y+=(1-a)*12;context_glass(r,q,30,a);context_hit(r,q,-2);
    for(int i=0;i<18;i++){
        int id=rh_styles[i];RhCardRect p={q.x+RH_EST_PAD,q.y+RH_EST_PAD+i*(lin+RH_EST_GAP),q.w-2*RH_EST_PAD,lin};
        float f=r->ctx_focus_a[i]=r->session.config.reduced?(i==r->ctx_focus):anim_mola(r->ctx_focus_a[i],i==r->ctx_focus,r->frame_dt,NV_MOLA_FOCO);
        float ink=.95f+(.1f-.95f)*f,lum=(.72f+.28f*f)*a;unsigned k=(unsigned)(ink*255+.5f);
        if(f>.01f)solid(r,p,p.h*.5f,.96f,f*a);
        context_glyph(r,(RhCardRect){p.x+16,p.y+(p.h-22)*.5f,22,22},id,ink,lum);
        context_ink(r,reborn_style_english(id),TXT_PG_ROTULO,p.x+50,p.y+p.h*.5f,p.w-64,k*0x010101u,lum);
        context_hit(r,p,id);
    }
    if(hint>0)centered(r,"Hold for options",TXT_MINI,q.x,q.y+q.h-hint+10,q.w,a);
}
static void context_size_draw(RhRuntime *r,float a){
    const RhGeometry *g=&r->session.config.geometry;
    float w=fminf(g->width-48,1000),h=322;
    if(w<220)return;
    RhCardRect q={(g->width-w)*.5f,g->height-h-32,w,h};context_glass(r,q,30,a);context_hit(r,q,-2);
    char value[32],maximum[16];snprintf(value,sizeof value,"%d dp",r->ctx_dp);snprintf(maximum,sizeof maximum,"%d",rh_style_max_dp(r->ctx_style));
    RhTextLine number=rh_text_line(r->text,TXT_V2_NUM150,value,1,0xf6f6f6);
    if(number.tex){
        float scale=fminf(1,(q.w-140)/number.w);
        if(scale<1)number=rh_text_line(r->text,TXT_V2_NUM150,value,scale,0xf6f6f6);
        if(number.tex)(void)rh_text_draw(r->text,number,q.x+40,q.y+24,a);
    }
    float y=q.y+224,x=q.x+88,track=q.w-176,range=(float)(rh_style_max_dp(r->ctx_style)-RH_SIZE_MIN);
    float p=(r->ctx_dp-RH_SIZE_MIN)/range,df=(RH_SIZE_DEFAULT-RH_SIZE_MIN)/range;
    r->ctx_track=(RhCardRect){x,y-22,track,52};
    solid(r,(RhCardRect){x,y,track,8},4,.30f,a);
    if(p>0){RhGlDraw d=draw((RhCardRect){x,y,track*p,8},GFX_COR,a,4);d.color[0]=.91f;d.color[1]=.73f;d.color[2]=.42f;(void)rh_gl_draw(&r->gl,&d);}
    solid(r,(RhCardRect){x+track*df-1,y-2,2,12},1,.90f,.8f*a);
    context_icon(r,7,(RhCardRect){q.x+36,y-12,32,32},.88f,a);context_icon(r,8,(RhCardRect){q.x+w-68,y-12,32,32},.88f,a);
    context_ink(r,"72",TXT_MINI,x,y+32,64,0x8e8e8e,a);
    RhTextLine high=rh_text_line(r->text,TXT_MINI,maximum,1,0x8e8e8e);if(high.tex)(void)rh_text_draw(r->text,high,x+track-high.w,y+23,a);
    RhTextLine def=rh_text_line(r->text,TXT_MINI,"default 126 dp",1,0x8e8e8e);if(def.tex)(void)rh_text_draw(r->text,def,x+track*df-def.w*.5f,y+23,a);
    RhCardRect reset={q.x+w-80,q.y+36,48,48};if(r->ctx_reset)solid(r,reset,24,1,a);
    context_icon(r,9,(RhCardRect){reset.x+8,reset.y+8,32,32},r->ctx_reset?.1f:1,a);
    centered(r,"OK to save  ·  Back to cancel",TXT_MINI,q.x,q.y+h-32,q.w,.8f*a);
    context_hit(r,(RhCardRect){q.x+20,q.y+20,q.w-110,170},4);
    context_hit(r,reset,0);context_hit(r,(RhCardRect){q.x+16,y-28,64,64},1);context_hit(r,(RhCardRect){q.x+w-80,y-28,64,64},2);
    context_hit(r,r->ctx_track,3);context_hit(r,(RhCardRect){q.x,q.y+h-40,q.w,40},4);
}
static const char *context_name(RhRuntime *r,const RhServiceCard *c,int op){
    static const char *names[]={"Go to details","Add to library","Row style","Resume","Start from beginning","Choose stream","Mark as watched","Instant focus: Off","Mark as watched","Dismiss"};
    int flags=c->title_flags;
    if(op==CTX_TITLE_OPTIONS){
        /* Pending locks input, not presentation. Optimistic host status is visible immediately. */
        if(flags&RH_TITLE_REMOTE_LISTS)return flags&RH_TITLE_SAVED?"Remove from library":"Add to library";
        if(flags&RH_TITLE_SAVED_KNOWN)return flags&RH_TITLE_SAVED?"Remove from library":"Add to library";
    }
    if(op==CTX_TITLE_HISTORY){
        /* Keep the inverse action visible during the write. */
        if(flags&RH_TITLE_WATCHED)return "Mark as unwatched";
    }
    if(op==CTX_INSTANT&&r->session.config.instant)return "Instant focus: On";
    return names[op];
}
static void context_draw(RhRuntime *r){
    if(!r->ctx_open||!context_valid(r)||r->clock_ctx)return;
    const RhGeometry *g=&r->session.config.geometry;
    const RhServiceCard *c=context_card(r);
    int reduced=r->session.config.reduced;float dt=r->frame_dt;
    r->ctx_alpha=reduced?1:anim_mola(r->ctx_alpha,1,dt,NV_MOLA_TELA);float a=r->ctx_alpha;
    context_anchor(r);
    if(r->ctx_open>=CTX_STYLES){
        context_hit(r,(RhCardRect){0,0,g->width,g->height},-1);
        if(r->ctx_open==CTX_STYLES)context_styles_draw(r,a);else context_size_draw(r,a);
        return;
    }
    int ops[8],n=context_options(r,ops);
    static const int icons[]={0,3,1,4,6,5,2,9,2,7};
    /* The context overlay owns both the lifted card and menu; neither is clipped by a shelf. */
    float edge=fminf(28.f,g->width*.035f),gap=24.f;
    float w=fminf(RH_CTX_W,g->width*.49f),header=0;
    float h=fminf(g->height-2*edge,2*RH_CTX_PAD+n*(RH_CTX_LINE+RH_CTX_GAP));
    RhCardRect anchor=r->ctx_anchor;
    int landscape=anchor.w>anchor.h&&anchor.h>1;
    float aspect=landscape?16.f/9.f:2.f/3.f;
    float maxpw=fmaxf(30,g->width-2*edge-gap-w);
    float ph=fminf(g->height-2*edge,fminf(maxpw/aspect,fmaxf(g->height*.52f,anchor.h*1.42f)));
    float pw=ph*aspect;
    float groupw=pw+w+gap;
    int menu_right=anchor.x+anchor.w*.5f<=g->width*.5f;
    float wanted=menu_right?anchor.x:anchor.x-w-gap;
    float gx=fmaxf(edge,fminf(g->width-edge-groupw,wanted));
    float px=menu_right?gx:gx+w+gap,mx=menu_right?gx+pw+gap:gx;
    float center=fmaxf(edge+fmaxf(ph,h)*.5f,fminf(g->height-edge-fmaxf(ph,h)*.5f,anchor.y+anchor.h*.5f));
    RhCardRect q={mx,center-h*.5f,w,h};
    RhCardRect art={anim_mistura(anchor.x,px,a),anim_mistura(anchor.y,center-ph*.5f,a),
        anim_mistura(fmaxf(1,anchor.w),pw,a),anim_mistura(fmaxf(1,anchor.h),ph,a)};
    float line=fminf(RH_CTX_LINE,(q.h-2*RH_CTX_PAD)/fmaxf(1,n)-RH_CTX_GAP);
    if(line<16)return;
    if(!rh_gl_glass(&r->gl,0,0,g->width,g->height,0,.30f,a,0,1))
        solid(r,(RhCardRect){0,0,g->width,g->height},0,0,.55f*a);
    solid(r,(RhCardRect){0,0,g->width,g->height},0,0,.10f*a);
    context_hit(r,(RhCardRect){0,0,g->width,g->height},-1);
    artwork(r,landscape?first(c->backdrop,c->poster):first(c->poster,c->backdrop),art,0,4,a,1,18);
    card_depth(r,art,18,a,r->ctx_row>=0&&(r->active->rows[r->ctx_row].kind==RH_ROW_CONTINUE||r->active->rows[r->ctx_row].kind==RH_ROW_UPCOMING)?2:1);
    context_hit(r,art,-2);
    context_glass(r,q,RH_CTX_RADIUS,a);context_hit(r,q,-2);
    for(int i=0;i<n;i++){
        RhCardRect p={q.x+RH_CTX_PAD,q.y+RH_CTX_PAD+header+RH_CTX_GAP+i*(line+RH_CTX_GAP),q.w-2*RH_CTX_PAD,line};
        float f=r->ctx_focus_a[i]=reduced?(i==r->ctx_focus):anim_mola(r->ctx_focus_a[i],i==r->ctx_focus,dt,NV_MOLA_FOCO);
        if(f>.01f)solid(r,p,p.h*.5f,1,.14f*f*a);
        float lum=(.72f+.28f*f)*a;
        context_icon(r,ops[i]==CTX_TITLE_OPTIONS?((c->title_flags&RH_TITLE_SAVED)?7:8):((ops[i]==CTX_TITLE_HISTORY&&(c->title_flags&RH_TITLE_WATCHED))?10:icons[ops[i]]),(RhCardRect){p.x+20,p.y+(p.h-24)*.5f,24,24},.95f,lum);
        const char *name=context_name(r,c,ops[i]);
        context_ink(r,name,TXT_PG_ROTULO,p.x+62,p.y+p.h*.5f,p.w-82,0xf3f2ef,lum);context_hit(r,p,i);
    }
}
float rh_runtime_hold_progress(RhRuntime *r,uint32_t now){
    if(!r)return 0;
    if(r->host_hold){float dead=r->host_hold==2?300.f:200.f,end=r->host_hold==2?600.f:NV_HOLD_MS;return anim_clamp(((float)(now-r->host_hold_since)-dead)/(end-dead),0,1);}
    if(r->ok_down)return anim_clamp(((float)(now-r->ok_since)-200)/(NV_HOLD_MS-200),0,1);
    if(r->pointer_down&&r->pointer_target&&!r->pointer_moved&&!r->pointer_long&&!r->pointer_stopped)
        return anim_clamp(((float)(now-r->pointer_since)-200)/(NV_HOLD_MS-200),0,1);
    if(r->hold_fade>0)return r->hold_fade*(1-anim_suave((float)(now-r->hold_fade_since)/90.f));
    return 0;
}
void rh_runtime_host_hold(RhRuntime *r,int down,uint32_t now){rh_runtime_host_hold_kind(r,down,now,1);}
void rh_runtime_host_hold_kind(RhRuntime *r,int down,uint32_t now,int channel){
    if(!r)return;
    if(down){r->host_hold=channel?2:1;r->host_hold_since=now;r->hold_fade=0;}
    else if(r->host_hold){r->hold_fade=rh_runtime_hold_progress(r,now);r->hold_fade_since=now;r->host_hold=0;}
}
/* Legacy movimento.h MOV_PILULA: second order spring, four substeps. */
static float clock_spring(float *v,float x,float goal,float dt,int reduced){
    if(reduced){*v=0;return goal;}
    dt=fminf(.05f,fmaxf(0,dt));
    for(int k=0;k<4;k++){
        float h=dt*.25f,ac=100*(goal-x)-14.4f*(*v);
        *v+=ac*h;x+=*v*h;
    }
    if(fabsf(goal-x)<.0015f&&fabsf(*v)<.02f){*v=0;return goal;}
    return x;
}
/* central.c: CC_W=492, pad 20, 3 columns, gap 10, tile 104,
 * round 22. Host preferences remain authoritative. Only working shortcuts
 * are offered; unsupported Dolby/quality controls are never fabricated. */
static const char *const control_labels[7]={"Choose streams","Trailers","Instant focus","Hero","Poster labels","Settings","Edit shortcuts"};
#define CONTROL_DEFAULT (1u|(2u<<3)|(3u<<6)|(4u<<9)|(5u<<12)|(6u<<15))
static int control_items(const RhRuntime *r,int out[7]){
    int n=0,seen=0;
    if(r->control_edit){for(int i=0;i<6;i++)out[n++]=i;}
    else for(int i=0;i<6;i++){
        int id=(int)((r->control_order>>(3*i))&7u)-1;
        if(id<0||id>=6||(seen&(1<<id)))continue;
        seen|=1<<id;out[n++]=id;
    }
    out[n++]=6;return n;
}
static int control_contains(const RhRuntime *r,int id){
    for(int i=0;i<6;i++)if(((r->control_order>>(3*i))&7u)==(unsigned)(id+1))return 1;
    return 0;
}
static void control_hit(RhRuntime *r,RhCardRect q,int col){
    if(r->hit_count<512){int k=r->hit_count++;r->hits[k].rect=q;r->hits[k].row=-6;r->hits[k].col=col;}
}
static int control_select(RhRuntime *r,int col){
    int ids[7],n=control_items(r,ids);
    if(!r->active||!r->cb.action||col<0||col>=n)return 0;
    int id=ids[col];
    if(id==6){r->control_edit=!r->control_edit;r->control_focus=0;return 1;}
    RhServiceAction cmd={r->active->epoch,r->active->revision,RH_ACTION_HOST,-1,r->control_edit?200+id:109+id};
    if(!r->control_edit&&id==5){r->control_open=0;r->clock_focus=0;}
    r->cb.action(r->cb.user,&cmd);return 1;
}
void rh_runtime_clock_state(RhRuntime *r,int flags,int state){
    if(!r)return;
    r->control_flags=flags&31;
    r->control_order=(flags&(1<<30))?((unsigned)flags>>5)&0x3ffffu:CONTROL_DEFAULT;
    int ids[7],n=control_items(r,ids);if(r->control_focus>=n)r->control_focus=n-1;
    if(state<0||state>2||state==r->clock_state)return;
    if(state==2){snprintf(r->clock_notice,sizeof r->clock_notice,"Catalog loading failed");r->clock_notice_since=r->now;}
    else if(state==0&&r->clock_state==1){snprintf(r->clock_notice,sizeof r->clock_notice,"Catalogs ready");r->clock_notice_since=r->now;}
    else if(state==1)r->clock_notice[0]=0;
    r->clock_state=state;
}
static const RhServiceCard *clock_resume(RhRuntime *r){
    if(!r->active||r->active->resume_row<0)return NULL;
    return &r->active->rows[r->active->resume_row].cards[r->active->resume_col];
}
int rh_runtime_clock_command(RhRuntime *r,int held){
    if(!r||!r->active||r->ctx_open||r->aux_mode)return 0;
    r->menu_open=0;r->clock_focus=1;r->pointer_inertia=0;
    if(held){r->control_open=!r->control_open;r->control_focus=r->control_edit=0;r->hold_fade=1;r->hold_fade_since=r->now;return 1;}
    if(r->control_open){r->control_open=0;return 1;}
    if(clock_resume(r)&&r->clock_state!=1&&!(r->clock_notice[0]&&(uint32_t)(r->now-r->clock_notice_since)<3000u)&&context_open(r,r->active->resume_row,r->active->resume_col)){
        const RhGeometry *g=&r->session.config.geometry;
        r->clock_ctx=1;r->ctx_anchor=(RhCardRect){g->width-NV_ILHA_MARGEM_D-r->clock_w,NV_ILHA_Y,r->clock_w,r->clock_h};return 1;
    }
    if(!r->cb.action)return 0;
    RhServiceAction cmd={r->active->epoch,r->active->revision,RH_ACTION_HOST,-1,RH_HOME_CLOCK};
    r->cb.action(r->cb.user,&cmd);r->clock_focus=0;return 1;
}
static void clock_draw(RhRuntime *r){
    const RhGeometry *g=&r->session.config.geometry;char value[32];time_text(value,sizeof value);
    float progress=rh_runtime_hold_progress(r,r->now);
    /* Legacy menu_relogio_cabe: sidebar already displays the time. */
    int notice=r->clock_notice[0]&&(uint32_t)(r->now-r->clock_notice_since)<3000u;
    int holding=progress>.001f&&!r->ctx_open&&!r->control_open&&!r->menu_open&&!r->aux_mode;
    int activity=r->clock_state==1||holding;
    int panel=r->control_open;
    int visible=panel||!r->menu_open||progress>0,reduced=r->session.config.reduced;
    r->control_alpha=reduced?(float)panel:anim_mola(r->control_alpha,(float)panel,r->frame_dt,10);
    const RhServiceCard *resume=(!notice&&!activity&&!panel)?clock_resume(r):NULL;
    int modal=r->clock_ctx&&r->ctx_open&&context_valid(r);
    if(modal)resume=context_card(r);
    r->clock_modal_alpha=reduced?(float)modal:anim_mola(r->clock_modal_alpha,(float)modal,r->frame_dt,10);
    const char *caption=holding?(progress>=1.f?"Release to open options":"Hold for options"):notice?r->clock_notice:activity?"Loading catalogs...":resume?"Resume":value;
    RhTextLine line=rh_text_line(r->text,TXT_PG_RELOGIO,caption,1,0xffffff);
    if(!line.tex)return;
    RhTextLine tm=rh_text_line(r->text,TXT_PG_RELOGIO,value,1,0xf4f5f8);
    RhTextLine title={0},detail={0};char remaining[64];
    float maxw=fmaxf(100,g->width-2*NV_ILHA_MARGEM_D);
    float goal=panel?fminf(492,maxw):fminf(maxw,line.w+(holding?68:44)),drop=NV_ILHA_H*.6f;
    if(resume){
        snprintf(remaining,sizeof remaining,"%d min left",resume->remaining_min);
        title=rh_text_line(r->text,TXT_BODY,resume->title,1,0xf0f2f6);
        detail=rh_text_line(r->text,TXT_CAPTION2,remaining,1,0xb0b4be);
        goal=fminf(maxw,44+tm.w+28+1.5f+30+12+fminf(300,title.w)+10+detail.w);
    }
    if(modal)goal=fminf(1120,maxw);
    int ids[7],n=control_items(r,ids),rows=(n+2)/3;
    float panel_h=NV_ILHA_H+20+rows*104+(rows-1)*10+20+30;
    float goal_h=modal?fminf(414,g->height-2*NV_ILHA_Y):panel?fminf(panel_h,g->height-2*NV_ILHA_Y):(resume||activity||notice?NV_ILHA_H_ABERTA:NV_ILHA_H);
    if(r->clock_w<=0)r->clock_w=r->clock_h=drop;
    r->clock_w=clock_spring(&r->clock_vw,r->clock_w,visible?goal:drop,r->frame_dt,reduced);
    r->clock_h=clock_spring(&r->clock_vh,r->clock_h,visible?goal_h:drop,r->frame_dt,reduced);
    r->clock_alpha=reduced?(float)visible:anim_mola(r->clock_alpha,(float)visible,r->frame_dt,visible?9:12);
    float alpha=anim_clamp(r->clock_alpha,0,1),w=fmaxf(1,r->clock_w),h=fmaxf(1,r->clock_h);
    if(alpha<.005f)return;
    RhCardRect q={g->width-NV_ILHA_MARGEM_D-w,NV_ILHA_Y,w,h};
    float morph=fmaxf(r->control_alpha,r->clock_modal_alpha);
    float radius=fminf(h*.5f,anim_mistura(h*.5f,30,morph));
    if(panel)control_hit(r,(RhCardRect){0,0,g->width,g->height},-1);
    if(modal)context_hit(r,(RhCardRect){0,0,g->width,g->height},-1);
    if(morph>.001f)solid(r,(RhCardRect){0,0,g->width,g->height},0,0,.40f*morph*alpha);
    /* ilha.c: repouso uses gfx_chrome / bar material. Expanded modal uses
     * the same surface with panel density .88, not a second overlay. */
    if(!rh_gl_glass(&r->gl,q.x,q.y,q.w,q.h,radius,morph>.01f?.88f:.80f,alpha,morph<.01f,1))
        solid(r,q,radius,.10f,.88f*alpha);
    if(modal){
        float ca=alpha*anim_clamp((r->clock_modal_alpha-.55f)/.40f,0,1);
        rh_gl_push_clip(&r->gl,q.x+6,q.y,q.w-12,q.h);
        float pad=32,aw=fminf(480,(q.w-3*pad)*.48f),ah=aw*9/16;
        if(aw>60&&ca>.001f&&resume){
            if(ca>.5f)context_hit(r,q,-2);
            RhCardRect art={q.x+pad,q.y+pad,aw,ah};
            artwork(r,first(resume->backdrop,resume->poster),art,0,4,ca,1,18);
            if(resume->remaining_min>0){
                char badge[64];snprintf(badge,sizeof badge,"%dm left",resume->remaining_min);
                RhTextLine t=rh_text_line(r->text,TXT_CW_BADGE,badge,1,0xffffff);
                if(t.tex){RhCardRect b={art.x+art.w-t.w-28,art.y+12,t.w+16,t.h+10};
                    solid(r,b,6,.035f,.85f*ca);(void)rh_text_draw(r->text,t,b.x+8,b.y+5,ca);}
            }
            if(resume->progress>0)solid(r,(RhCardRect){art.x+14,art.y+art.h-12,(art.w-28)*resume->progress/100.f,4},2,1,ca);
            float x=art.x+aw+pad,tw=q.x+q.w-pad-x,y=q.y+pad;
            logo_or_title(r,resume,x,y+80,fminf(380,tw),80,ca,4);
            char meta[128];if(resume->episode>0)snprintf(meta,sizeof meta,"S%d E%d · %s",resume->season,resume->episode,resume->meta);else snprintf(meta,sizeof meta,"Resume · %d min left",resume->remaining_min);
            label(r,meta,TXT_ILHA_META,x,y+94,tw,.78f*ca);
            bounded_synopsis(r,resume->synopsis,TXT_ILHA_TEXTO,x,y+134,tw,fmaxf(0,q.h-220),3,.85f*ca);
            float by=q.y+q.h-pad-56;
            const char *names[3]={"Resume","Go to details","Dismiss"};
            float widths[3]={0},sum=24;
            for(int i=0;i<3;i++){RhTextLine t=rh_text_line(r->text,TXT_G21B,names[i],1,0xffffff);widths[i]=t.w+52;sum+=widths[i];}
            float factor=fminf(1,(q.w-2*pad)/sum),bx=q.x+pad;
            for(int i=0;i<3;i++){
                RhCardRect b={bx,by,widths[i]*factor,56};bx+=b.w+12*factor;
                float f=r->ctx_focus==i?1:0;
                solid(r,b,28,1,(.10f+.24f*f)*ca);
                centered(r,names[i],TXT_G21B,b.x,b.y+14,b.w,ca);
                if(ca>.5f)context_hit(r,b,i);
            }
            /* Button hits follow the backdrop hit. */
        }
        rh_gl_pop_clip(&r->gl);return;
    }
    if(r->clock_focus&&!panel&&!modal){
        RhGlDraw ring=draw(q,GFX_ANEL,alpha,h*.5f);ring.par[0]=2/h;(void)rh_gl_draw(&r->gl,&ring);
    }
    float content=alpha*anim_clamp((w-line.w)/48,0,1);
    if(!panel&&r->control_alpha<.1f){
        if(resume&&w>tm.w+100&&h>=44){
            /* ilha.c larguraCartao / desenharCartao, measured inline. */
            float x=q.x+22,yc=q.y+h*.5f,ca=alpha*anim_clamp((w/goal-.75f)*4,0,1);
            rh_gl_push_clip(&r->gl,q.x+6,q.y,q.w-12,q.h);
            if(tm.tex)(void)rh_text_draw(r->text,tm,x,yc-tm.h*.5f,ca);
            x+=tm.w+14;solid(r,(RhCardRect){x,yc-13,1.5f,26},0,1,.22f*ca);x+=15.5f;
            artwork(r,first(resume->poster,resume->backdrop),(RhCardRect){x,yc-22,30,44},0,4,ca,1,6);
            x+=42;
            float tw=fmaxf(0,q.x+w-22-x),titlew=fminf(300,fmaxf(0,tw-detail.w-10));
            menu_label(r,resume->title,TXT_BODY,x,yc-3,titlew,1,0xf0f2f6,ca);
            if(detail.tex&&titlew+10+detail.w<=tw)(void)rh_text_draw(r->text,detail,x+titlew+10,yc-3-detail.h*.5f,ca);
            solid(r,(RhCardRect){x,q.y+h-12,tw,3},1.5f,1,.14f*ca);
            if(tw*resume->progress/100.f>3)solid(r,(RhCardRect){x,q.y+h-12,tw*resume->progress/100.f,3},1.5f,1,ca);
            rh_gl_pop_clip(&r->gl);
        }else if(content>.01f&&w>=line.w+(holding?24:0)&&h>=line.h){
            float tx=q.x+(w-line.w)*.5f+(holding?12:0),ty=q.y+(h-line.h)*.5f-(holding?4:0);
            if(holding){
                float pulse=progress>=1.f?.5f+.5f*sinf((float)r->now*6.2831853f/1200.f):1.f;
                solid(r,(RhCardRect){tx-22,ty+line.h*.5f-5,10,10},5,1,content*(reduced?1:pulse));
            }
            (void)rh_text_draw(r->text,line,tx,ty,content);
        }
        if(holding&&w>32){
            solid(r,(RhCardRect){q.x+16,q.y+h-9,w-32,3},1.5f,1,.22f*content);
            solid(r,(RhCardRect){q.x+16,q.y+h-9,(w-32)*progress,3},1.5f,1,content);
        }else if(activity&&!notice){
            float f=(sinf((float)r->now*.004f)+1)*.5f;
            solid(r,(RhCardRect){q.x+16,q.y+h-8,(w-32)*(.18f+.42f*f),3},1.5f,.9f,content);
        }
        if(visible&&!r->menu_open&&!r->ctx_open&&alpha>.5f&&r->hit_count<512){int k=r->hit_count++;r->hits[k].rect=q;r->hits[k].row=-3;r->hits[k].col=0;}

    }
    float ca=alpha*r->control_alpha;
    if(ca>.01f&&h>NV_ILHA_H+20&&w>170){
        rh_gl_push_clip(&r->gl,q.x,q.y,q.w,q.h);
        RhTextLine header=rh_text_line(r->text,TXT_ILHA_NOME,r->control_edit?"Edit shortcuts":"Control Center",1,0xffffff);
        if(header.tex)(void)rh_text_draw(r->text,header,q.x+20,q.y+(NV_ILHA_H-header.h)*.5f,ca);
        RhTextLine tm=rh_text_line(r->text,TXT_PG_RELOGIO,value,1,0xffffff);
        if(tm.tex&&header.w+tm.w+50<w)(void)rh_text_draw(r->text,tm,q.x+w-20-tm.w,q.y+(NV_ILHA_H-tm.h)*.5f,ca);
        float bw=(w-40-20)/3;
        for(int i=0;i<n;i++){
            int id=ids[i];
            RhCardRect tile={q.x+20+(i%3)*(bw+10),q.y+NV_ILHA_H+20+(i/3)*114,bw,104};
            int focus=panel&&i==r->control_focus,on=id<5&&(r->control_flags&(1<<id));
            solid(r,tile,22,focus?.98f:.22f,ca*(focus?1:.7f));
            const char *state=id==6?(r->control_edit?"Done":"Open"):r->control_edit?(control_contains(r,id)?"Included":"Add"):id==5?"Open":on?"On":"Off";
            unsigned color=focus?0x202020:0xf5f5f5;
            menu_label(r,id==6&&r->control_edit?"Done":control_labels[id],TXT_ILHA_SUB,tile.x+10,tile.y+36,tile.w-20,1,color,ca);
            menu_label(r,state,TXT_ILHA_APOIO,tile.x+10,tile.y+76,tile.w-20,1,color,ca);
            if(panel&&tile.y+tile.h<=q.y+q.h)control_hit(r,tile,i);
        }
        if(h>=panel_h-10)menu_label(r,"OK to change  ·  Back to close",TXT_ILHA_APOIO,q.x+20,q.y+panel_h-16,w-40,1,0xc8c8c8,ca);
        rh_gl_pop_clip(&r->gl);
    }
}
/* Auxiliary Home destinations share the same native surface and profile
 * ownership. The channel screen shows actual configured catalog entries;
 * there is no XMLTV schedule source in the Android repository yet. */
static void aux_command(RhRuntime *r,int cmd){
    if(r->active&&r->cb.action){RhServiceAction a={r->active->epoch,r->active->revision,RH_ACTION_HOST,-1,cmd};r->cb.action(r->cb.user,&a);}
}
static void aux_close(RhRuntime *r){if(r->aux_mode){r->aux_mode=0;aux_command(r,117);}}
static void aux_hit(RhRuntime *r,RhCardRect q,int col){
    if(r->hit_count<512){int k=r->hit_count++;r->hits[k].rect=q;r->hits[k].row=-7;r->hits[k].col=col;}
}
static int aux_select(RhRuntime *r,int index){
    if(index==-1){aux_close(r);return 1;}
    if(index==-2||r->aux_mode==2||r->active->guide_count==0){aux_command(r,r->aux_mode==1?115:116);return 1;}
    if(index<0||index>=r->active->guide_count)return 0;
    if(rh_runtime_request(r,RH_ACTION_OPEN,-3,index)){r->aux_mode=0;return 1;}
    return 0;
}
static void aux_draw(RhRuntime *r){
    const RhGeometry *g=&r->session.config.geometry;const RhServiceCatalog *c=r->active;
    float x=fmaxf(42,g->content_x),w=g->width-x-48,top=48;
    if(w<160)return;
    label(r,r->aux_mode==1?"‹  TV Guide":"‹  Profile & Stats",TXT_TITULO2,x,top,w,1);
    aux_hit(r,(RhCardRect){x,top,w,72},-1);
    float y=top+96;
    if(r->aux_mode==1){
        const char *status=c->guide_state<=1?"Loading configured channel catalogs...":c->guide_state==3?"Channel catalogs could not be loaded":c->guide_count==0?"No configured channel catalogs returned channels":c->guide_state==4?"Some channel catalogs could not be loaded":"Configured channels";
        label(r,status,TXT_BODY,x,y,w,1);y+=42;
        label(r,"Programme schedule unavailable · Refresh with Left",TXT_CAPTION,x,y,w,.75f);y+=58;
        int n=c->guide_count,vis=(int)fmaxf(1,floorf((g->height-y-60)/84));
        if(n==0){label(r,"OK to retry  ·  Back to Home",TXT_BODY,x,y,w,1);aux_hit(r,(RhCardRect){x,y,w,84},-2);return;}
        if(r->aux_focus>=n)r->aux_focus=n-1;
        if(r->aux_focus<0)r->aux_focus=0;
        if(r->aux_focus<r->aux_first)r->aux_first=r->aux_focus;
        if(r->aux_focus>=r->aux_first+vis)r->aux_first=r->aux_focus-vis+1;
        float listw=g->width>g->height?w*.56f:w;
        int end=r->aux_first+vis;if(end>n)end=n;
        for(int i=r->aux_first;i<end;i++){
            const RhServiceCard *s=&c->guide[i];RhCardRect tile={x,y+(i-r->aux_first)*84,listw,76};
            int focused=i==r->aux_focus;
            solid(r,tile,18,focused?.92f:.12f,1);
            artwork(r,first(s->logo,s->poster),(RhCardRect){tile.x+10,tile.y+8,92,60},0,focused?4:2,1,1,8);
            menu_label(r,s->title,TXT_TV_ROTULO,tile.x+122,tile.y+26,tile.w-136,1,focused?0x101010:0xffffff,1);
            menu_label(r,s->meta,TXT_CAPTION2,tile.x+122,tile.y+53,tile.w-136,1,focused?0x454545:0xb3b3b3,1);
            aux_hit(r,tile,i);
        }
        if(listw<w-180){
            const RhServiceCard *s=&c->guide[r->aux_focus];float px=x+listw+32,pw=w-listw-32,ph=pw*9/16;
            artwork(r,first(s->backdrop,s->poster),(RhCardRect){px,y,pw,ph},0,4,1,1,22);
            label(r,s->title,TXT_TITULO3,px,y+ph+28,pw,1);
            block(r,s->synopsis,TXT_BODY,px,y+ph+86,pw,fmaxf(0,g->height-y-ph-136),.9f);
        }
        return;
    }
    if(c->stats_state!=2){
        label(r,c->stats_state==3?"History unavailable · OK to retry":"Loading watch history...",TXT_BODY,x,y,w,1);
        aux_hit(r,(RhCardRect){x,y,w,84},-2);return;
    }
    /* perfil.c PF_AVATAR 120, PF_NUM_H 120, PF_NUM_GAP 20, PF_CARD_GAP 24,
     * PF_PAD_X 26, PF_CEL 34. Counts represent available history, not
     * fabricated watch time or social comparisons. */
    float avatar=fminf(120,w*.25f);
    menu_avatar(r,(RhCardRect){x,y,avatar,avatar},1,1);
    label(r,r->profile_name[0]?r->profile_name:"Profile",TXT_TITULO2,x+avatar+28,y+8,w-avatar-28,1);
    label(r,c->stats_month,TXT_BODY,x+avatar+28,y+76,w-avatar-28,.8f);
    y+=avatar+36;
    int values[4]={c->stats_movies,c->stats_episodes,c->stats_shows,c->stats_active_days};
    const char *names[4]={"MOVIES","EPISODES","SERIES","ACTIVE DAYS"};
    int cols=w>=760?4:2;float tilew=(w-20*(cols-1))/cols;
    for(int i=0;i<4;i++){
        RhCardRect tile={x+(i%cols)*(tilew+20),y+(i/cols)*140,tilew,120};
        if(!rh_gl_glass(&r->gl,tile.x,tile.y,tile.w,tile.h,26,.72f,1,0,1))solid(r,tile,26,.10f,1);
        char value[24];snprintf(value,sizeof value,"%d",values[i]);
        label(r,value,TXT_LOG_N44,tile.x+26,tile.y+12,tile.w-52,1);
        label(r,names[i],TXT_CAPTION2,tile.x+26,tile.y+80,tile.w-52,.65f);
    }
    y+=((4+cols-1)/cols)*140+4;
    float calw=fminf(400,w),cell=fminf(34,(calw-52-6*8)/7);
    RhCardRect cal={x,y,calw,324};
    if(!rh_gl_glass(&r->gl,cal.x,cal.y,cal.w,cal.h,26,.72f,1,0,1))solid(r,cal,26,.10f,1);
    label(r,"Monthly activity",TXT_ROW_TITULO,x+26,y+22,calw-52,1);
    for(int d=0;d<c->stats_n_days;d++){
        RhCardRect tile={x+26+(d%7)*(cell+8),y+78+(d/7)*(cell+8),cell,cell};
        int n=c->stats_days[d];RhGlDraw box=draw(tile,GFX_COR,1,5);
        box.color[0]=n?((r->profile_color>>16)&255)/255.f:.13f;
        box.color[1]=n?((r->profile_color>>8)&255)/255.f:.13f;box.color[2]=n?(r->profile_color&255)/255.f:.13f;
        box.color[3]=n==0?1:n==1?.45f:n==2?.72f:1;(void)rh_gl_draw(&r->gl,&box);
    }
    if(w>calw+240){float px=x+calw+24,pw=w-calw-24;label(r,"Recently watched",TXT_ROW_TITULO,px,y+22,pw,1);
        for(int i=0;i<c->stats_recent_count;i++)label(r,c->stats_recent[i],TXT_BODY,px,y+76+44*i,pw,.92f);}
}
static void gesture_emit(void *user,RhKey key,int down,int repeat);
static int hit(RhRuntime *r,float x,float y,int *row,int *col){
    for(int i=r->hit_count-1;i>=0;i--){
        RhCardRect q=r->hits[i].rect;
        if(x>=q.x&&x<q.x+q.w&&y>=q.y&&y<q.y+q.h){*row=r->hits[i].row;*col=r->hits[i].col;return 1;}
    }
    const RhGeometry *g=&r->session.config.geometry;
    if(r->active&&r->session.home.hero_focus&&r->active->home.hero_available&&x>=g->content_x&&x<g->width&&y>=0&&y<g->height+rh_dynamic_hero_y(g,r->session.home.scroll_y)){
        *row=RH_SCROLL_HERO;*col=0;return 1;
    }
    return 0;
}
static int pointer_activate(RhRuntime *r,int held){
    int row,col;
    if(!r->active||r->pointer_revision!=r->active->revision||!r->pointer_target||
       !hit(r,r->pointer_last_x,r->pointer_last_y,&row,&col)||row!=r->pointer_row||col!=r->pointer_col)return 0;
    if(r->aux_mode){if(held||row!=-7)return 0;return aux_select(r,col);}
    if(r->control_open){if(row!=-6||col<0){r->control_open=0;return 1;}if(held)return 0;r->control_focus=col;return control_select(r,col);}
    if(row==-5)return context_touch(r,col,held);
    if(r->ctx_open)return 0;
    if(row==-4){if(held||col==-3)return 0;if(col==-1){menu_open(r);return 1;}if(col==-2){menu_dismiss(r);return 1;}if(col==RH_TV_STREAM_FIRST&&r->menu_index<RH_TV_STREAM_FIRST&&streaming_count(r)>0){r->menu_index=RH_TV_STREAM_FIRST;return 1;}return menu_select(r,col);}
    if(row==-3){r->menu_open=0;r->clock_focus=1;return rh_runtime_activate(r,held);}
    if(r->menu_open){menu_dismiss(r);return 1;}
    if(r->sidebar_only)return 0;
    r->clock_focus=0;rh_render_touch_select(&r->session,row,col);
    return rh_runtime_activate(r,held);
}
static void pointer_tick(RhRuntime *r,uint32_t now){
    if(r->pointer_inertia){
        uint32_t ms=now-r->pointer_inertia_ms;if(ms>100)ms=100;
        r->pointer_inertia_ms=now;
        float delta=r->pointer_velocity*ms;
        r->pointer_velocity*=expf(-(float)ms/260.f);
        if((ms&&!rh_render_touch_delta(&r->session,r->pointer_scroll,delta))||fabsf(r->pointer_velocity)<.06f)r->pointer_inertia=0;
    }
    /* Pointer long presses also wait for TOUCH_UP. */
}
static void send_focus(RhRuntime *r){
    if(!r->active)return;
    int row=r->session.home.hero_focus?-1:r->session.home.focus.fileira;
    int col=row<0?r->hero:r->session.home.focus.coluna;
    if(!r->aux_mode&&(row!=r->focus_row||col!=r->focus_col)){
        r->focus_row=row;r->focus_col=col;(void)rh_runtime_request(r,RH_ACTION_FOCUS,row,col);
    }
    /* Preview ownership is separate from the expansion animation. Only
     * an eligible current title may acquire the shared trailer decoder. */
    int pr=-2,pc=-1;
    if(!r->aux_mode&&!r->ctx_open&&!r->clock_focus&&!r->menu_open&&!r->pointer_down&&!r->pointer_inertia){
        if(row<0&&r->active->hero_count>0){pr=-1;pc=col;}
        else if(row>=0&&row<r->active->count&&col>=0&&col<r->active->rows[row].count&&r->active->rows[row].kind==RH_ROW_CATALOG){
            const RhGeometry *g=&r->session.config.geometry;
            if(rh_expansion_allowed(r->session.home.geometry[row].type,g->landscape_posters,r->session.config.mobile&&g->height>g->width,r->session.config.expand)){pr=row;pc=col;}
        }
    }
    if(pr!=r->preview_row||pc!=r->preview_col){
        r->preview_row=pr;r->preview_col=pc;
        RhServiceAction a={r->active->epoch,r->active->revision,RH_ACTION_PREVIEW,pr,pc};
        if(r->cb.action)r->cb.action(r->cb.user,&a);
    }
}
int rh_runtime_frame(RhRuntime *r,int w,int h,uint32_t now,float dt,RhRuntimeFrame *out){
    if(!r||!r->attached||w<=0||h<=0||!out)return 0;
    *out=(RhRuntimeFrame){0};r->now=now;r->frame_dt=fminf(.05f,fmaxf(0,dt));
    pointer_tick(r,now);r->hit_count=0;
    rh_gesture_tick(&r->gesture,r->gesture_enabled,now,gesture_emit,r);
    /* Reaching the threshold is feedback only: the gesture release owns activation. */
    char hero_id[65]={0},hero_type[65]={0},previous_id[65]={0},previous_type[65]={0},pending_id[65]={0},pending_type[65]={0};
    if(r->active&&r->hero_previous>=0&&r->hero_previous<r->active->hero_count){
        snprintf(previous_id,sizeof previous_id,"%s",r->active->heroes[r->hero_previous].id);
        snprintf(previous_type,sizeof previous_type,"%s",r->active->heroes[r->hero_previous].type);
    }
    if(r->active&&r->hero_pending>=0&&r->hero_pending<r->active->hero_count){
        snprintf(pending_id,sizeof pending_id,"%s",r->active->heroes[r->hero_pending].id);
        snprintf(pending_type,sizeof pending_type,"%s",r->active->heroes[r->hero_pending].type);
    }
    if(r->active&&r->hero>=0&&r->hero<r->active->hero_count){
        snprintf(hero_id,sizeof hero_id,"%s",r->active->heroes[r->hero].id);
        snprintf(hero_type,sizeof hero_type,"%s",r->active->heroes[r->hero].type);
    }
    char scroll_key[65]={0};
    if(r->active&&r->pointer_scroll>=0&&r->pointer_scroll<r->active->count)
        snprintf(scroll_key,sizeof scroll_key,"%s",r->active->rows[r->pointer_scroll].key);
    if(rh_service_apply(&r->mailbox,&r->session,&r->active)){
        if(r->pointer_scroll>=0&&(r->pointer_inertia||(r->pointer_down&&r->pointer_moved))){
            int row=-1;for(int i=0;i<r->active->count;i++)if(!strcmp(scroll_key,r->active->rows[i].key)){row=i;break;}
            if(row<0){r->pointer_down=0;r->pointer_inertia=0;}else r->pointer_scroll=row;
        }
        r->hero=0;r->hero_pending=r->hero_previous=-1;int hero_found=0;
        for(int i=0;i<r->active->hero_count;i++){
            const RhServiceCard *c=&r->active->heroes[i];
            if(*hero_id&&!strcmp(hero_id,c->id)&&!strcmp(hero_type,c->type)){r->hero=i;hero_found=1;}
            if(*previous_id&&!strcmp(previous_id,c->id)&&!strcmp(previous_type,c->type))r->hero_previous=i;
            if(*pending_id&&!strcmp(pending_id,c->id)&&!strcmp(pending_type,c->type))r->hero_pending=i;
        }
        if(!hero_found){r->hero_pending=r->hero_previous=-1;r->hero_since=0;}
        if(r->hero_previous<0)r->hero_slide_dir=0;
        memset(r->timeline_since,0,sizeof r->timeline_since);memset(r->timeline_year,0,sizeof r->timeline_year);
        identity(r,r->active->epoch,r->active->revision);out->epoch=r->active->epoch;out->revision=r->active->revision;
        context_rebind(r);
        r->focus_row=r->focus_col=-1;r->preview_row=r->preview_col=-3;memset(r->rank_requested,0,sizeof r->rank_requested);memset(r->rank_ready,0,sizeof r->rank_ready);
    }
    const RhGeometry *g=&r->session.config.geometry;
    /* dt describes the previous presented frame; counters still refer to it. */
    rh_gl_govern_glass(&r->gl,dt*1000.0,1000.0/60.0);
    rh_gl_begin(&r->gl,w,h,g->width,g->height);
    glClearColor(0,0,0,1);glClear(GL_COLOR_BUFFER_BIT);rh_gl_track_black_scene(&r->gl);
    rh_art_begin(r->art,now);rh_text_begin(r->text);
    (void)rh_art_pump(r->art,256u*1024u);
    if(r->active&&r->sidebar_only){
        /* Render the actual host screen into the framebuffer before the same
         * Legacy glass pass used by Home. The host owns the backdrop texture. */
        if(r->sidebar_backdrop){RhGlDraw bg=draw((RhCardRect){0,0,g->width,g->height},GFX_ARTE,1,0);
            bg.texture=r->sidebar_backdrop;(void)rh_gl_draw(&r->gl,&bg);}
        menu_draw(r);
        if(r->sidebar_closing&&r->menu_t<=.002f){r->sidebar_closing=0;
            if(r->cb.action){RhServiceAction a={r->active->epoch,r->active->revision,RH_ACTION_HOST,-1,119};r->cb.action(r->cb.user,&a);}}
    }
    else if(r->active&&r->aux_mode){aux_draw(r);send_focus(r);}
    else if(r->active){
        hero(r,now);RhRenderSink sink={row_sink,card_sink};
        /* Legacy corteFileiras: in Dynamic mode rows normally reach the top.
         * Portrait without hero reserves its header; Stage/Split use the Modern shelf clip. */
        int portrait=r->session.config.mobile&&g->height>g->width;
        float cut=portrait&&!g->hero_enabled?132.f:r->session.stage_split?fmaxf(0,(NV_SHELF_TOP-96.f)*g->anchor_k):0;
        if(cut>0)rh_gl_push_clip(&r->gl,0,cut,g->width,fmaxf(0,g->height-cut));
        rh_render_frame(&r->session,now,fminf(.05f,fmaxf(0,dt)),&sink,r);
        if(cut>0)rh_gl_pop_clip(&r->gl);
        context_tick(r,now);menu_draw(r);clock_draw(r);context_draw(r);send_focus(r);
    }
    out->draws=r->gl.draws;return glGetError()==GL_NO_ERROR;
}
RhHomeAction rh_runtime_key(RhRuntime *r,RhHomeKey key,int down,int repeat,int menu_top){
    if(!r||!r->active||key<RH_NAV_LEFT||key>RH_NAV_BACK)return RH_HOME_NONE;
    if(r->aux_mode){
        if(!down)return RH_HOME_NONE;
        if(key==RH_NAV_BACK)aux_close(r);
        else if(key==RH_NAV_LEFT)aux_command(r,r->aux_mode==1?115:116);
        else if(r->aux_mode==1&&r->active->guide_count>0){int n=r->active->guide_count;
            if(key==RH_NAV_UP&&r->aux_focus>0)r->aux_focus--;
            if(key==RH_NAV_DOWN&&r->aux_focus+1<n)r->aux_focus++;}
        return RH_HOME_MOVED;
    }
    if(r->ctx_open)return context_key(r,key,down,repeat);
    if(r->control_open){
        if(!down)return RH_HOME_NONE;
        if(key==RH_NAV_BACK){if(r->control_edit){r->control_edit=0;r->control_focus=0;}else r->control_open=0;return RH_HOME_MOVED;}
        int ids[7],n=control_items(r,ids),c=r->control_focus;
        if(key==RH_NAV_LEFT&&c%3>0)c--;
        if(key==RH_NAV_RIGHT&&c%3<2&&c+1<n)c++;
        if(key==RH_NAV_UP&&c>=3)c-=3;
        if(key==RH_NAV_DOWN&&c/3<(n-1)/3)c=c+3<n?c+3:n-1;
        r->control_focus=c;return RH_HOME_MOVED;
    }
    if(!down){rh_render_release(&r->session,key);return RH_HOME_NONE;}
    r->pointer_inertia=0;r->pointer_down=0;
    if(r->menu_open){
        if(key==RH_NAV_BACK){menu_dismiss(r);return RH_HOME_MOVED;}
        if(key==RH_NAV_UP||key==RH_NAV_DOWN){
            r->menu_index=menu_move(r,key==RH_NAV_UP?-1:1);return RH_HOME_MOVED;
        }
        if(key==RH_NAV_RIGHT){(void)menu_select(r,r->menu_index);return RH_HOME_MOVED;}
        return RH_HOME_NONE;
    }
    if(r->sidebar_only)return RH_HOME_NONE;
    if(r->clock_focus){
        if(key==RH_NAV_DOWN||key==RH_NAV_BACK){r->clock_focus=0;return RH_HOME_MOVED;}
        if(key==RH_NAV_LEFT){menu_open(r);return RH_HOME_MOVED;}
        if(key==RH_NAV_RIGHT||key==RH_NAV_UP)return RH_HOME_NONE;
    }
    RhHomeAction a=rh_render_key(&r->session,key,repeat,menu_top);
    if(a==RH_HOME_CLOCK){r->clock_focus=1;return RH_HOME_MOVED;}
    if(a==RH_HOME_MENU||a==RH_HOME_BACK_AT_ROOT){menu_open(r);return RH_HOME_MOVED;}
    if((a==RH_HOME_HERO_PREV||a==RH_HOME_HERO_NEXT)&&r->active->hero_count){
        select_hero(r,a==RH_HOME_HERO_NEXT?1:-1,r->now,1);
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
    r->session.user_interacted=1;
    if(r->aux_mode)return long_press?0:aux_select(r,r->aux_focus);
    if(r->ctx_open)return context_activate(r,long_press);
    if(r->control_open)return long_press?0:control_select(r,r->control_focus);
    if(r->menu_open)return long_press?0:menu_select(r,r->menu_index);
    if(r->sidebar_only)return 0;
    if(r->clock_focus)return rh_runtime_clock_command(r,long_press);
    RhHomeSession *h=&r->session.home;
    if(h->hero_focus)return long_press?context_open(r,-1,r->hero):rh_runtime_request(r,RH_ACTION_HERO,-1,r->hero);
    int row=h->focus.fileira,col=h->focus.coluna;
    if(row<0||row>=r->active->count)return 0;
    const RhServiceRow *s=&r->active->rows[row];
    if(!long_press&&r->session.rows[row].stacked&&rh_render_stack_open(&r->session,row))return 1;
    if(col==s->count&&r->active->home_rows[row].view_all)return long_press?0:rh_runtime_request(r,RH_ACTION_SEE_ALL,row,col);
    if(long_press)return context_open(r,row,col);
    return rh_runtime_request(r,s->kind==RH_ROW_FOLDER?RH_ACTION_FOLDER:
        s->kind==RH_ROW_CONTINUE||s->kind==RH_ROW_UPCOMING?RH_ACTION_CONTINUE:RH_ACTION_OPEN,row,col);
}

void rh_runtime_cancel_input(RhRuntime *r){
    if(!r)return;
    context_size_stop(r);r->ok_down=r->ok_long=0;r->host_hold=0;r->hold_fade=0;r->gesture_enabled=0;r->pointer_down=r->pointer_moved=r->pointer_long=r->pointer_inertia=0;
    r->pointer_scroll=RH_SCROLL_NONE;
    memset(&r->gesture,0,sizeof r->gesture);rh_render_release(&r->session,RH_NAV_LEFT);
}
static void gesture_emit(void *user,RhKey key,int down,int repeat){
    RhRuntime *r=user;
    if(key==RH_OK){
        if(down){if(!r->ok_down){r->ok_down=1;r->ok_since=r->now;r->ok_long=0;r->hold_fade=0;}}
        else if(r->ok_down){
            uint32_t elapsed=r->now-r->ok_since;
            r->hold_fade=rh_runtime_hold_progress(r,r->now);r->hold_fade_since=r->now;r->ok_down=0;r->ok_long=0;
            if(elapsed>=NV_HOLD_MS)(void)rh_runtime_activate(r,1);
            else if(elapsed<200u)(void)rh_runtime_activate(r,0);
        }
        return;
    }
    if(key>=RH_LEFT&&key<=RH_DOWN)(void)rh_runtime_key(r,(RhHomeKey)(key-RH_LEFT),down,repeat,0);
}
static void pointer_move(RhRuntime *r,float x,float y,uint32_t now){
    if(r->pointer_long)return;
    float dx=x-r->pointer_x,dy=y-r->pointer_y;
    if(r->aux_mode){
        if(fabsf(dy)>32){r->pointer_moved=1;int n=r->active->guide_count;
            if(r->aux_mode==1&&n>0&&fabsf(y-r->pointer_last_y)>=42){int next=r->aux_focus+(int)((r->pointer_last_y-y)/42);r->aux_focus=next<0?0:next>=n?n-1:next;r->pointer_last_y=y;}}
        r->pointer_last_x=x;return;
    }
    if(r->menu_open){
        /* Sidebar owns its direct-touch stream: no underlying shelf scrolling.
         * Move focus by row-sized steps, so the existing scroll spring keeps
         * Settings and streaming items reachable on shorter screens. */
        if(dx*dx+dy*dy>32.f*32.f)r->pointer_moved=1;
        if(r->pointer_moved&&r->pointer_row==-4&&r->pointer_col!=-2&&fabsf(dy)>=fabsf(dx)){
            const float step=RH_TV_LINHA_H*.9f;
            float delta=r->pointer_last_y-y;
            while(fabsf(delta)>=step){
                int direction=delta>0?1:-1;
                r->menu_index=menu_move(r,direction);
                r->pointer_last_y-=direction*step;
                delta=r->pointer_last_y-y;
            }
        }
        r->pointer_last_x=x;return;
    }
    if(r->ctx_open||r->control_open){
        if(dx*dx+dy*dy>32.f*32.f)r->pointer_moved=1;
        if(r->ctx_open==CTX_SIZE&&r->pointer_row==-5&&r->pointer_col==3&&r->pointer_moved)context_resize_x(r,x);
        r->pointer_last_x=x;r->pointer_last_y=y;return;
    }
    if(!r->pointer_moved&&dx*dx+dy*dy>32.f*32.f){
        r->pointer_moved=1;r->pointer_axis=fabsf(dy)>=fabsf(dx);
        r->pointer_scroll=rh_render_touch_begin(&r->session,r->pointer_axis,r->pointer_x,r->pointer_y);
        r->pointer_last_x=r->pointer_x;r->pointer_last_y=r->pointer_y;r->pointer_move_ms=r->pointer_since;
    }
    if(r->pointer_moved){
        float d=r->pointer_axis?y-r->pointer_last_y:x-r->pointer_last_x;
        if(d!=0){
            uint32_t ms=now-r->pointer_move_ms;
            if(ms)r->pointer_velocity=.6f*d/ms+.4f*r->pointer_velocity;
            r->pointer_move_ms=now;
            if(r->pointer_scroll==RH_SCROLL_HERO)r->pointer_hero_dx=dx;
            else if(r->pointer_scroll>=RH_SCROLL_Y)(void)rh_render_touch_delta(&r->session,r->pointer_scroll,d);
        }
    }
    r->pointer_last_x=x;r->pointer_last_y=y;
}
void rh_runtime_touch(RhRuntime *r,int mode,int event,int64_t finger,float x,float y,uint32_t now){
    if(!r||!r->active||!isfinite(x)||!isfinite(y))return;
    r->now=now;
    if(event==RH_TOUCH_CANCEL){rh_runtime_cancel_input(r);return;}
    if(mode){
        r->pointer_inertia=0;r->pointer_down=0;r->gesture_enabled=1;
        if(event==RH_TOUCH_DOWN&&r->gesture.finger_down)r->ok_down=0;
        rh_gesture_event(&r->gesture,1,(RhTouch)event,finger,x,y,now,gesture_emit,r);return;
    }
    r->gesture_enabled=0;
    const RhGeometry *g=&r->session.config.geometry;
    x=anim_clamp(x,0,1)*g->width;y=anim_clamp(y,0,1)*g->height;
    if(event==RH_TOUCH_DOWN){
        if(r->pointer_down){rh_runtime_cancel_input(r);return;}
        r->pointer_stopped=r->pointer_inertia;r->pointer_inertia=0;r->pointer_down=1;
        r->pointer_moved=r->pointer_long=0;r->hold_fade=0;r->pointer_since=r->pointer_move_ms=now;
        r->pointer_scroll=RH_SCROLL_NONE;r->pointer_velocity=r->pointer_hero_dx=0;
        r->pointer_finger=finger;r->pointer_revision=r->active->revision;
        r->pointer_x=r->pointer_last_x=x;r->pointer_y=r->pointer_last_y=y;
        r->pointer_target=hit(r,x,y,&r->pointer_row,&r->pointer_col);return;
    }
    if(!r->pointer_down||r->pointer_finger!=finger)return;
    if(event==RH_TOUCH_MOVE){pointer_move(r,x,y,now);return;}
    if(event!=RH_TOUCH_UP)return;
    pointer_move(r,x,y,now);
    if(!r->pointer_moved&&!r->pointer_stopped){
        r->hold_fade=r->pointer_long?1:rh_runtime_hold_progress(r,now);
        r->hold_fade_since=now;
    }
    r->pointer_down=0;
    if(r->pointer_long)return;
    if(r->pointer_moved){
        float velocity=now-r->pointer_move_ms<90?r->pointer_velocity:0;
        if(r->pointer_scroll==RH_SCROLL_HERO){
            float distance=fabsf(r->pointer_hero_dx)/g->width;
            if(distance>=.20f||(distance>=.035f&&fabsf(velocity)>=.65f))
                select_hero(r,r->pointer_hero_dx<0?1:-1,now,1);
        }else if(r->pointer_scroll>=RH_SCROLL_Y&&fabsf(velocity)>=.45f){
            r->pointer_velocity=velocity;r->pointer_inertia=1;r->pointer_inertia_ms=now;
        }
        return;
    }
    if(!r->pointer_stopped){
        uint32_t elapsed=now-r->pointer_since;
        if(elapsed>=NV_HOLD_MS)(void)pointer_activate(r,1);
        else if(elapsed<200u)(void)pointer_activate(r,0);
    }
}
void rh_runtime_top(RhRuntime *r){
    if(!r||!r->active)return;
    context_close(r);aux_close(r);r->control_open=0;rh_runtime_cancel_input(r);rh_render_touch_clear(&r->session);
    r->session.user_interacted=1;
    RhHomeSession *h=&r->session.home;h->focus.fileira=h->focus.coluna=0;
    h->hero_focus=r->active->home.hero_available;
    for(int i=0;i<h->focus.nFileiras;i++)h->focus.colunaLembrada[i]=0;
    r->focus_row=r->focus_col=-1;
}
