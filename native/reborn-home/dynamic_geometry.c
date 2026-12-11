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
int rh_dynamic_stage_split(int hero_focus,TipoFileira t) {
    return !hero_focus && (t==FILEIRA_PALCO || t==FILEIRA_HEROI_DIVIDIDO);
}
static int portrait(const RhGeometry *g,const RhGeometryVariant *v) {
    return v->mobile && g->height>g->width;
}
float rh_dynamic_variant_top(const RhGeometry *g,const RhGeometryVariant *v) {
    return anc(g,portrait(g,v)&&!g->hero_enabled?NV_DIN_TOPO_FIL:
        v->stage_split?NV_SHELF_TOP:NV_DIN_TOPO_FIL);
}
float rh_dynamic_variant_gap(const RhGeometry *g,const RhGeometryVariant *v) {
    return (v->stage_split?(g->landscape_posters?NV_FILEIRA_GAP_LAND:NV_FILEIRA_GAP):
        NV_DIN_FILEIRA_GAP)*g->row_gap_factor;
}
float rh_dynamic_variant_hero_push(const RhGeometry *g,const RhGeometryVariant *v) {
    if(!g->hero_enabled) return 0;
    if(!portrait(g,v)) return fmaxf(0,g->height+16.0f-rh_dynamic_variant_top(g,v));
    if(v->stage_split) return 620.0f-anc(g,NV_SHELF_TOP);
    return anc(g,620.0f)-anc(g,NV_DIN_TOPO_FIL);
}
int rh_dynamic_measure_variant(const RhGeometry *g,const RhGeometryVariant *v,TipoFileira row_type,int pref,float size_factor,int stacked,RhRowGeometry *out) {
    TipoFileira t=row_type;
    if(!g || !v || !out || !isfinite(size_factor) || size_factor<=0 || g->poster_k<=0 ||
       g->width<=0 || g->height<=0 || g->title_gap_factor<=0 || g->anchor_k<=0) return 0;
    float w=0,h=0,k=g->poster_k,offset=0,extra=0;
    float phone=portrait(g,v)?util(g)*0.28f/(NV_CARD_W*k):1.0f;
    if(row_type==FILEIRA_CATALOGOS) t=v->folder_style;
    switch(t) {
    case FILEIRA_POSTER: case FILEIRA_TOP10_NUM:
        w=NV_CARD_W*k*phone;h=NV_CARD_H*k*phone;break;
    case FILEIRA_LINHA_TEMPO: w=NV_CARD_W*k;h=NV_CARD_H*k;break;
    case FILEIRA_NORMAL:
        w=(g->landscape_posters?NV_CARD_LAND_W:NV_CARD_W)*k*phone;
        h=(g->landscape_posters?NV_CARD_LAND_H:NV_CARD_H)*k*phone;break;
    case FILEIRA_CONTINUE: w=NV_DESTAQUE_W*k;h=NV_DESTAQUE_H*k;break;
    case FILEIRA_DESTAQUE: w=(v->stage_split?NV_DESTAQUE_EDITORIAL_W:NV_DIN_DEST_W)*k;h=(v->stage_split?NV_DESTAQUE_EDITORIAL_H:NV_DIN_DEST_H)*k;break;
    case FILEIRA_FICHA: w=NV_FICHA_W*k;h=NV_CARD_H*k;break;
    case FILEIRA_PALCO: w=NV_CARD_W*k*NV_PALCO_ESC;h=NV_CARD_H*k*NV_PALCO_ESC;break;
    case FILEIRA_POSTER_GRANDE: w=NV_POSTER_G_W*k;h=NV_POSTER_G_H*k;break;
    case FILEIRA_HEROI_DIVIDIDO: {
        float panel=util(g)*NV_DIV_PAINEL_F;
        h=fminf(panel*9.0f/16.0f,(util(g)-panel-NV_DIV_VAO-2*NV_CARD_GAP)*0.5f);
        if(v->stage_split) h=fminf(h,g->height-rh_dynamic_variant_top(g,v)-NV_LEGACY_ROW_HEAD_H-NV_DIV_META_H-24.0f);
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
    case FILEIRA_SOCIAL:
        w=540.0f*k;
        if(v->social_style!=5 && v->social_invite) h=(NV_DESTAQUE_H+76.0f)*k;
        else {
            static const float heights[]={NV_DESTAQUE_H+76.0f,320.0f,410.0f,112.0f,376.0f,240.0f};
            int style=v->social_style;
            h=heights[style>=0&&style<6?style:5]*k;
        }
        break;
    case FILEIRA_CATALOGOS:
        if(v->folder_shape==RH_FOLDER_SQUARE) w=h=NV_CARD_H*k*phone;
        else if(v->folder_shape==RH_FOLDER_POSTER) {w=NV_CARD_W*k*phone;h=NV_CARD_H*k*phone;}
        else if(v->mobile) {w=NV_CARD_LAND_W*k*phone;h=NV_CARD_LAND_H*k*phone;}
        else {w=360.0f*k;h=203.0f*k;}
        break;
    default: return 0;
    }
    if(t==FILEIRA_TOP10_NUM) offset=NV_TOP10_NUM_FAIXA;
    if(stacked && t==FILEIRA_TOP10) w=680.0f;
    if(row_type!=FILEIRA_HEROI && row_type!=FILEIRA_HEROI_DIVIDIDO) {
        float factor=fil_tipo_fator(pref),e=size_factor*factor,wide=1.0f;
        float hmax=(g->height-rh_dynamic_variant_top(g,v)-NV_LEGACY_ROW_HEAD_H-24.0f)/
            (1.0f+scale_focus(g,t))-(g->focus_border?NV_ANEL_FOCO:0);
        if(v->stage_split && t==FILEIRA_DESTAQUE_QUADRADO && factor>1.0f){
            float cap=fmaxf(1,hmax/(NV_DESTAQUE_QUADRADO_H*k));
            if(factor<fil_tipo_fator(FIL_TIPO_DESTAQUE_QUADRADO_G)) cap=1+(cap-1)*0.5f;
            e=fminf(e,cap);
        }
        if(v->stage_split && t==FILEIRA_POSTER_GRANDE &&
            (row_type!=FILEIRA_CATALOGOS || factor>1)){
            float original=e;
            e=fminf(e,hmax/(NV_POSTER_G_H*k));
            if(factor>1 && !portrait(g,v) && e>0) wide=fminf(1.3f,original/e);
        }
        if(portrait(g,v)) e=fminf(e,0.9f*(util(g)-(row_type==FILEIRA_CATALOGOS?0:offset))/w);
        w*=e*wide;h*=e;
    }
    if(row_type==FILEIRA_LINHA_TEMPO) extra=NV_TEMPO_FAIXA_H;
    else if(row_type==FILEIRA_PALCO) extra=70.0f;
    else if(row_type==FILEIRA_HEROI_DIVIDIDO) extra=NV_DIV_META_H;
    if(row_type==FILEIRA_REDONDA || (g->poster_labels &&
       (row_type==FILEIRA_POSTER || (row_type==FILEIRA_NORMAL && !g->landscape_posters)))) extra+=NV_POSTER_COPY_H;
    float gap=NV_CARD_GAP*g->title_gap_factor;
    if(t==FILEIRA_HEROI_DIVIDIDO) gap=NV_CARD_GAP;
    else if(t==FILEIRA_DESTAQUE || t==FILEIRA_DESTAQUE_QUADRADO)
        gap=fmaxf(NV_CARD_GAP,NV_CARD_GAP_GRANDE*g->title_gap_factor);
    else if(t==FILEIRA_TOP10_NUM) gap+=offset;
    if(w<=0 || h<=0) return 0;
    if(row_type==FILEIRA_CATALOGOS) {gap-=offset;offset=0;}
    *out=(RhRowGeometry){row_type,w,h,h+extra,gap,offset,(row_type==FILEIRA_PALCO?w*NV_PALCO_VIZ:w)+gap};
    return 1;
}
int rh_dynamic_measure(const RhGeometry *g,TipoFileira t,int pref,float size_factor,int stacked,RhRowGeometry *out) {
    const RhGeometryVariant v={0,0,0,0,FILEIRA_CATALOGOS,RH_FOLDER_LANDSCAPE};
    return rh_dynamic_measure_variant(g,&v,t,pref,size_factor,stacked,out);
}
float rh_dynamic_variant_scroll_y(const RhGeometry *g,const RhGeometryVariant *v,
    const RhRowGeometry *rows,size_t count,size_t index) {
    if(!v->stage_split) return rh_dynamic_center(g,rows,count,index);
    if(!rows || index>=count) return 0;
    float y=0,gap=rh_dynamic_variant_gap(g,v);
    for(size_t i=0;i<index;i++) y+=NV_LEGACY_ROW_HEAD_H+rows[i].total_height+gap;
    return y;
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
