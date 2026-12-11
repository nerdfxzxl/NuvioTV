#include "home_session.h"
#include <math.h>
#include <string.h>
#include <limits.h>
/* Adapted from Legacy home.c posCapturar/posAplicarTabela, focoVertical,
 * home_evento_ and home_atualizar. Catalog ownership, actions and rendering
 * stay outside this pure navigation/scroll session. */
void rh_home_reset(RhHomeSession *s) {
    memset(s,0,sizeof *s); s->hero_focus=1;
}
static int same(const char *a,const char *b){return a && b && !strcmp(a,b);}
static int ignored(const char *key){return same(key,"last_session");}
static int first(const Foco *f){
    for(int i=0;i<f->nFileiras;i++) if(f->nColunas[i]>0) return i;
    return -1;
}
static int valid(const RhHomeSnapshot *p){
    if(!p || p->count<0 || p->count>RH_HOME_MAX_ROWS || (p->count && !p->rows)) return 0;
    int total=0;
    for(int i=0;i<p->count;i++){
        const RhHomeRow *r=&p->rows[i];const RhRowGeometry *g=&r->geometry;
        if(!r->key || !r->key[0] || r->count<0 || r->count>RH_HOME_MAX_ITEMS-total ||
           (r->count && !r->items) || (r->view_all!=0 && r->view_all!=1) ||
           !isfinite(g->width) || !isfinite(g->height) || !isfinite(g->step) ||
           !isfinite(g->total_height) || !isfinite(g->gap) || !isfinite(g->x_offset) ||
           g->width<=0 || g->height<=0 || g->step<=0 || g->total_height<g->height) return 0;
        total+=r->count;
        for(int j=0;j<i;j++) if(same(r->key,p->rows[j].key)) return 0;
        for(int j=0;j<r->count;j++)
            if(!r->items[j].id || !r->items[j].id[0] || !r->items[j].type || !r->items[j].type[0]) return 0;
    }
    return 1;
}
static int row_find(const RhHomeSnapshot *p,const char *key){
    if(!key || ignored(key)) return -1;
    for(int i=0;i<p->count;i++) if(same(key,p->rows[i].key)) return i;
    return -1;
}
static int restore_col(const RhHomeRow *old,const RhHomeRow *new_row,int col){
    /* Legacy: column zero always remains zero; nonzero follows id + type.
     * The View All synthetic tile falls back to a clamped column. */
    if(col>0 && col<old->count){
        const RhItemIdentity *id=&old->items[col];
        for(int i=0;i<new_row->count;i++)
            if(same(id->id,new_row->items[i].id) && same(id->type,new_row->items[i].type)) return i;
    }
    int n=new_row->count+new_row->view_all;
    if(col>=n) col=n-1;
    return col<0?0:col;
}
int rh_home_publish(RhHomeSession *s,const RhHomeSnapshot *p){
    if(!s || !valid(p) || (s->published && p->generation<=s->snapshot.generation)) return 0;
    /* Allocate fixed scratch on stack, not a copy of the catalog. The old
     * borrowed snapshot is still immutable while matching full identities. */
    int cols[RH_HOME_MAX_ROWS]={0}, remembered[RH_HOME_MAX_ROWS]={0};
    float scroll[RH_HOME_MAX_ROWS]={0};
    int old_focus=s->focus.fileira, next_focus=-1;
    for(int i=0;i<p->count;i++){
        const RhHomeRow *r=&p->rows[i];
        cols[i]=r->count+r->view_all;
        int old=row_find(&s->snapshot,r->key);
        if(old<0) continue;
        int c=old==old_focus?s->focus.coluna:s->focus.colunaLembrada[old];
        remembered[i]=restore_col(&s->snapshot.rows[old],r,c);
        scroll[i]=floorf(fmaxf(0,s->scroll_x[old])+0.5f);
        if(old==old_focus && cols[i]>0) next_focus=i;
    }
    focus_iniciar(&s->focus,p->count,cols);
    memset(s->scroll_x,0,sizeof s->scroll_x);
    memset(s->velocity_x,0,sizeof s->velocity_x);
    for(int i=0;i<p->count;i++){
        s->focus.colunaLembrada[i]=remembered[i];
        s->scroll_x[i]=scroll[i];
        s->geometry[i]=p->rows[i].geometry;
    }
    if(next_focus<0) next_focus=first(&s->focus);
    s->focus.fileira=next_focus<0?0:next_focus;
    s->focus.coluna=next_focus<0?0:remembered[next_focus];
    if(next_focus<0) s->hero_focus=1;
    else if(!p->hero_available) s->hero_focus=0;
    else if(!s->published) s->hero_focus=1;
    s->snapshot=*p;s->published=1;
    return 1;
}
static float center_x(const RhHomeSession *s,int row,int col){
    const RhRowGeometry *g=&s->geometry[row];
    return col*g->step-s->scroll_x[row]+0.5f*g->width;
}
static int vertical(RhHomeSession *s,int dy){
    int old=s->focus.fileira;
    float cx=center_x(s,old,s->focus.coluna);
    if(!focus_mover(&s->focus,0,dy)) return 0;
    int r=s->focus.fileira,best=s->focus.coluna;
    if(s->geometry[r].type==FILEIRA_HEROI_DIVIDIDO) return 1;
    /* Same nearest visual center, with ties preserving remembered column.
     * The affine row geometry permits O(1) selection rather than scanning
     * every card, including long history rows. */
    float ideal=(cx+s->scroll_x[r]-0.5f*s->geometry[r].width)/s->geometry[r].step;
    int last=s->focus.nColunas[r]-1;
    ideal=fminf((float)last,fmaxf(0,ideal));
    int lo=(int)floorf(ideal),hi=lo<last?lo+1:lo;
    if(fabsf(center_x(s,r,lo)-cx)<fabsf(center_x(s,r,best)-cx)) best=lo;
    if(fabsf(center_x(s,r,hi)-cx)<fabsf(center_x(s,r,best)-cx)) best=hi;
    s->focus.coluna=s->focus.colunaLembrada[r]=best;return 1;
}
RhHomeAction rh_home_key(RhHomeSession *s,RhHomeKey key,int repeat,int menu_top){
    if(!s || !s->published) return RH_HOME_NONE;
    int r=s->focus.fileira,f=first(&s->focus),has=f>=0;
    if(key==RH_NAV_BACK){
        if(repeat) return RH_HOME_NONE;
        if(!s->hero_focus && has){
            if(s->focus.coluna>0) s->focus.coluna=s->focus.colunaLembrada[r]=0;
            else if(s->snapshot.hero_available) s->hero_focus=1;
            else {s->focus.fileira=f;s->focus.coluna=s->focus.colunaLembrada[f]=0;}
            return RH_HOME_MOVED;
        }
        return RH_HOME_BACK_AT_ROOT;
    }
    if(s->hero_focus || !has){
        if(key==RH_NAV_DOWN && has){
            s->focus.fileira=f;s->focus.coluna=s->focus.colunaLembrada[f]=0;
            s->hero_focus=0;return RH_HOME_MOVED;
        }
        if(key==RH_NAV_UP) return menu_top?RH_HOME_MENU:RH_HOME_CLOCK;
        if(!s->snapshot.hero_available) return key==RH_NAV_LEFT?RH_HOME_MENU:RH_HOME_NONE;
        if(key==RH_NAV_LEFT) return RH_HOME_HERO_PREV;
        if(key==RH_NAV_RIGHT) return RH_HOME_HERO_NEXT;
        return RH_HOME_NONE;
    }
    if(key==RH_NAV_LEFT){
        if(!s->focus.coluna) return repeat || s->left_held?RH_HOME_NONE:RH_HOME_MENU;
        s->left_held=1;
        return focus_mover(&s->focus,-1,0)?RH_HOME_MOVED:RH_HOME_NONE;
    }
    if(key==RH_NAV_RIGHT) return focus_mover(&s->focus,1,0)?RH_HOME_MOVED:RH_HOME_NONE;
    if(key==RH_NAV_DOWN) return vertical(s,1)?RH_HOME_MOVED:RH_HOME_NONE;
    if(key==RH_NAV_UP){
        if(vertical(s,-1)) return RH_HOME_MOVED;
        if(s->snapshot.hero_available){s->hero_focus=1;return RH_HOME_MOVED;}
        return menu_top?RH_HOME_MENU:RH_HOME_CLOCK;
    }
    return RH_HOME_NONE;
}
void rh_home_release(RhHomeSession *s,RhHomeKey key){if(s && key==RH_NAV_LEFT)s->left_held=0;}
void rh_home_step(RhHomeSession *s,const RhGeometry *g,float open,float dt,int reduced){
    if(!s || !g || !s->published) return;
    int r=s->focus.fileira;
    for(int i=0;i<s->snapshot.count;i++){
        if(i!=r && s->velocity_x[i]==0) continue;
        if(!s->focus.nColunas[i] || s->geometry[i].type==FILEIRA_PALCO) continue;
        int col=i==r?s->focus.coluna:s->focus.colunaLembrada[i];
        float target=rh_dynamic_horizontal(g,&s->geometry[i],col,s->scroll_x[i],
            i==r && !s->hero_focus?open:0,s->snapshot.rows[i].view_all && col==s->snapshot.rows[i].count-1);
        s->scroll_x[i]=rh_dynamic_scroll_step(&s->velocity_x[i],s->scroll_x[i],target,dt,reduced);
    }
    float target=s->hero_focus?-rh_dynamic_hero_push(g):
        rh_dynamic_center(g,s->geometry,(size_t)s->snapshot.count,(size_t)r);
    s->scroll_y=rh_dynamic_scroll_step(&s->velocity_y,s->scroll_y,target,dt,reduced);
}
