#ifndef RH_GLES_BACKEND_H
#define RH_GLES_BACKEND_H
#include <GLES2/gl2.h>
#include "shader_modes.h"
typedef struct {
    GLuint program;
    GLint rect,screen,sub,rotation,margin,height,aspect,tex,tex_aspect,color,focus,par,radius,
        border,reflex,cover,dither,light,background,veil,weight;
} RhGlProgram;
typedef struct {
    RhGlProgram modes[GFX_NMODOS];
    GLuint vertex,vbo,texture;
    int mode,blend,width,height;
    float logical_w,logical_h;
    unsigned draws,program_changes,texture_binds;
} RhGles;
typedef struct {
    GfxModo mode;
    GLuint texture;
    float x,y,w,h,radius,texture_aspect,color[4],focus,par[2],border,reflex,cover,dither,light,background[3];
    int opaque;
} RhGlDraw;
/* Current context owned by the caller. Destroy before context teardown.
 * This primitive backend supports the modes listed by rh_gl_supported;
 * other original shader strings are retained for subsequent integration. */
int rh_gl_supported(GfxModo mode);
int rh_gl_init(RhGles *g);
void rh_gl_destroy(RhGles *g);
void rh_gl_begin(RhGles *g,int width,int height,float logical_w,float logical_h);
void rh_gl_clip(RhGles *g,float x,float y,float w,float h);
void rh_gl_unclip(void);
/* Upload/delete outside the drawing backend invalidates the cached binding. */
void rh_gl_forget_texture(RhGles *g);
int rh_gl_draw(RhGles *g,const RhGlDraw *d);
#endif
