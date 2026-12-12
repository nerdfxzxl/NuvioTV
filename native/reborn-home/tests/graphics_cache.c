#include "graphics/art_cache.h"
#include "graphics/text_cache.h"
#include <EGL/egl.h>
#include <SDL.h>
#include <SDL_ttf.h>
#include <assert.h>
#include <stdlib.h>
#include <stdio.h>
#include <stdatomic.h>
static atomic_int calls,parallel_entered,retry_calls;
static RhPixels decode(void *user,const char *key,int limit){
    (void)user;(void)key;atomic_fetch_add(&calls,1);
    int w=limit>640?64:32,h=w;unsigned char *p=malloc((size_t)w*h*4);
    assert(p);
    for(int i=0;i<w*h;i++){p[i*4]=0;p[i*4+1]=255;p[i*4+2]=0;p[i*4+3]=255;}
    return (RhPixels){p,w,h};
}
static RhPixels concurrent_decode(void *user,const char *key,int limit){
    atomic_fetch_add(&parallel_entered,1);
    for(int i=0;i<1000&&atomic_load(&parallel_entered)<2;i++)SDL_Delay(1);
    assert(atomic_load(&parallel_entered)>=2);
    return decode(user,key,limit);
}
static RhPixels retry_decode(void *user,const char *key,int limit){
    if(atomic_fetch_add(&retry_calls,1)<3)return (RhPixels){0};
    return decode(user,key,limit);
}
int main(void){
    EGLDisplay display=eglGetDisplay(EGL_DEFAULT_DISPLAY);assert(eglInitialize(display,NULL,NULL));
    assert(eglBindAPI(EGL_OPENGL_ES_API));EGLConfig cfg;EGLint n;
    EGLint a[]={EGL_SURFACE_TYPE,EGL_PBUFFER_BIT,EGL_RENDERABLE_TYPE,EGL_OPENGL_ES2_BIT,EGL_RED_SIZE,8,EGL_GREEN_SIZE,8,EGL_BLUE_SIZE,8,EGL_ALPHA_SIZE,8,EGL_NONE};
    assert(eglChooseConfig(display,a,&cfg,1,&n)&&n);
    EGLint sa[]={EGL_WIDTH,256,EGL_HEIGHT,128,EGL_NONE},ca[]={EGL_CONTEXT_CLIENT_VERSION,2,EGL_NONE};
    EGLSurface surface=eglCreatePbufferSurface(display,cfg,sa);
    EGLContext ctx=eglCreateContext(display,cfg,EGL_NO_CONTEXT,ca);
    assert(eglMakeCurrent(display,surface,surface,ctx));
    assert(SDL_Init(0)==0&&TTF_Init()==0);
    RhGles gl;assert(rh_gl_init(&gl));rh_gl_begin(&gl,256,128,256,128);
    RhArtCache *art=rh_art_create(&gl,65536,65536,decode,NULL);assert(art);
    RhArtTexture t={0};
    for(int i=0;i<1000&&!t.tex;i++){rh_art_begin(art,(uint64_t)i);t=rh_art_request(art,"poster",0,1);rh_art_pump(art,128);SDL_Delay(1);}
    assert(t.tex&&t.w==32&&atomic_load(&calls)==1&&rh_art_gpu_bytes(art)==4096);
    for(int i=0;i<100;i++){rh_art_begin(art,900+i);assert(rh_art_request(art,"poster",0,1).tex==t.tex);}
    assert(atomic_load(&calls)==1);
    GLuint old=t.tex;
    for(int i=0;i<1000&&t.w!=64;i++){rh_art_begin(art,1000+i);t=rh_art_request(art,"poster",1,2);assert(t.tex);rh_art_pump(art,512);SDL_Delay(1);}
    assert(t.w==64&&t.tex!=old&&atomic_load(&calls)==2&&rh_art_gpu_bytes(art)==16384);
    /* Both visible requests must enter decode together; this test cannot
     * pass with the former single-worker queue. */
    RhArtCache *parallel=rh_art_create(&gl,1024*1024,24u*1024u*1024u,concurrent_decode,NULL);assert(parallel);
    RhArtTexture left={0},right={0};
    for(int i=0;i<2000&&(!left.tex||!right.tex);i++){
        rh_art_begin(parallel,2000+i);
        left=rh_art_request(parallel,"left",0,1);
        right=rh_art_request(parallel,"right",0,1);
        rh_art_pump(parallel,65536);SDL_Delay(1);
    }
    assert(left.tex&&right.tex&&atomic_load(&parallel_entered)==2);
    rh_art_destroy(parallel);
    /* Recover after the third failure rather than permanent UINT64_MAX.
     * Advance logical time without sleeping for the full backoff. */
    RhArtCache *retry=rh_art_create(&gl,1024*1024,1024*1024,retry_decode,NULL);assert(retry);
    RhArtTexture recovered={0};
    for(int i=0;i<2000&&!recovered.tex;i++){
        rh_art_begin(retry,(uint64_t)i*61000);
        recovered=rh_art_request(retry,"recover",0,3);
        rh_art_pump(retry,65536);SDL_Delay(1);
    }
    assert(recovered.tex&&atomic_load(&retry_calls)==4);
    rh_art_destroy(retry);
    const char *font="/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf";const char *paths[6]={font,font,font,font,font,font};
    RhTextCache *text=rh_text_create(&gl,paths,4*1024*1024);assert(text);
    rh_text_begin(text);RhTextLine one=rh_text_line(text,TXT_ROW_TITULO,"Reborn",1,0xffffff);
    assert(one.tex&&one.pw>0&&one.ph>0);
    RhTextLine same=rh_text_line(text,TXT_ROW_TITULO,"Reborn",1,0xffffff);
    assert(same.tex==one.tex&&rh_text_rasterized(text)==1);
    RhTextLine two=rh_text_line(text,TXT_ROW_TITULO,"Reborn",2,0xffffff);
    assert(two.tex&&two.tex!=one.tex&&two.pw>one.pw&&rh_text_rasterized(text)==2);
    glClearColor(0,0,0,1);glClear(GL_COLOR_BUFFER_BIT);
    assert(rh_text_draw(text,one,0,0,1));
    unsigned char pixels[256*128*4];glReadPixels(0,0,256,128,GL_RGBA,GL_UNSIGNED_BYTE,pixels);
    int bright=0;for(int i=0;i<256*128;i++)if(pixels[i*4]>150)bright++;
    assert(bright>10&&glGetError()==GL_NO_ERROR);
    rh_text_destroy(text);rh_art_destroy(art);rh_gl_destroy(&gl);TTF_Quit();SDL_Quit();
    eglMakeCurrent(display,EGL_NO_SURFACE,EGL_NO_SURFACE,EGL_NO_CONTEXT);
    eglDestroyContext(display,ctx);eglDestroySurface(display,surface);eglTerminate(display);
    puts("PASS asynchronous artwork decode, striped upload, promotion, real SDL_ttf raster and text reuse");return 0;
}
