#ifndef RH_CONTEXT_LEGACY_H
#define RH_CONTEXT_LEGACY_H
#include "render_session.h"
#include <math.h>
/* Legacy src/ctxmenu.c:70-87,1422-1548, pinned 95576465. */
#define RH_CTX_W 420.f
#define RH_CTX_PAD 14.f
#define RH_CTX_RADIUS 32.f
#define RH_CTX_HEADER 75.f
#define RH_CTX_HEADER_COMPACT 44.f
#define RH_CTX_LINE 60.f
#define RH_CTX_GAP 4.f
#define RH_CTX_SIDE 30.f
#define RH_CTX_EDGE 48.f
static inline RhCardRect rh_ctx_rect(RhCardRect anchor,float sw,float sh,float w,float h,float gap){
    float edge=fminf(RH_CTX_EDGE,fminf(sw,sh)*.1f);
    w=fminf(w,sw-2*edge);h=fminf(h,sh-2*edge);
    float maxX=sw-edge-w,x=maxX;
    float right=anchor.x+anchor.w+gap,left=anchor.x-gap-w;
    if(right<=maxX)x=right;else if(left>=edge)x=left;
    float y=anchor.y+anchor.h*.5f-h*.5f;
    return (RhCardRect){fmaxf(edge,x),fmaxf(edge,fminf(sh-edge-h,y)),w,h};
}
/* Legacy ctxinfo.c ctxinfo_cartao_geo_w, adapted to variable logical bounds. */
static inline int rh_ctx_info_rect(RhCardRect anchor,float sw,float sh,RhCardRect *menu,RhCardRect *info){
    const float edge=48.f,gap=12.f;
    float w=fmaxf(500.f,anchor.w),h=fminf(sh-2*edge,fmaxf(anchor.h,420.f));
    if(h<300||w+gap+menu->w>sw-2*edge)return 0;
    float total=w+gap+menu->w,x;int dir;
    if(anchor.x+total<=sw-edge){x=anchor.x;dir=1;}
    else if(anchor.x+anchor.w-total>=edge){x=anchor.x+anchor.w-w;dir=-1;}
    else{
        dir=sw-edge-(anchor.x+anchor.w)>=anchor.x-edge;
        float gx=dir?anchor.x:anchor.x+anchor.w-total;
        gx=fmaxf(edge,fminf(sw-edge-total,gx));x=dir?gx:gx+menu->w+gap;
    }
    info->x=x;info->y=fmaxf(edge,fminf(sh-edge-h,anchor.y));info->w=w;info->h=h;
    menu->x=dir?x+w+gap:x-gap-menu->w;
    menu->y=fmaxf(edge,fminf(sh-edge-menu->h,info->y));
    return 1;
}
static const char *const rh_ctx_icons[10]={"d91648e473fde3e03ab89207d830adcf2daada47000000000000000000000000","4b9edf7df92529802392be48140baeff2742e910000000000000000000000000","5cb8354be8a31d5337badb6a694cccf7a7461ce0000000000000000000000000","d92df7f15abd4422b66856530b533b88e2bace9e000000000000000000000000","b7d6956b27001a240a39cd352059073f44327d78000000000000000000000000","64c83784a91abb4a4f1f721d37965a2467f78e54000000000000000000000000","a1849f849b5e7461b5656753cde43a5f08511799000000000000000000000000","2a94114a13959529abb19fd96350a5aa1f18a354000000000000000000000000","a99b2cbac6dc34ac724ef772407e68a5743e6e5d000000000000000000000000","3ad5817c3320e305ad2bf4cefca97e4552e34e95000000000000000000000000"};
/* Legacy ctxmenu.c 1556-1714, 2095-2133 and fileiras.c size policy. */
#define RH_EST_W 360.f
#define RH_EST_LINE 44.f
#define RH_EST_GAP 4.f
#define RH_EST_PAD 10.f
#define RH_EST_SIDE 18.f
#define RH_SIZE_MIN 72
#define RH_SIZE_DEFAULT 126
static const int rh_styles[18]={0,1,2,3,4,5,6,7,8,11,12,13,14,15,16,17,18,19};
static inline int rh_style_visible(int id){return id>=0&&id<FIL_TIPO_N&&id!=9&&id!=10;}
static inline int rh_style_index(int id){for(int i=0;i<18;i++)if(rh_styles[i]==id)return i;return 0;}
static inline int rh_style_resizable(int t){
    switch(t){case FIL_TIPO_CARTAZ:case FIL_TIPO_SERVICO:case FIL_TIPO_COLECAO:
    case FIL_TIPO_DESTAQUE:case FIL_TIPO_LARGA:case FIL_TIPO_DESTAQUE_QUADRADO:
    case FIL_TIPO_RANKING:case FIL_TIPO_LINHA_TEMPO:case FIL_TIPO_POSTER_GRANDE:
    case FIL_TIPO_POSTER_GRANDE_P:case FIL_TIPO_POSTER_GRANDE_G:return 1;default:return 0;}
}
static inline int rh_style_max_dp(int t){
    switch(t){
    case FIL_TIPO_CARTAZ:case FIL_TIPO_RANKING:case FIL_TIPO_LINHA_TEMPO:case FIL_TIPO_DESTAQUE_QUADRADO:return 300;
    case FIL_TIPO_POSTER_GRANDE:case FIL_TIPO_POSTER_GRANDE_P:case FIL_TIPO_POSTER_GRANDE_G:return 340;
    case FIL_TIPO_SERVICO:return 280;
    case FIL_TIPO_DESTAQUE:case FIL_TIPO_COLECAO:case FIL_TIPO_LARGA:return 260;
    default:return 200;}
}
static inline int rh_dp_to_milli(int dp){return (dp*1000+63)/126;}
static inline int rh_milli_to_dp(int milli){return (milli*126+500)/1000;}
static inline int rh_dp_clamp(int t,int dp){int max=rh_style_max_dp(t);return dp<RH_SIZE_MIN?RH_SIZE_MIN:dp>max?max:dp;}
#endif
