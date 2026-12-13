#include "render_session.h"
#include "layout.h"
#include <math.h>
#include <string.h>
#include <stdlib.h>
/* A render-thread adapter of Legacy's home_atualizar/home_desenhar order.
 * Geometry, focus, stage and expansion use the previously extracted kernels.
 * Descriptors are consumed by the future original GL drawing backend. */
static int split(const RhRenderSession *s){
    int r=s->home.focus.fileira;
    return r>=0 && r<s->home.snapshot.count &&
        rh_dynamic_stage_split(s->home.hero_focus,r==s->style_preview_row?s->style_preview_type:s->home.snapshot.rows[r].geometry.type);
}
static RhGeometryVariant variant(const RhRenderSession *s,const RhRowConfig *row,int stage){
    RhGeometryVariant v=row->variant;v.mobile=s->config.mobile;v.stage_split=stage;return v;
}
static int measure(const RhRenderSession *s,const RhHomeSnapshot *p,const RhRowConfig *rows,int stage,RhRowGeometry *out){
    for(int i=0;i<p->count;i++){
        RhGeometryVariant v=variant(s,&rows[i],stage);
        if(!rh_dynamic_measure_variant(&s->config.geometry,&v,i==s->style_preview_row?s->style_preview_type:p->rows[i].geometry.type,
            rows[i].preference,rows[i].size_factor,rows[i].stacked,&out[i]))return 0;
    }
    return 1;
}
void rh_render_reset(RhRenderSession *s,const RhRenderConfig *cfg){
    memset(s,0,sizeof *s);rh_home_reset(&s->home);rh_expansion_reset(&s->expansion);
    s->config=*cfg;s->geometry_dirty=1;s->style_preview_row=-1;
}
int rh_render_publish(RhRenderSession *s,const RhHomeSnapshot *p,const RhRowConfig *rows){
    if(!s || !p || p->count<0 || p->count>RH_HOME_MAX_ROWS || (p->count && (!p->rows || !rows)))return 0;
    RhRowGeometry g[RH_HOME_MAX_ROWS];
    int old_preview=s->style_preview_row;s->style_preview_row=-1;
    if(!measure(s,p,rows,0,g) || !measure(s,p,rows,1,g)){s->style_preview_row=old_preview;return 0;}
    RhHomeSnapshot previous=s->home.snapshot;
    RhExpansion expansion=s->expansion;
    RhRenderRowState *keep=p->count?calloc((size_t)p->count,sizeof *keep):NULL;
    if(!rh_home_publish(&s->home,p)){s->style_preview_row=old_preview;free(keep);return 0;}
    /* A hero can arrive after the first catalog publication. Preserve deliberate user focus. */
    if(p->hero_available&&!previous.hero_available&&!s->user_interacted&&!s->restored)s->home.hero_focus=1;
    int exp_row=-1,exp_col=-1;
    unsigned char free_keep[RH_HOME_MAX_ROWS]={0},stack_keep[RH_HOME_MAX_ROWS]={0};
    /* Metadata and pagination publications must not collapse the focused
     * poster or restart Stage. Keep only slots with the same full identity. */
    if(keep)for(int i=0;i<p->count;i++)for(int j=0;j<previous.count;j++){
        const RhHomeRow *a=&previous.rows[j],*b=&p->rows[i];
        if(strcmp(a->key,b->key)||a->geometry.type!=b->geometry.type||s->rows[j].preference!=rows[i].preference||s->rows[j].size_factor!=rows[i].size_factor)continue;
        keep[i]=s->state[j];free_keep[i]=s->free_x[j];
        stack_keep[i]=rows[i].stacked&&!s->rows[j].stacked;
        int stage_same=1;
        for(int k=0;k<RH_CARD_WINDOW;k++){
            int c=keep[i].tag[k]-1;if(c<0)continue;
            if(c>=a->count||c>=b->count||strcmp(a->items[c].id,b->items[c].id)||strcmp(a->items[c].type,b->items[c].type)){
                keep[i].tag[k]=0;keep[i].cards[k]=(RhCardAnim){0};stage_same=0;
            }else if(j==expansion.row&&c==expansion.col){exp_row=i;exp_col=c;}
        }
        if(!stage_same)keep[i].stage=(RhStage){0};
        break;
    }
    if(p->count)memcpy(s->rows,rows,(size_t)p->count*sizeof *rows);
    for(int i=0;i<p->count;i++){
        if(stack_keep[i])s->rows[i].stacked=0;
        if(s->rows[i].stacked&&p->rows[i].count>0){
            s->home.focus.nColunas[i]=1;s->home.focus.colunaLembrada[i]=0;s->home.scroll_x[i]=0;
            if(s->home.focus.fileira==i)s->home.focus.coluna=0;
        }
    }
    memcpy(s->free_x,free_keep,sizeof s->free_x);
    memset(s->state,0,sizeof s->state);
    if(keep){memcpy(s->state,keep,(size_t)p->count*sizeof *keep);free(keep);}
    rh_expansion_reset(&s->expansion);
    if(exp_row>=0){s->expansion=expansion;s->expansion.row=exp_row;s->expansion.col=exp_col;}
    s->geometry_dirty=1;return 1;
}
int rh_render_configure(RhRenderSession *s,const RhRenderConfig *cfg){
    if(!s || !cfg)return 0;
    if(!memcmp(&s->config,cfg,sizeof *cfg))return 1;
    RhRenderConfig old=s->config;s->config=*cfg;
    RhRowGeometry g[RH_HOME_MAX_ROWS];
    if(!measure(s,&s->home.snapshot,s->rows,0,g) || !measure(s,&s->home.snapshot,s->rows,1,g)){
        s->config=old;return 0;
    }
    s->geometry_dirty=1;return 1;
}
static int refresh(RhRenderSession *s){
    int stage=split(s);
    if(!s->geometry_dirty && stage==s->stage_split)return 1;
    if(!measure(s,&s->home.snapshot,s->rows,stage,s->home.geometry))return 0;
    s->stage_split=stage;s->geometry_dirty=0;return 1;
}
int rh_render_preview_style(RhRenderSession *s,int row,TipoFileira type,const RhRowConfig *cfg,int preview){
    if(!s||!cfg||row<0||row>=s->home.snapshot.count)return 0;
    int changed=s->rows[row].preference!=cfg->preference||s->rows[row].stacked!=cfg->stacked||s->home.geometry[row].type!=type;
    s->rows[row]=*cfg;s->style_preview_row=preview?row:-1;s->style_preview_type=type;
    const RhHomeRow *r=&s->home.snapshot.rows[row];int n=cfg->stacked&&r->count?1:r->count+r->view_all;
    s->home.focus.nColunas[row]=n;
    if(s->home.focus.colunaLembrada[row]>=n)s->home.focus.colunaLembrada[row]=n>0?n-1:0;
    if(s->home.focus.fileira==row&&s->home.focus.coluna>=n)s->home.focus.coluna=n>0?n-1:0;
    if(changed){memset(&s->state[row],0,sizeof s->state[row]);rh_expansion_reset(&s->expansion);}
    s->geometry_dirty=1;return refresh(s);
}
int rh_render_stack_open(RhRenderSession *s,int row){
    if(!s||row<0||row>=s->home.snapshot.count||!s->rows[row].stacked)return 0;
    const RhHomeRow *r=&s->home.snapshot.rows[row];
    if(!r->count)return 0;
    s->rows[row].stacked=0;s->home.focus.nColunas[row]=r->count+r->view_all;
    s->home.focus.colunaLembrada[row]=0;s->home.scroll_x[row]=0;s->home.velocity_x[row]=0;
    if(s->home.focus.fileira==row)s->home.focus.coluna=0;
    memset(&s->state[row],0,sizeof s->state[row]);
    s->geometry_dirty=1;return refresh(s);
}
int rh_render_restore(RhRenderSession *s,int row,int col){
    if(!s||!s->home.published||s->user_interacted||s->restored||row<0||row>=s->home.snapshot.count||
        col<0||col>=s->home.snapshot.rows[row].count)return 0;
    if(col>0&&s->rows[row].stacked&&!rh_render_stack_open(s,row))return 0;
    RhHomeSession *h=&s->home;
    h->hero_focus=0;h->focus.fileira=row;h->focus.coluna=h->focus.colunaLembrada[row]=col;
    if(!refresh(s))return 0;
    RhGeometryVariant v={0};v.mobile=s->config.mobile;v.stage_split=s->stage_split;
    h->scroll_y=rh_dynamic_variant_scroll_y(&s->config.geometry,&v,h->geometry,(size_t)h->snapshot.count,(size_t)row);
    h->scroll_x[row]=rh_dynamic_horizontal(&s->config.geometry,&h->geometry[row],col,0,0,0);
    h->velocity_y=h->velocity_x[row]=0;
    s->restored=1;return 1;
}
static float touch_max_y(RhRenderSession *s){
    RhGeometry *g=&s->config.geometry;RhGeometryVariant v={0};v.mobile=s->config.mobile;v.stage_split=s->stage_split;
    float y=rh_dynamic_variant_top(g,&v),gap=rh_dynamic_variant_gap(g,&v);
    for(int i=0;i<s->home.snapshot.count;i++)y+=NV_LEGACY_ROW_HEAD_H+s->home.geometry[i].total_height+(i+1<s->home.snapshot.count?gap:0);
    return fmaxf(-rh_dynamic_variant_hero_push(g,&v),y-g->height+48);
}
static float touch_min_y(RhRenderSession *s){
    RhGeometryVariant v={0};v.mobile=s->config.mobile;v.stage_split=s->stage_split;
    return s->home.snapshot.hero_available?-rh_dynamic_variant_hero_push(&s->config.geometry,&v):0;
}
static float touch_max_x(RhRenderSession *s,int i){
    RhRowGeometry *m=&s->home.geometry[i];RhGeometry *g=&s->config.geometry;
    int n=s->home.focus.nColunas[i];if(n<=0)return 0;
    float extra=0;
    if(s->expansion.row==i&&s->expansion.col>=0){
        int k=s->expansion.col%RH_CARD_WINDOW;
        if(s->state[i].tag[k]==s->expansion.col+1)extra=fmaxf(0,rh_expansion_extra(m,&s->state[i].cards[k],g->focus_border,1));
    }
    float end=m->type==FILEIRA_PALCO?rh_stage_extent(m,s->state[i].stage.position,n):(n-1)*m->step+m->width+m->x_offset;
    return fmaxf(0,end+extra-(g->content_right-g->content_x));
}
void rh_render_touch_clear(RhRenderSession *s){if(s){s->free_y=0;memset(s->free_x,0,sizeof s->free_x);}}
int rh_render_touch_begin(RhRenderSession *s,int vertical,float x,float y){
    if(!s||!s->home.published||!refresh(s))return RH_SCROLL_NONE;
    s->user_interacted=1;
    RhHomeSession *h=&s->home;RhGeometry *g=&s->config.geometry;
    if(x<g->content_x||x>=g->width||y<0||y>=g->height)return RH_SCROLL_NONE;
    RhGeometryVariant v={0};v.mobile=s->config.mobile;v.stage_split=s->stage_split;
    if(vertical){
        if(!h->snapshot.count)return RH_SCROLL_NONE;
        s->free_y=1;h->velocity_y=0;return RH_SCROLL_Y;
    }
    float top=rh_dynamic_variant_top(g,&v)-h->scroll_y,gap=rh_dynamic_variant_gap(g,&v);
    for(int i=0;i<h->snapshot.count;i++){
        float height=NV_LEGACY_ROW_HEAD_H+h->geometry[i].total_height;
        if(y>=top&&y<top+height){
            if(!h->focus.nColunas[i])return RH_SCROLL_NONE;
            if(!s->free_y)s->free_y=2;
            s->free_x[i]=1;h->velocity_y=h->velocity_x[i]=0;return i;
        }
        top+=height+gap;
    }
    if(h->snapshot.hero_available&&h->hero_focus&&y<g->height+rh_dynamic_hero_y(g,h->scroll_y)){
        if(!s->free_y)s->free_y=2;
        h->velocity_y=0;return RH_SCROLL_HERO;
    }
    return RH_SCROLL_NONE;
}
int rh_render_touch_delta(RhRenderSession *s,int target,float delta){
    if(!s||!isfinite(delta)||!refresh(s))return 0;
    RhHomeSession *h=&s->home;float before;
    if(target==RH_SCROLL_Y){
        before=h->scroll_y;h->scroll_y=anim_clamp(before-delta,touch_min_y(s),touch_max_y(s));h->velocity_y=0;
        return fabsf(h->scroll_y-before)>.001f;
    }
    if(target<0||target>=h->snapshot.count||!s->free_x[target])return 0;
    before=h->scroll_x[target];h->scroll_x[target]=anim_clamp(before-delta,0,touch_max_x(s,target));h->velocity_x[target]=0;
    return fabsf(h->scroll_x[target]-before)>.001f;
}
void rh_render_touch_resume(RhRenderSession *s){
    if(!s||!s->home.published||!refresh(s))return;
    RhHomeSession *h=&s->home;RhGeometry *g=&s->config.geometry;
    if(s->free_y==1&&h->snapshot.count){
        if(h->snapshot.hero_available&&h->scroll_y<=touch_min_y(s)+1)h->hero_focus=1;
        else{
            RhGeometryVariant v={0};v.mobile=s->config.mobile;v.stage_split=s->stage_split;
            float y=rh_dynamic_variant_top(g,&v)-h->scroll_y,gap=rh_dynamic_variant_gap(g,&v),best=1e9f;
            int row=-1;
            for(int i=0;i<h->snapshot.count;i++){
                float height=NV_LEGACY_ROW_HEAD_H+h->geometry[i].total_height;
                float dist=fabsf(y+height*.5f-(rh_dynamic_variant_top(g,&v)+g->height)*.5f);
                if(h->focus.nColunas[i]>0&&dist<best){best=dist;row=i;}
                y+=height+gap;
            }
            if(row>=0){h->hero_focus=0;h->focus.fileira=row;h->focus.coluna=h->focus.colunaLembrada[row];}
        }
    }
    for(int i=0;i<h->snapshot.count;i++)if(s->free_x[i]&&h->focus.nColunas[i]){
        RhRowGeometry *m=&h->geometry[i];int n=h->focus.nColunas[i];
        float x=h->scroll_x[i]+(g->content_right-g->content_x)*.35f;
        int col=m->type==FILEIRA_PALCO?rh_stage_nearest(m,s->state[i].stage.position,n,x):(int)(x/m->step);
        if(col<0)col=0;
        if(col>=n)col=n-1;
        h->focus.colunaLembrada[i]=col;if(h->focus.fileira==i)h->focus.coluna=col;
        if(m->type==FILEIRA_PALCO)s->state[i].stage.ready=0;
    }
    rh_render_touch_clear(s);(void)refresh(s);
}
void rh_render_touch_select(RhRenderSession *s,int row,int col){
    if(!s||!s->home.published)return;
    s->user_interacted=1;
    RhHomeSession *h=&s->home;
    if(row==RH_SCROLL_HERO&&h->snapshot.hero_available)h->hero_focus=1;
    else if(row>=0&&row<h->snapshot.count&&col>=0&&col<h->focus.nColunas[row]){
        h->hero_focus=0;h->focus.fileira=row;h->focus.coluna=h->focus.colunaLembrada[row]=col;
    }
    rh_render_touch_clear(s);(void)refresh(s);
}
RhHomeAction rh_render_key(RhRenderSession *s,RhHomeKey key,int repeat,int menu_top){
    if(!s || !refresh(s))return RH_HOME_NONE;
    s->user_interacted=1;rh_render_touch_resume(s);
    RhHomeAction a=rh_home_key(&s->home,key,repeat,menu_top);
    (void)refresh(s);return a;
}
void rh_render_release(RhRenderSession *s,RhHomeKey key){if(s)rh_home_release(&s->home,key);}
static RhCardAnim *slot(RhRenderRowState *s,int col){
    int i=col%RH_CARD_WINDOW;
    if(s->tag[i]!=col+1){s->tag[i]=col+1;s->cards[i]=(RhCardAnim){0};}
    return &s->cards[i];
}
static int window_first(const RhRenderSession *s,int r){
    if(s->home.focus.nColunas[r]<=RH_CARD_WINDOW)return 0;
    float step=fmaxf(1,s->home.geometry[r].step);
    return (int)fmaxf(0,(int)((s->home.scroll_x[r]-s->config.geometry.content_x)/step)-5);
}
static int window_end(const RhRenderSession *s,int r,int first){
    int n=s->home.focus.nColunas[r];
    if(n<=RH_CARD_WINDOW)return n;
    int visible=(int)(s->config.geometry.width/fmaxf(1,s->home.geometry[r].step))+13;
    if(visible>RH_CARD_WINDOW)visible=RH_CARD_WINDOW;
    return first+visible<n?first+visible:n;
}
static float update_expansion(RhRenderSession *s,uint32_t now,float dt){
    int r=s->home.focus.fileira,c=s->home.focus.coluna,er=-1,ec=-1;
    RhGeometry *g=&s->config.geometry;
    int portrait=s->config.mobile && g->height>g->width;
    if(!s->home.hero_focus && r>=0 && r<s->home.snapshot.count &&
        c<s->home.snapshot.rows[r].count &&
        rh_expansion_allowed(s->home.geometry[r].type,g->landscape_posters,portrait,s->config.expand)){
        er=r;ec=c;
    }
    if(er!=s->expansion.row || ec!=s->expansion.col){
        for(int i=0;i<s->home.snapshot.count;i++)
            for(int j=0;j<RH_CARD_WINDOW;j++)s->state[i].cards[j].start=s->state[i].cards[j].open;
        s->expansion=(RhExpansion){now,er,ec};
    }
    int instant=s->config.instant||s->config.reduced;
    RhGeometryVariant v={0};v.mobile=s->config.mobile;v.stage_split=s->stage_split;
    float y=rh_dynamic_variant_top(g,&v)-s->home.scroll_y,gap=rh_dynamic_variant_gap(g,&v);
    for(int i=0;i<s->home.snapshot.count;i++){
        RhRenderRowState *st=&s->state[i];
        float height=NV_LEGACY_ROW_HEAD_H+s->home.geometry[i].total_height,top=y;
        y+=height+gap;
        if(i!=r && (top>g->height+400 || top+height < -400)){
            memset(st->cards,0,sizeof st->cards);memset(st->tag,0,sizeof st->tag);st->focus=0;
            continue;
        }
        int first=window_first(s,i),end=window_end(s,i,first);
        for(int j=first;j<end;j++){
            RhCardAnim *a=slot(st,j);
            rh_expansion_step(&s->expansion,a,i,j,!s->home.hero_focus&&i==r&&j==c,now,dt,instant);
        }
        float f=!s->home.hero_focus&&i==r?1.0f:0.0f;
        st->focus=s->config.reduced?f:anim_mola(st->focus,f,dt,NV_MOLA_FOCO);
    }
    if(er<0)return 0;
    return slot(&s->state[er],ec)->open;
}
static void scroll_frame(RhRenderSession *s,uint32_t now,float dt,float open){
    RhHomeSession *h=&s->home;RhGeometry *g=&s->config.geometry;
    int r=h->focus.fileira;
    for(int i=0;i<h->snapshot.count;i++){
        RhRowGeometry *m=&h->geometry[i];int n=h->focus.nColunas[i];
        if(!n)continue;
        int col=i==r?h->focus.coluna:h->focus.colunaLembrada[i];
        int last=h->snapshot.rows[i].view_all && col==h->snapshot.rows[i].count-1;
        if(m->type==FILEIRA_PALCO){
            RhStage *st=&s->state[i].stage;
            if(!st->ready)st->scroll=h->scroll_x[i];
            rh_stage_step(st,g,m,col,last,now,s->config.reduced);
            if(!s->free_x[i])h->scroll_x[i]=st->scroll;
            h->velocity_x[i]=0;
        } else if(!s->free_x[i]&&(i==r || h->velocity_x[i]!=0)){
            float target=rh_dynamic_horizontal(g,m,col,h->scroll_x[i],
                i==r&&!h->hero_focus?open:0,last);
            h->scroll_x[i]=rh_dynamic_scroll_step(&h->velocity_x[i],h->scroll_x[i],target,dt,s->config.reduced);
        }
    }
    RhGeometryVariant v={0};v.mobile=s->config.mobile;v.stage_split=s->stage_split;
    float target=h->hero_focus?-rh_dynamic_variant_hero_push(g,&v):
        rh_dynamic_variant_scroll_y(g,&v,h->geometry,(size_t)h->snapshot.count,(size_t)r);
    if(!s->free_y)h->scroll_y=rh_dynamic_scroll_step(&h->velocity_y,h->scroll_y,target,dt,s->config.reduced);
}
void rh_render_frame(RhRenderSession *s,uint32_t now,float dt,const RhRenderSink *sink,void *user){
    if(!s || !s->home.published || !refresh(s))return;
    RhHomeSession *h=&s->home;RhGeometry *g=&s->config.geometry;
    float open=update_expansion(s,now,dt);
    scroll_frame(s,now,dt,open);
    if(!sink)return;
    RhGeometryVariant v={0};v.mobile=s->config.mobile;v.stage_split=s->stage_split;
    float top=rh_dynamic_variant_top(g,&v),gap=rh_dynamic_variant_gap(g,&v),y=top-h->scroll_y;
    for(int r=0;r<h->snapshot.count;r++){
        RhRowGeometry *m=&h->geometry[r];RhRenderRowState *st=&s->state[r];
        float height=NV_LEGACY_ROW_HEAD_H+m->total_height,ry=y;y+=height+gap;
        if(ry>g->height+200 || ry+height< -200)continue;
        float alpha=s->stage_split?anim_clamp((ry-(top-80))/80,0,1):rh_dynamic_fade(m,ry);
        /* Legacy alfaFileiraHome + smoothstep group opacity. */
        int portrait=s->config.mobile&&g->height>g->width;
        if(portrait||(s->config.mobile&&s->free_y)){
            float cut=portrait&&!g->hero_enabled?132.f:0.f;
            alpha=anim_clamp((ry+height-cut)/80.f,0,1);
        }
        alpha=alpha*alpha*(3-2*alpha);
        if(alpha<=0)continue;
        float card_y=ry+(m->type==FILEIRA_HEROI?62:m->type==FILEIRA_HEROI_DIVIDIDO?59:NV_LEGACY_ROW_HEAD_H);
        int active=!h->hero_focus&&h->focus.fileira==r;
        RhRenderRow row={r,active,m->type,ry,alpha,st->focus,card_y};
        if(sink->row)sink->row(user,&row);
        if(!sink->card)continue;
        int first=window_first(s,r),end=window_end(s,r,first);
        float offset=0;
        for(int c=first;c<end;c++)if(c>0)
            offset-=.5f*rh_expansion_extra(m,slot(st,c),g->focus_border,1);
        for(int c=first;c<end;c++){
            RhCardAnim *a=slot(st,c);
            float x=g->content_x+c*m->step-h->scroll_x[r];
            RhCardRect rect=rh_expansion_rect(m,a,x,card_y,g->focus_border,1,&offset);
            if(m->type==FILEIRA_PALCO){
                float cx,scale;rh_stage_card(m,st->stage.position,c,g->content_x-h->scroll_x[r],&cx,&scale);
                rect=(RhCardRect){cx-m->width*scale*.5f,card_y+m->height*(1-scale)*.5f,m->width*scale,m->height*scale};
            }
            if(rect.x+rect.w< -m->width || rect.x>g->width+m->width)continue;
            RhRenderCard card={r,c,active&&h->focus.coluna==c,c==h->snapshot.rows[r].count,m->type,rect,alpha,a->focus,a->open};
            sink->card(user,&card);
        }
    }
}
