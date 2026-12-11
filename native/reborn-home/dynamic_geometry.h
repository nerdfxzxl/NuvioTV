#ifndef RH_DYNAMIC_GEOMETRY_H
#define RH_DYNAMIC_GEOMETRY_H
#include "row_style.h"
#include <stddef.h>
/* Inputs are renderer settings, not a second settings service. TV/landscape
 * Dynamic geometry; the renderer owner supplies its resolved safe viewport. */
typedef struct {
    float width, height, content_x, content_right;
    float poster_k, title_gap_factor, row_gap_factor, anchor_k;
    int landscape_posters, poster_labels, focus_border, hero_enabled;
} RhGeometry;
typedef struct {
    TipoFileira type;
    float width, height, total_height, gap, x_offset, step;
} RhRowGeometry;
/* AUTO must be resolved by catalogue policy first. Synthetic/collection
 * shapes and Stage/Split temporary Moderna layout are separate follow-ups. */
int rh_dynamic_measure(const RhGeometry *g, TipoFileira type, int preference,
                       float size_factor, int stacked, RhRowGeometry *out);
float rh_dynamic_center(const RhGeometry *g,const RhRowGeometry *rows,size_t count,size_t index);
float rh_dynamic_horizontal(const RhGeometry *g,const RhRowGeometry *row,int col,
                            float current,float open,int last_view_all);
float rh_dynamic_focus_overhang(const RhGeometry *g,const RhRowGeometry *row,float open);
float rh_dynamic_fade(const RhRowGeometry *row,float y);
float rh_dynamic_hero_push(const RhGeometry *g);
float rh_dynamic_hero_y(const RhGeometry *g,float scroll_y);
float rh_dynamic_scroll_step(float *velocity,float current,float target,float dt,int reduced);
#endif
