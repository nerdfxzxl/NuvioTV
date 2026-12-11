#include "dynamic_geometry.h"
#include "layout.h"
#include "anim.h"
#include <math.h>
/* Adapted from pinned Legacy home.c: larguraDe/alturaDe, gapDe,
 * larguraFil/alturaFil, passoFil, dinRolagemCentrada, sobraDireitaFoco,
 * alvoScrollFil, alfaFileiraHome, empurraHero and dinHeroY.
 * Replace file globals and service getters with explicit input snapshots.
 * No Android objects, network, artwork decoding or rendering in this unit. */
static float util(const RhGeometry *g) { return fmaxf(120.0f,g->content_right-g->content_x); }
static float anc(const RhGeometry *g,float v) { return v*g->anchor_k; }
static float scale_focus(const RhGeometry *g,TipoFileira t) {
    if(t==FILEIRA_HEROI) return 0.0f;
    return g->focus_border ? 0.0f : 0.06f;
}
int rh_dynamic_measure(const RhGeometry *g,TipoFileira t,int pref,float size_factor,int stacked,RhRowGeometry *out) {
    if(!g || !out || !isfinite(size_factor) || size_factor<=0 || g->poster_k<=0 ||
       g->width<=0 || g->height<=0 || g->title_gap_factor<=0 || g->anchor_k<=0) return 0;
    float w=0,h=0,k=g->poster_k,offset=0,extra=0;
    switch(t) {
    case FILEIRA_POSTER: case FILEIRA_TOP10_NUM: case FILEIRA_LINHA_TEMPO:
        w=NV_CARD_W*k;h=NV_CARD_H*k;break;
    case FILEIRA_NORMAL:
        w=(g->landscape_posters?NV_CARD_LAND_W:NV_CARD_W)*k;
        h=(g->landscape_posters?NV_CARD_LAND_H:NV_CARD_H)*k;break;
    case FILEIRA_CONTINUE: w=NV_DESTAQUE_W*k;h=NV_DESTAQUE_H*k;break;
    case FILEIRA_DESTAQUE: w=NV_DIN_DEST_W*k;h=NV_DIN_DEST_H*k;break;
    case FILEIRA_FICHA: w=NV_FICHA_W*k;h=NV_CARD_H*k;break;
    case FILEIRA_PALCO: w=NV_CARD_W*k*NV_PALCO_ESC;h=NV_CARD_H*k*NV_PALCO_ESC;break;
    case FILEIRA_POSTER_GRANDE: w=NV_POSTER_G_W*k;h=NV_POSTER_G_H*k;break;
    case FILEIRA_HEROI_DIVIDIDO: {
        float panel=util(g)*NV_DIV_PAINEL_F;
        h=fminf(panel*9.0f/16.0f,(util(g)-panel-NV_DIV_VAO-2*NV_CARD_GAP)*0.5f);
        w=h*2.0f/3.0f;offset=panel+NV_DIV_VAO;break;
    }
    case FILEIRA_REDONDA: w=NV_REDONDA_D*k;h=NV_REDONDA_D*k;break;
    case FILEIRA_HEROI: w=util(g);h=w*NV_HEROI_ASPECT;break;
    case FILEIRA_LARGA: w=NV_DIN_LARGA_W*k;h=NV_DIN_LARGA_H*k;break;
    case FILEIRA_DESTAQUE_QUADRADO: w=NV_DESTAQUE_QUADRADO_W*k;h=NV_DESTAQUE_QUADRADO_H*k;break;
    case FILEIRA_COLECAO: w=480.0f*k;h=270.0f*k;break;
    case FILEIRA_SERVICO: w=360.0f*k;h=203.0f*k;break;
    case FILEIRA_TOP10: w=212.0f*k;h=320.0f*k;break;
    case FILEIRA_RETORNO: w=680.0f*k;h=178.0f*k;break;
    default: return 0; /* No invented geometry for unported synthetic rows. */
    }
    if(t==FILEIRA_TOP10_NUM) offset=NV_TOP10_NUM_FAIXA;
    if(stacked && t==FILEIRA_TOP10) w=680.0f;
    if(t!=FILEIRA_HEROI && t!=FILEIRA_HEROI_DIVIDIDO) {
        float e=size_factor*fil_tipo_fator(pref);
        w*=e;h*=e;
    }
    if(t==FILEIRA_LINHA_TEMPO) extra=NV_TEMPO_FAIXA_H;
    else if(t==FILEIRA_PALCO) extra=70.0f;
    else if(t==FILEIRA_HEROI_DIVIDIDO) extra=NV_DIV_META_H;
    if(t==FILEIRA_REDONDA || (g->poster_labels &&
       (t==FILEIRA_POSTER || (t==FILEIRA_NORMAL && !g->landscape_posters)))) extra+=NV_POSTER_COPY_H;
    float gap=NV_CARD_GAP*g->title_gap_factor;
    if(t==FILEIRA_HEROI_DIVIDIDO) gap=NV_CARD_GAP;
    else if(t==FILEIRA_DESTAQUE || t==FILEIRA_DESTAQUE_QUADRADO)
        gap=fmaxf(NV_CARD_GAP,NV_CARD_GAP_GRANDE*g->title_gap_factor);
    else if(t==FILEIRA_TOP10_NUM) gap+=offset;
    if(w<=0 || h<=0) return 0;
    *out=(RhRowGeometry){t,w,h,h+extra,gap,offset,(t==FILEIRA_PALCO?w*NV_PALCO_VIZ:w)+gap};
    return 1;
}
float rh_dynamic_center(const RhGeometry *g,const RhRowGeometry *rows,size_t count,size_t index) {
    if(!rows || index>=count) return 0;
    float total=0,off=0,gap=NV_DIN_FILEIRA_GAP*g->row_gap_factor;
    for(size_t i=0;i<count;i++) {
        float step=NV_LEGACY_ROW_HEAD_H+rows[i].total_height;
        total+=step+(i?gap:0);
        if(i<index) off+=step+gap;
    }
    TipoFileira t=rows[index].type;
    if(t==FILEIRA_HEROI || t==FILEIRA_HEROI_DIVIDIDO)
        return off+NV_DIN_TOPO_FIL-(t==FILEIRA_HEROI?98.0f:78.0f);
    float s=anc(g,NV_DIN_TOPO_FIL)+off+0.5f*(NV_LEGACY_ROW_HEAD_H+rows[index].total_height)
            -anc(g,NV_DIN_CENTRO_FIL);
    float max=anc(g,NV_DIN_TOPO_FIL)+total-(g->height-anc(g,NV_DIN_FOLGA_BASE));
    if(s>max) s=max;
    return fmaxf(0.0f,s);
}
float rh_dynamic_focus_overhang(const RhGeometry *g,const RhRowGeometry *r,float open) {
    float lw=r->width,esc=1.0f+scale_focus(g,r->type),w=lw*esc;
    if(open>0) w+=(r->height*esc*(16.0f/9.0f)-lw*esc)*open;
    return (w-lw*esc)*0.5f+w*0.5f-lw*0.5f+(g->focus_border?NV_ANEL_FOCO:0.0f);
}
float rh_dynamic_horizontal(const RhGeometry *g,const RhRowGeometry *r,int col,float current,float open,int last_view_all) {
    if(col<0) return current;
    float left=(float)col*r->step,right=left+r->width+r->x_offset;
    if(r->type==FILEIRA_PALCO) {
        right+=NV_PALCO_INFO_VAO+NV_PALCO_INFO_W;
        if(last_view_all) right+=r->width*NV_PALCO_VIZ+r->gap;
    }
    float margin=rh_dynamic_focus_overhang(g,r,open);
    if(col>0) margin-=0.5f*(rh_dynamic_focus_overhang(g,r,open)-rh_dynamic_focus_overhang(g,r,0));
    if(r->type==FILEIRA_HEROI_DIVIDIDO) return left+r->step;
    float target=current;
    if(right+margin-target>util(g)) target=right+margin-util(g);
    if(left-margin-target<0) target=left-margin;
    return fmaxf(0,target);
}
float rh_dynamic_fade(const RhRowGeometry *r,float y) {
    float half=0.5f*(NV_LEGACY_ROW_HEAD_H+r->total_height);
    float fade=anim_clamp((y+half)/half,0,1);
    float slice=anim_clamp((y+NV_LEGACY_ROW_HEAD_H+r->total_height)/480.0f,0,1);
    return fmaxf(fade,slice);
}
float rh_dynamic_hero_push(const RhGeometry *g) {
    return g->hero_enabled?fmaxf(0,g->height+16.0f-anc(g,NV_DIN_TOPO_FIL)):0;
}
float rh_dynamic_hero_y(const RhGeometry *g,float y) {
    return fminf(0,-(y+rh_dynamic_hero_push(g)));
}
float rh_dynamic_scroll_step(float *v,float current,float target,float dt,int reduced) {
    return anim_mola2_reduzida(v,current,target,dt,NV_MOLA2_SCROLL,reduced);
}
