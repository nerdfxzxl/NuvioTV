#ifndef RH_EXPANSION_H
#define RH_EXPANSION_H
#include "dynamic_geometry.h"
#include <stdint.h>
#include <stddef.h>
/* Caller owns a stable identity-mapped array of visible card states. */
typedef struct { float open, start, focus; } RhCardAnim;
typedef struct { uint32_t since; int row,col; } RhExpansion;
void rh_expansion_reset(RhExpansion *state);
int rh_expansion_allowed(TipoFileira type,int landscape,int portrait,int enabled);
/* Legacy selects landscape artwork for the entire expandable row, not by instantaneous rectangle aspect. */
int rh_expansion_art_wide(TipoFileira type,int landscape,int portrait,int enabled,float base_w,float base_h);
void rh_expansion_retarget(RhExpansion *state,RhCardAnim *cards,size_t count,int row,int col,uint32_t now);
void rh_expansion_step(const RhExpansion *state,RhCardAnim *card,int row,int col,int focused,uint32_t now,float dt,int instant);
float rh_expansion_extra(const RhRowGeometry *row,const RhCardAnim *card,int border,float ok_dip);
float rh_expansion_left(const RhRowGeometry *row,const RhCardAnim *cards,size_t count,int border,int focus_col,float ok_dip);
typedef struct { float x,y,w,h; } RhCardRect;
/* neighbor_offset starts at -rh_expansion_left, advances once per card. */
RhCardRect rh_expansion_rect(const RhRowGeometry *row,const RhCardAnim *card,float base_x,float card_y,int border,float ok_dip,float *neighbor_offset);
#endif
