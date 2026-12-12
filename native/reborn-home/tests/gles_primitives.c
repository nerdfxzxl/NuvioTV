#include "graphics/gles_backend.h"
#include "graphics/shader_bank.h"
#include <EGL/egl.h>
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static void pixel(int x,int y,unsigned char p[4]){glReadPixels(x,y,1,1,GL_RGBA,GL_UNSIGNED_BYTE,p);}
int main(void){
    char source[24000];for(int m=0;m<GFX_NMODOS;m++)assert(rh_fragment_source((GfxModo)m,source,sizeof source)>0);
    assert(!rh_fragment_source(GFX_CARD,source,8));
    EGLDisplay display=eglGetDisplay(EGL_DEFAULT_DISPLAY);assert(display!=EGL_NO_DISPLAY);
    assert(eglInitialize(display,NULL,NULL));assert(eglBindAPI(EGL_OPENGL_ES_API));
    EGLint attr[]={EGL_SURFACE_TYPE,EGL_PBUFFER_BIT,EGL_RENDERABLE_TYPE,EGL_OPENGL_ES2_BIT,EGL_RED_SIZE,8,EGL_GREEN_SIZE,8,EGL_BLUE_SIZE,8,EGL_ALPHA_SIZE,8,EGL_NONE};
    EGLConfig config;EGLint count;assert(eglChooseConfig(display,attr,&config,1,&count)&&count);
    EGLint surface_attr[]={EGL_WIDTH,128,EGL_HEIGHT,128,EGL_NONE};
    EGLSurface surface=eglCreatePbufferSurface(display,config,surface_attr);assert(surface!=EGL_NO_SURFACE);
    EGLint context_attr[]={EGL_CONTEXT_CLIENT_VERSION,2,EGL_NONE};
    EGLContext ctx=eglCreateContext(display,config,EGL_NO_CONTEXT,context_attr);assert(ctx!=EGL_NO_CONTEXT);
    assert(eglMakeCurrent(display,surface,surface,ctx));
    RhGles gl;assert(rh_gl_init(&gl));rh_gl_begin(&gl,128,128,128,128);
    glClearColor(0,0,0,1);glClear(GL_COLOR_BUFFER_BIT);
    RhGlDraw d={0};d.mode=GFX_COR;d.x=16;d.y=16;d.w=96;d.h=96;d.radius=20;d.color[0]=1;d.color[3]=1;
    assert(rh_gl_draw(&gl,&d));unsigned char p[4];pixel(64,64,p);assert(p[0]>245&&p[1]<5&&p[3]>250);
    pixel(16,111,p);assert(p[0]<15&&p[3]>250);
    d.mode=GFX_COR;d.radius=0;d.color[0]=0;d.color[2]=1;d.color[3]=.5f;
    assert(rh_gl_draw(&gl,&d));pixel(64,64,p);assert(p[0]>115&&p[0]<140&&p[2]>115&&p[2]<140&&p[3]>250);
    assert(gl.program_changes==1);
    rh_gl_push_clip(&gl,0,0,64,128);rh_gl_push_clip(&gl,48,32,64,64);
    GLint sc[4];glGetIntegerv(GL_SCISSOR_BOX,sc);assert(sc[0]==48&&sc[1]==32&&sc[2]==16&&sc[3]==64);
    rh_gl_pop_clip(&gl);glGetIntegerv(GL_SCISSOR_BOX,sc);assert(glIsEnabled(GL_SCISSOR_TEST)&&sc[0]==0&&sc[2]==64);
    rh_gl_pop_clip(&gl);assert(!glIsEnabled(GL_SCISSOR_TEST));
    d.mode=GFX_FUNDO_DIN;d.x=d.y=0;d.w=d.h=128;d.color[0]=.5f;d.color[1]=.5f;d.color[2]=.5f;d.color[3]=1;d.focus=.25f;
    assert(rh_gl_draw(&gl,&d));pixel(64,120,p);int top=p[0];pixel(64,8,p);assert(top>100&&p[0]<50);
    GLuint tex;glGenTextures(1,&tex);glBindTexture(GL_TEXTURE_2D,tex);
    const unsigned char green[]={0,255,0,255};
    glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA,1,1,0,GL_RGBA,GL_UNSIGNED_BYTE,green);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
    rh_gl_begin(&gl,128,128,128,128);
    d=(RhGlDraw){0};d.mode=GFX_CARD;d.texture=tex;d.x=16;d.y=16;d.w=d.h=96;d.radius=10;d.texture_aspect=1;
    d.color[0]=d.color[1]=d.color[2]=d.color[3]=1;
    rh_gl_clip(&gl,0,0,64,128);assert(rh_gl_draw(&gl,&d));rh_gl_unclip();
    pixel(32,64,p);assert(p[1]>=200&&p[1]<=208&&p[0]<10);
    d.focus=1;rh_gl_clip(&gl,0,0,64,128);assert(rh_gl_draw(&gl,&d));rh_gl_unclip();
    pixel(32,64,p);assert(p[1]>240&&p[0]<10);
    pixel(96,64,p);assert(p[1]<160);
    for(int m=0;m<GFX_NMODOS;m++)if(rh_gl_supported((GfxModo)m)){d.mode=(GfxModo)m;assert(rh_gl_draw(&gl,&d));}
    assert(glGetError()==GL_NO_ERROR);
    glClearColor(1,0,0,1);glClear(GL_COLOR_BUFFER_BIT);
    d=(RhGlDraw){0};d.mode=GFX_COR;d.x=64;d.w=64;d.h=128;d.color[2]=d.color[3]=1;
    assert(rh_gl_draw(&gl,&d));
    assert(rh_gl_glass(&gl,32,40,64,48,18,.20f,1,1,1));
    pixel(64,64,p);assert(p[0]>15&&p[2]>15&&p[3]>245);
    assert(gl.glass_passes==3&&gl.glass_captures==1);
    GLuint scratch=gl.glass_scene;
    rh_gl_clip(&gl,32,40,64,48);assert(rh_gl_glass(&gl,32,40,64,48,18,.20f,1,1,1));
    assert(glIsEnabled(GL_SCISSOR_TEST)&&gl.glass_scene==scratch&&gl.glass_passes==6);
    GLint viewport[4];glGetIntegerv(GL_VIEWPORT,viewport);assert(viewport[2]==128&&viewport[3]==128);
    rh_gl_unclip();
    assert(glGetError()==GL_NO_ERROR);
    for(int frame=0;frame<3;frame++){
        rh_gl_begin(&gl,128,128,128,128);glClearColor(0,0,0,1);glClear(GL_COLOR_BUFFER_BIT);rh_gl_track_black_scene(&gl);
        d=(RhGlDraw){0};d.mode=GFX_COR;d.w=d.h=128;d.color[frame==2?2:0]=1;d.color[3]=1;
        assert(rh_gl_draw(&gl,&d));assert(rh_gl_glass(&gl,32,40,64,48,18,.20f,1,1,1));
        assert(frame==1?gl.glass_reuses==1&&gl.glass_passes==0:gl.glass_captures==1&&gl.glass_passes==3);
    }
    /* Two capture points in a stable scene must both survive the next frame. */
    for(int i=0;i<2;i++){
        rh_gl_begin(&gl,320,180,320,180);glClearColor(0,0,0,1);glClear(GL_COLOR_BUFFER_BIT);rh_gl_track_black_scene(&gl);
        assert(rh_gl_glass(&gl,12,12,80,40,10,.6f,1,1,1));
        assert(rh_gl_glass(&gl,120,12,80,40,10,.6f,1,1,1));
        if(i==1)assert(gl.glass_reuses==2&&gl.glass_captures==0);
    }
    RhGles gov={0};gov.glass_frosted=1;gov.glass_area=300000;
    for(int i=0;i<600;i++)rh_gl_govern_glass(&gov,30,16.666);
    assert(gov.gov_trial&&gov.gov_degraded);
    gov.glass_frosted=0;gov.glass_flat=1;
    for(int i=0;i<150;i++)rh_gl_govern_glass(&gov,18,16.666);
    assert(gov.gov_done&&gov.gov_degraded&&!gov.gov_trial);
    RhGles slow={0};slow.glass_frosted=1;
    for(int i=0;i<600;i++)rh_gl_govern_glass(&slow,30,16.666);
    slow.glass_frosted=0;slow.glass_flat=1;
    for(int i=0;i<150;i++)rh_gl_govern_glass(&slow,29,16.666);
    assert(slow.gov_done&&!slow.gov_degraded);
    glDeleteTextures(1,&tex);rh_gl_destroy(&gl);
    eglMakeCurrent(display,EGL_NO_SURFACE,EGL_NO_SURFACE,EGL_NO_CONTEXT);
    eglDestroyContext(display,ctx);eglDestroySurface(display,surface);eglTerminate(display);
    puts("PASS original shader bank, real GLES2 SDF, alpha, gradient, texture and clipping");
    return 0;
}
