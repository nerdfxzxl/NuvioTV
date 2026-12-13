#ifndef RH_HERO_LEGACY_H
#define RH_HERO_LEGACY_H
#include <math.h>
#include "layout.h"
/* Pinned Legacy home.c heroCopyLayout (4432-4460), heroBaseCopia
 * (4957-4961), desenhaPontosHero (4505-4543), 520ms slide (579).
 * Default info/logo scale; Android catalog lacks secondary social data. */
typedef struct {float logo,logoHeight,action,caption,friends,meta,secondary,synopsis;} RhHeroCopy;
static inline RhHeroCopy rh_hero_copy(float base,float hSin,int hasMeta,int hasSec,
    float captionH,float logoH,float btnH,float btnGap,float minTop,float slot,float friendsH){
    RhHeroCopy p;
    float s=slot<0?0:slot>1?1:slot;
    float slotH=btnH+btnGap,gap=NV_HERO_COPY_LINHA;
    p.synopsis=base-slotH*s-hSin;
    p.action=p.synopsis+hSin+btnGap;
    p.secondary=p.synopsis-(hasSec?(hSin>0?gap:0)+NV_LD_HERO_SEC:0);
    p.meta=p.secondary-(hasMeta?((hasSec||hSin>0)?gap:0)+NV_LD_HERO_META:0);
    p.friends=p.meta-(friendsH>0?gap+friendsH:0);
    p.caption=p.friends-(captionH>0?gap+captionH:0);
    float bottom=p.caption-btnGap,bottomCheio=bottom-slotH*(1-s);
    p.logoHeight=fminf(logoH,fmaxf(48,bottomCheio-minTop));p.logo=bottom-p.logoHeight;
    return p;
}
/* The approved HTML prototype's CSS cubic-bezier curves, inverted in time. */
static inline float rh_hero_ease(float t,float x1,float y1,float x2,float y2){
    if(t<=0)return 0;
    if(t>=1)return 1;
    float lo=0,hi=1;
    for(int i=0;i<16;i++){
        float u=(lo+hi)*.5f,v=1-u;
        float x=3*v*v*u*x1+3*v*u*u*x2+u*u*u;
        if(x<t)lo=u;else hi=u;
    }
    float u=(lo+hi)*.5f,v=1-u;
    return 3*v*v*u*y1+3*v*u*u*y2+u*u*u;
}
/* Approved focus transition: 400ms soft overshoot, stable across title changes. */
static inline float rh_hero_focus_scale(float from,int focus,float ms,int reduced){
    float target=focus?1.30f:1.f;
    if(reduced||ms>=400.f)return target;
    float k=rh_hero_ease(ms/400.f,.18f,.78f,.28f,1.22f);
    return from+(target-from)*k;
}
#define RH_HERO_DESLIZA_MS 520.f
static const char *const rh_hero_arrows[2]={"598fd4db21e021d3035cbe00484562896d9bea15000000000000000000000000","5b41353a795a966f8e5cbd42e5ba20b1b5fca967000000000000000000000000"};
#endif
