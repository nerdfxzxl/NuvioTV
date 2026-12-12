#include "expansion.h"
#include "anim.h"
#include "layout.h"
#include <math.h>
/* Legacy home.c podeExpandir, expansionStart/expDesde, animFoco and card
 * rectangle calculations. Same 210ms smoothstep and original spring values.
 * Stable card identity/republication is owned by the future renderer session. */
void rh_expansion_reset(RhExpansion *s) { *s=(RhExpansion){0,-1,-1}; }
int rh_expansion_allowed(TipoFileira t,int landscape,int portrait,int enabled) {
    return enabled && !portrait && (t==FILEIRA_POSTER || (t==FILEIRA_NORMAL && !landscape));
}
int rh_expansion_art_wide(TipoFileira type,int landscape,int portrait,int enabled,float base_w,float base_h){
    if(rh_expansion_allowed(type,landscape,portrait,enabled))return 1;
    if(type==FILEIRA_FICHA||type==FILEIRA_TOP10_NUM||type==FILEIRA_TOP10||type==FILEIRA_POSTER_GRANDE||type==FILEIRA_HEROI_DIVIDIDO||type==FILEIRA_PALCO)return 0;
    return base_w>base_h;
}
void rh_expansion_retarget(RhExpansion *s,RhCardAnim *cards,size_t n,int row,int col,uint32_t now) {
    if(s->row==row && s->col==col) return;
    for(size_t i=0;i<n;i++) cards[i].start=cards[i].open;
    s->row=row;s->col=col;s->since=now;
}
void rh_expansion_step(const RhExpansion *s,RhCardAnim *c,int row,int col,int focused,uint32_t now,float dt,int instant) {
    float phase=instant?1.0f:fminf(1.0f,(now-s->since)/210.0f);
    float ease=phase*phase*(3.0f-2.0f*phase);
    float target=(s->row==row && s->col==col)?1.0f:0.0f;
    c->open=c->start+(target-c->start)*ease;
    float f=focused?1.0f:0.0f;
    c->focus=instant?f:anim_mola(c->focus,f,dt,f>c->focus?NV_MOLA_FOCO:NV_MOLA_DESFOCO);
}
static float scale(const RhRowGeometry *r,const RhCardAnim *c,int border,float dip) {
    return (1.0f+((border || r->type==FILEIRA_HEROI)?0.0f:0.06f)*c->focus)*dip;
}
float rh_expansion_extra(const RhRowGeometry *r,const RhCardAnim *c,int border,float dip) {
    return (r->height*(16.0f/9.0f)-r->width)*scale(r,c,border,dip)*c->open;
}
float rh_expansion_left(const RhRowGeometry *r,const RhCardAnim *cards,size_t n,int border,int focus_col,float dip) {
    float left=0;
    for(size_t i=1;i<n;i++) left+=0.5f*rh_expansion_extra(r,&cards[i],border,(int)i==focus_col?dip:1.0f);
    return left;
}
RhCardRect rh_expansion_rect(const RhRowGeometry *r,const RhCardAnim *c,float base_x,float card_y,int border,float dip,float *offset) {
    float esc=scale(r,c,border,dip),w=r->width*esc,h=r->height*esc;
    float extra=rh_expansion_extra(r,c,border,dip),push=*offset;
    w+=extra;*offset+=extra;
    float cx=base_x+r->width*0.5f+push+extra*0.5f+r->x_offset;
    float py=card_y+r->height*0.5f-h*0.5f;
    if(r->type==FILEIRA_DESTAQUE_QUADRADO && py<card_y) py=card_y;
    return (RhCardRect){cx-w*0.5f,py,w,h};
}
