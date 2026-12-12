#include "render_session.h"
#include <assert.h>
#include <stdio.h>
#include <math.h>
static RhRenderSession s;
static RhItemIdentity items[2000];
typedef struct {int count,focus,stage;float open;} Trace;
static void card(void *user,const RhRenderCard *c){
    Trace *t=user;t->count++;
    assert(isfinite(c->rect.x)&&isfinite(c->rect.y)&&c->rect.w>0&&c->rect.h>0);
    if(c->focused){t->focus++;t->open=c->open;if(c->type==FILEIRA_PALCO)t->stage++;}
}
int main(void){
    assert(rh_expansion_art_wide(FILEIRA_POSTER,0,0,1,212,318));
    assert(!rh_expansion_art_wide(FILEIRA_POSTER,0,0,0,212,318));
    assert(!rh_expansion_art_wide(FILEIRA_POSTER,0,1,1,212,318));
    assert(rh_expansion_art_wide(FILEIRA_NORMAL,1,0,1,384,216));
    assert(!rh_expansion_art_wide(FILEIRA_FICHA,1,0,1,540,318));
    RhRenderConfig cfg={{1920,1080,198,1816,1,1,1,1,0,0,0,1},0,1,1,1};
    RhRowGeometry p,st;
    assert(rh_dynamic_measure(&cfg.geometry,FILEIRA_POSTER,FIL_TIPO_CARTAZ,1,0,&p));
    assert(rh_dynamic_measure(&cfg.geometry,FILEIRA_PALCO,FIL_TIPO_PALCO,1,0,&st));
    for(int i=0;i<2000;i++)items[i]=(RhItemIdentity){"id","movie"};
    RhHomeRow rows[]={{"posters",items,2000,0,p},{"stage",items,10,0,st}};
    RhHomeSnapshot snap={rows,2,1,1};
    RhRowConfig specs[]={{FIL_TIPO_CARTAZ,0,1,{0}},{FIL_TIPO_PALCO,0,1,{0}}};
    rh_render_reset(&s,&cfg);
    assert(rh_render_publish(&s,&snap,specs));
    RhRenderSink sink={NULL,card};Trace trace={0};
    rh_render_frame(&s,100,.016f,&sink,&trace);assert(s.home.hero_focus&&trace.focus==0);
    assert(rh_render_key(&s,RH_NAV_DOWN,0,0)==RH_HOME_MOVED);
    trace=(Trace){0};rh_render_frame(&s,116,.016f,&sink,&trace);
    assert(trace.count<=RH_CARD_WINDOW*2 && trace.focus==1 && trace.open==1);
    /* Trailer autoplay has no input to native expansion. A later metadata
     * publication must preserve the already-settled expansion. */
    cfg.instant=0;cfg.reduced=0;assert(rh_render_configure(&s,&cfg));
    trace=(Trace){0};rh_render_frame(&s,400,.016f,&sink,&trace);assert(trace.open>.99f);
    snap.generation=2;assert(rh_render_publish(&s,&snap,specs));
    trace=(Trace){0};rh_render_frame(&s,416,.016f,&sink,&trace);
    assert(trace.focus==1&&trace.open>.99f);
    cfg.expand=0;cfg.instant=1;cfg.reduced=1;assert(rh_render_configure(&s,&cfg));
    trace=(Trace){0};rh_render_frame(&s,432,.016f,&sink,&trace);assert(trace.open==0);
    cfg.expand=1;assert(rh_render_configure(&s,&cfg));
    trace=(Trace){0};rh_render_frame(&s,448,.016f,&sink,&trace);assert(trace.open==1);
    assert(rh_render_key(&s,RH_NAV_DOWN,0,0)==RH_HOME_MOVED);
    trace=(Trace){0};rh_render_frame(&s,464,.016f,&sink,&trace);
    assert(s.stage_split && trace.stage==1 && trace.focus==1);
    assert(rh_render_key(&s,RH_NAV_RIGHT,0,0)==RH_HOME_MOVED);
    rh_render_frame(&s,480,.016f,NULL,NULL);
    assert(s.state[1].stage.position==(float)s.home.focus.coluna);
    assert(rh_render_key(&s,RH_NAV_BACK,0,0)==RH_HOME_MOVED);
    assert(rh_render_key(&s,RH_NAV_BACK,0,0)==RH_HOME_MOVED);
    rh_render_frame(&s,496,.016f,NULL,NULL);assert(s.home.hero_focus&&!s.stage_split);
    assert(!rh_render_publish(&s,&snap,specs));
    /* Free touch moves actual logical offsets, never synthetic row jumps. */
    assert(rh_render_touch_begin(&s,1,500,600)==RH_SCROLL_Y);
    float before=s.home.scroll_y;
    assert(rh_render_touch_delta(&s,RH_SCROLL_Y,-400));
    assert(fabsf(s.home.scroll_y-before-400)<.01f);
    float moved=s.home.scroll_y;
    rh_render_frame(&s,512,.016f,NULL,NULL);assert(s.home.scroll_y==moved);
    rh_render_touch_resume(&s);assert(!s.free_y);
    rh_render_touch_select(&s,0,20);assert(!s.home.hero_focus&&s.home.focus.coluna==20);
    rh_render_frame(&s,528,.016f,NULL,NULL);
    RhGeometryVariant v={0};
    float y=rh_dynamic_variant_top(&cfg.geometry,&v)-s.home.scroll_y+70;
    assert(rh_render_touch_begin(&s,0,600,y)==0);
    before=s.home.scroll_x[0];assert(rh_render_touch_delta(&s,0,-400));
    moved=s.home.scroll_x[0];assert(moved>before);
    rh_render_frame(&s,544,.016f,NULL,NULL);assert(s.home.scroll_x[0]==moved);
    rh_render_touch_resume(&s);
    assert(!s.free_y&&!s.free_x[0]&&s.home.focus.fileira==0&&s.home.focus.coluna>0);
    assert(s.home.focus.coluna==s.home.focus.colunaLembrada[0]);
    RhRowGeometry stack;
    assert(rh_dynamic_measure(&cfg.geometry,FILEIRA_TOP10,FIL_TIPO_TOP10,1,1,&stack));
    RhHomeRow ranked[]={{"ranked",items,50,1,stack}};
    RhHomeSnapshot rankedSnap={ranked,1,0,1};
    RhRowConfig rankedCfg[]={{FIL_TIPO_TOP10,1,1,{0}}};
    rh_render_reset(&s,&cfg);assert(rh_render_publish(&s,&rankedSnap,rankedCfg));
    assert(s.home.focus.nColunas[0]==1&&s.rows[0].stacked);
    assert(rh_render_stack_open(&s,0));assert(s.home.focus.nColunas[0]==51&&!s.rows[0].stacked);
    assert(rh_render_key(&s,RH_NAV_RIGHT,0,0)==RH_HOME_MOVED);
    rankedSnap.generation=2;assert(rh_render_publish(&s,&rankedSnap,rankedCfg));assert(!s.rows[0].stacked);
    rh_render_reset(&s,&cfg);assert(rh_render_publish(&s,&rankedSnap,rankedCfg));
    assert(rh_render_restore(&s,0,15)&&s.home.focus.coluna==15&&s.home.scroll_x[0]>0&&!s.rows[0].stacked);
    assert(!rh_render_restore(&s,0,2));
    puts("PASS render session, expansion, Stage, touch, stacked ranking and stable restore");
    return 0;
}
