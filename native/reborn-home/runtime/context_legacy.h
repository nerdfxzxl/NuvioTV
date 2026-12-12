#ifndef RH_CONTEXT_LEGACY_H
#define RH_CONTEXT_LEGACY_H
#include "render_session.h"
#include <math.h>
/* Legacy src/ctxmenu.c:70-87,1422-1548, pinned 95576465. */
#define RH_CTX_W 420.f
#define RH_CTX_PAD 14.f
#define RH_CTX_RADIUS 32.f
#define RH_CTX_HEADER 75.f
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
static const char *const rh_ctx_icons[7]={"d91648e473fde3e03ab89207d830adcf2daada47000000000000000000000000","4b9edf7df92529802392be48140baeff2742e910000000000000000000000000","5cb8354be8a31d5337badb6a694cccf7a7461ce0000000000000000000000000","d92df7f15abd4422b66856530b533b88e2bace9e000000000000000000000000","b7d6956b27001a240a39cd352059073f44327d78000000000000000000000000","64c83784a91abb4a4f1f721d37965a2467f78e54000000000000000000000000","a1849f849b5e7461b5656753cde43a5f08511799000000000000000000000000"};
#endif
