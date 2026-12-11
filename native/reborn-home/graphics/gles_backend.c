#include "gles_backend.h"
#include "shader_bank.h"
#include <math.h>
#include <stdio.h>
#include <string.h>
/* The original shader bank, shared quad and separate-alpha blending from
 * Legacy gfx.c. Explicit context lifetime; lazily link each primitive.
 * The Android surface and image cache are not owned by this unit. */
static GLuint compile(GLenum type,const char *src){
    GLuint sh=glCreateShader(type);if(!sh)return 0;
    glShaderSource(sh,1,&src,NULL);glCompileShader(sh);
    GLint ok=0;glGetShaderiv(sh,GL_COMPILE_STATUS,&ok);
    if(!ok){char log[2048]={0};glGetShaderInfoLog(sh,sizeof log,NULL,log);
        fprintf(stderr,"Legacy GLES shader: %s\n",log);glDeleteShader(sh);return 0;}
    return sh;
}
int rh_gl_supported(GfxModo m){
    switch(m){
    case GFX_CARD:case GFX_COR:case GFX_ANEL:case GFX_ESQUELETO:
    case GFX_FUNDO_DIN:case GFX_ARTE:case GFX_TEXTO:case GFX_MARCA:
    case GFX_HERO:case GFX_HERO_CHEIO:case GFX_VEU_BAIXO:case GFX_VEU_TOPO:
    case GFX_VEU_CARD:case GFX_BRILHO_TOPO:case GFX_AVATAR:case GFX_DISCO:case GFX_PLAY:return 1;
    default:return 0;
    }
}
static int prepare(RhGles *g,GfxModo m){
    RhGlProgram *p=&g->modes[m];if(p->program)return 1;
    char src[24000];if(!rh_fragment_source(m,src,sizeof src))return 0;
    GLuint fs=compile(GL_FRAGMENT_SHADER,src);if(!fs)return 0;
    GLuint prog=glCreateProgram();if(!prog){glDeleteShader(fs);return 0;}
    glAttachShader(prog,g->vertex);glAttachShader(prog,fs);
    glBindAttribLocation(prog,0,"aPos");glLinkProgram(prog);
    GLint ok=0;glGetProgramiv(prog,GL_LINK_STATUS,&ok);glDeleteShader(fs);
    if(!ok){char log[2048]={0};glGetProgramInfoLog(prog,sizeof log,NULL,log);
        fprintf(stderr,"Legacy GLES link %d: %s\n",m,log);glDeleteProgram(prog);return 0;}
    p->program=prog;
#define U(field,name) p->field=glGetUniformLocation(prog,name)
    U(rect,"uRect");U(screen,"uTela");U(sub,"uSub");U(rotation,"uGiro");
    U(margin,"uMargem");U(height,"uAlt");U(aspect,"uAspect");
    U(tex,"uTex");U(tex_aspect,"uTexAsp");U(color,"uCor");U(focus,"uFoco");
    U(par,"uPar");U(radius,"uRaio");U(border,"uBorda");U(reflex,"uReflexo");
    U(cover,"uForceCover");U(dither,"uDither");U(light,"uLeve");U(background,"uFundo");
    U(veil,"uVeu");U(weight,"uPeso");
#undef U
    return 1;
}
int rh_gl_init(RhGles *g){
    memset(g,0,sizeof *g);g->mode=-1;g->blend=-1;
    g->vertex=compile(GL_VERTEX_SHADER,rh_vertex_source());
    if(!g->vertex)return 0;
    static const GLfloat quad[]={0,0,1,0,0,1,1,1};
    glGenBuffers(1,&g->vbo);glBindBuffer(GL_ARRAY_BUFFER,g->vbo);
    glBufferData(GL_ARRAY_BUFFER,sizeof quad,quad,GL_STATIC_DRAW);
    if(!g->vbo||glGetError()!=GL_NO_ERROR){rh_gl_destroy(g);return 0;}
    return 1;
}
void rh_gl_destroy(RhGles *g){
    for(int i=0;i<GFX_NMODOS;i++)if(g->modes[i].program)glDeleteProgram(g->modes[i].program);
    if(g->vbo)glDeleteBuffers(1,&g->vbo);
    if(g->vertex)glDeleteShader(g->vertex);
    memset(g,0,sizeof *g);
}
void rh_gl_begin(RhGles *g,int w,int h,float lw,float lh){
    g->width=w;g->height=h;g->logical_w=lw;g->logical_h=lh;
    g->mode=-1;g->texture=0;g->blend=1;g->draws=g->program_changes=g->texture_binds=0;
    glViewport(0,0,w,h);glDisable(GL_SCISSOR_TEST);glDisable(GL_DEPTH_TEST);glDisable(GL_CULL_FACE);
    glBindBuffer(GL_ARRAY_BUFFER,g->vbo);glEnableVertexAttribArray(0);
    glVertexAttribPointer(0,2,GL_FLOAT,GL_FALSE,0,(const void *)0);
    glEnable(GL_BLEND);glBlendFuncSeparate(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA,GL_ONE,GL_ONE_MINUS_SRC_ALPHA);
    glActiveTexture(GL_TEXTURE0);glBindTexture(GL_TEXTURE_2D,0);
}
void rh_gl_clip(RhGles *g,float x,float y,float w,float h){
    float sx=g->width/g->logical_w,sy=g->height/g->logical_h;
    int l=(int)floorf(x*sx),r=(int)ceilf((x+w)*sx);
    int b=(int)floorf(g->height-(y+h)*sy),t=(int)ceilf(g->height-y*sy);
    if(l<0)l=0;
    if(b<0)b=0;
    if(r>g->width)r=g->width;
    if(t>g->height)t=g->height;
    glEnable(GL_SCISSOR_TEST);glScissor(l,b,r>l?r-l:0,t>b?t-b:0);
}
void rh_gl_unclip(void){glDisable(GL_SCISSOR_TEST);}
void rh_gl_forget_texture(RhGles *g){if(g)g->texture=~(GLuint)0;}
int rh_gl_draw(RhGles *g,const RhGlDraw *d){
    if(!g||!d||!g->vbo||!rh_gl_supported(d->mode)||!(d->w>0&&d->h>0&&g->logical_w>0&&g->logical_h>0))return 0;
    if(!prepare(g,d->mode))return 0;
    RhGlProgram *p=&g->modes[d->mode];
    if(g->mode!=(int)d->mode){
        glUseProgram(p->program);g->mode=d->mode;g->program_changes++;
        glUniform2f(p->screen,g->logical_w,g->logical_h);
        glUniform4f(p->sub,0,0,1,1);glUniform4f(p->rotation,1,0,0,0);glUniform1i(p->tex,0);
    }
    float radius=fmaxf(0,fminf(d->radius,fminf(d->w,d->h)*.5f))/d->h;
    float alt=d->h*g->height/g->logical_h,margin=0;
    if(rh_shader_sdf(d->mode)){if(radius>0)margin=g->logical_h/g->height;else alt=8192;}
#define F(field,v) if(p->field>=0)glUniform1f(p->field,(v))
    glUniform4f(p->rect,d->x,d->y,d->w,d->h);
    F(margin,margin);F(height,alt);F(aspect,d->w/d->h);F(tex_aspect,d->texture_aspect);
    F(focus,d->focus);F(radius,radius);F(border,d->border);F(reflex,d->reflex);
    F(cover,d->cover);F(dither,d->dither);F(light,d->light);
#undef F
    if(p->color>=0)glUniform4fv(p->color,1,d->color);
    if(p->par>=0)glUniform2fv(p->par,1,d->par);
    if(p->background>=0)glUniform3fv(p->background,1,d->background);
    if(p->veil>=0)glUniform4f(p->veil,0,0,0,0);
    if(p->weight>=0&&d->par[0]<0)glUniform3f(p->weight,-d->par[0],d->par[1],radius);
    if(d->texture!=g->texture){glBindTexture(GL_TEXTURE_2D,d->texture);g->texture=d->texture;g->texture_binds++;}
    int blend=!d->opaque;
    if(blend!=g->blend){if(blend)glEnable(GL_BLEND);else glDisable(GL_BLEND);g->blend=blend;}
    glDrawArrays(GL_TRIANGLE_STRIP,0,4);g->draws++;return 1;
}
