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
/* Approved focus transition: 400ms soft overshoot, stable across title changes. */
static inline float rh_hero_focus_scale(float from,int focus,float ms,int reduced){
    float t=fmaxf(0,fminf(1,ms/400.f)),u=t-1;
    float k=reduced?1:1+1.35f*u*u*u+.35f*u*u;
    return from+((focus?1.30f:1.f)-from)*k;
}
#define RH_HERO_DESLIZA_MS 520.f
static const char *const rh_hero_arrows[2]={"598fd4db21e021d3035cbe00484562896d9bea15000000000000000000000000","5b41353a795a966f8e5cbd42e5ba20b1b5fca967000000000000000000000000"};
#endif
