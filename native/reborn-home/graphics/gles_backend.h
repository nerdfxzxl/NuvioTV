#ifndef RH_GLES_BACKEND_H
#define RH_GLES_BACKEND_H
#include <GLES2/gl2.h>
#include <stdint.h>
#include "shader_modes.h"
typedef struct {
    GLuint program;
    GLint rect,screen,sub,rotation,margin,height,aspect,tex,tex_aspect,color,focus,par,radius,
        border,reflex,cover,dither,light,background,veil,weight;
    GLint glass_v0,glass_v1,glass_uv,glass_top,glass_bottom,glass_rim,glass_rim_light,glass_edge,glass_direction,glass_spec,glass_density,glass_sample,glass_noise,glass_noise_scale;
} RhGlProgram;
#define RH_GLASS_SLOTS 6
typedef struct { GLuint texture,fbo; uint64_t hash; float region[4]; unsigned used; int valid; } RhGlassSlot;
typedef struct {
    RhGlProgram modes[GFX_NMODOS];
    GLuint vertex,vbo,texture,glass_scene,glass_noise;
    int glass_w,glass_h,glass_bw,glass_bh,glass_failed;
    GLuint glass_blur_program,glass_tex[4],glass_fbo[4];
    GLint glass_rect,glass_sampler,glass_offset;
    unsigned glass_passes,glass_captures,glass_reuses;
    uint64_t scene_hash,texture_epoch;
    int scene_tracked;
    int clip_depth,clip_overflow;
    int clip_bounds[8][4];
    unsigned glass_frame;
    RhGlassSlot glass_slots[RH_GLASS_SLOTS];
    unsigned glass_frosted,glass_flat;
    double glass_area,gov_sum,gov_base;
    int gov_n,gov_slow,gov_consecutive,gov_degraded,gov_trial,gov_done,gov_sig,gov_base_sig,gov_changed;
    GLuint video_program;int video_failed;
    int mode,blend,width,height;
    float logical_w,logical_h;
    unsigned draws,program_changes,texture_binds;
} RhGles;
typedef struct {
    GfxModo mode;
    GLuint texture;
    float x,y,w,h,radius,texture_aspect,color[4],focus,par[2],border,reflex,cover,dither,light,background[3];
    int opaque;
    int glass_bar;float glass_tint;
} RhGlDraw;
/* Current context owned by the caller. Destroy before context teardown.
 * This primitive backend supports the modes listed by rh_gl_supported;
 * other original shader strings are retained for subsequent integration. */
void rh_gl_govern_glass(RhGles *g,double frame_ms,double target_ms);
int rh_gl_supported(GfxModo mode);
int rh_gl_init(RhGles *g);
void rh_gl_destroy(RhGles *g);
void rh_gl_begin(RhGles *g,int width,int height,float logical_w,float logical_h);
/* Opt in only immediately after a known black clear and before scene draws. */
void rh_gl_track_black_scene(RhGles *g);
void rh_gl_clip(RhGles *g,float x,float y,float w,float h);
void rh_gl_unclip(void);
/* Intersect nested local clips with the parent, restoring it on pop. */
void rh_gl_push_clip(RhGles *g,float x,float y,float w,float h);
void rh_gl_pop_clip(RhGles *g);
/* Upload/delete outside the drawing backend invalidates the cached binding. */
void rh_gl_forget_texture(RhGles *g);
int rh_gl_draw(RhGles *g,const RhGlDraw *d);
/* Capture only the visible panel plus its blur/refraction margin. The original
 * glass shader samples the captured framebuffer, never a poster stand-in. */
int rh_gl_glass(RhGles *g,float x,float y,float w,float h,float radius,float tint,float alpha,int bar,int frost);
int rh_gl_video(RhGles *g,GLuint texture,const float matrix[16],float aspect,float x,float y,float w,float h,float radius,float alpha);
#endif
