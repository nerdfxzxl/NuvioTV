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
/* Extended context for the original Dynamic renderer. Stage/Split focus
 * temporarily uses Moderna geometry; saved layout remains Dynamic. */
typedef enum { RH_FOLDER_LANDSCAPE, RH_FOLDER_SQUARE, RH_FOLDER_POSTER } RhFolderShape;
typedef struct {
    int mobile, stage_split, social_style, social_invite;
    TipoFileira folder_style; /* FILEIRA_CATALOGOS = automatic folder shape */
    RhFolderShape folder_shape;
} RhGeometryVariant;
int rh_dynamic_measure_variant(const RhGeometry *g,const RhGeometryVariant *v,
    TipoFileira type,int preference,float size_factor,int stacked,RhRowGeometry *out);
int rh_dynamic_stage_split(int hero_focus,TipoFileira focused_type);
float rh_dynamic_variant_top(const RhGeometry *g,const RhGeometryVariant *v);
float rh_dynamic_variant_gap(const RhGeometry *g,const RhGeometryVariant *v);
float rh_dynamic_variant_scroll_y(const RhGeometry *g,const RhGeometryVariant *v,
    const RhRowGeometry *rows,size_t count,size_t index);
float rh_dynamic_variant_hero_push(const RhGeometry *g,const RhGeometryVariant *v);
/* AUTO must be resolved by catalogue policy first. */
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
