#ifndef RH_SPECIAL_GEOMETRY_H
#define RH_SPECIAL_GEOMETRY_H
#include "layout.h"
#include "render_session.h"
#include <math.h>
/* Geometry adapted from pinned Legacy home.c desenhaNumeral and desenhaFicha. */
static inline RhCardRect rh_rank_rect(RhCardRect poster,float w,float h,float gap){
    float k=w>0?fmaxf(0,fminf(1,gap/((1-NV_TOP10_NUM_SOB)*w))):0;
    w*=k;h*=k;
    return (RhCardRect){poster.x+w*NV_TOP10_NUM_SOB-w,poster.y+poster.h-h*NV_TOP10_NUM_BASE,w,h};
}
static inline RhCardRect rh_ficha_island(RhCardRect card){
    float poster=card.h*2.f/3.f;
    return (RhCardRect){card.x+poster+NV_FICHA_VAO,card.y+NV_FICHA_ILHA_DY,card.w-poster-NV_FICHA_VAO,card.h-2*NV_FICHA_ILHA_DY};
}
#endif
