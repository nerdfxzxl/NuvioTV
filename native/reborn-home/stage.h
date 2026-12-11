#ifndef RH_STAGE_H
#define RH_STAGE_H
#include "dynamic_geometry.h"
#include <stdint.h>
typedef struct {
    int ready,target,previous;
    uint32_t since;
    float from,position,scroll_from,scroll_target,scroll,text;
} RhStage;
float rh_stage_displacement(float width,float delta);
void rh_stage_card(const RhRowGeometry *r,float position,int col,float base_x,float *center,float *scale);
float rh_stage_extent(const RhRowGeometry *r,float position,int count);
int rh_stage_nearest(const RhRowGeometry *r,float position,int count,float x);
float rh_stage_progress(uint32_t ms,int reduced);
void rh_stage_step(RhStage *s,const RhGeometry *g,const RhRowGeometry *r,int target,
    int last_view_all,uint32_t now,int reduced);
#endif
