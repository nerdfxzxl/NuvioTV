#include "stage.h"
#include "anim.h"
#include "layout.h"
#include <math.h>
/* Port of Legacy home.c palcoDesloca, palcoGeo, palcoExtent,
 * palcoColunaEm, palcoProgresso and palcoPasso. No per-card tween queue. */
float rh_stage_displacement(float w,float d){
    float k=anim_clamp(d,-1,1);
    return k*(w-w*NV_PALCO_VIZ)*0.5f+(k>0?k*(NV_PALCO_INFO_W+NV_PALCO_INFO_VAO):0);
}
void rh_stage_card(const RhRowGeometry *r,float pos,int col,float x,float *cx,float *scale){
    float d=col-pos;
    *scale=1-(1-NV_PALCO_VIZ)*fminf(1,fabsf(d));
    *cx=x+col*r->step+r->width*0.5f+rh_stage_displacement(r->width,d);
}
float rh_stage_extent(const RhRowGeometry *r,float pos,int n){
    if(n<=0)return 0;
    float cx,sc;rh_stage_card(r,pos,n-1,0,&cx,&sc);
    return cx+r->width*sc*0.5f;
}
int rh_stage_nearest(const RhRowGeometry *r,float pos,int n,float x){
    if(n<=0)return -1;
    float best=1e30f;int col=0;
    for(int c=0;c<n;c++){
        float cx,sc;rh_stage_card(r,pos,c,0,&cx,&sc);
        float d=fabsf(cx-x);if(d<best){best=d;col=c;}
    }
    return col;
}
float rh_stage_progress(uint32_t ms,int reduced){
    if(reduced || anim_politica_reduzida)return 1;
    float t=anim_clamp(((float)ms-NV_PALCO_START_MS)/NV_PALCO_MOVE_MS,0,1),u=1-t;
    return 1-u*u*u*u*u;
}
void rh_stage_step(RhStage *s,const RhGeometry *g,const RhRowGeometry *r,int target,
    int last_view_all,uint32_t now,int reduced){
    if(!s->ready){
        s->ready=1;s->target=s->previous=target;
        s->from=s->position=(float)target;
        s->scroll_from=s->scroll_target=s->scroll;
        s->since=now;s->text=1;
    } else if(target!=s->target){
        s->previous=s->text>=.5f?s->target:s->previous;
        s->target=target;s->from=s->position;s->scroll_from=s->scroll;
        s->scroll_target=rh_dynamic_horizontal(g,r,target,s->scroll,0,last_view_all);
        s->since=now;s->text=0;
    }
    uint32_t ms=now-s->since;float p=rh_stage_progress(ms,reduced);
    s->position=anim_mistura(s->from,(float)target,p);
    s->scroll_target=rh_dynamic_horizontal(g,r,target,s->scroll_target,0,last_view_all);
    s->scroll=anim_mistura(s->scroll_from,s->scroll_target,p);
    s->text=s->previous==target || reduced || anim_politica_reduzida?1:
        anim_clamp(((float)ms-NV_PALCO_TEXT_DELAY_MS)/NV_PALCO_TEXT_MS,0,1);
    if(s->text>=1)s->previous=target;
}
