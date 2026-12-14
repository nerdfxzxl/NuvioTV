#include "runtime/runtime.h"
#include "gesture.h"
#include "runtime/special_geometry.h"
#include "runtime/sidebar_legacy.h"
#include "runtime/hero_legacy.h"
#include "runtime/context_legacy.h"
#include <math.h>
#include <EGL/egl.h>
#include <SDL.h>
#include <assert.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static atomic_int decoded;
static RhServiceAction last;
static int actions;
static RhPixels art(void *user,uint64_t epoch,uint64_t revision,const char *key,int limit){
    (void)user;assert(epoch==7&&revision>=1&&revision<=5&&strlen(key)==64&&limit>=640);
    atomic_fetch_add(&decoded,1);
    unsigned char *p=malloc(16*16*4);assert(p);
    for(int i=0;i<256;i++){p[4*i]=0;p[4*i+1]=255;p[4*i+2]=0;p[4*i+3]=255;}
    return (RhPixels){p,16,16};
}
static void action(void *user,const RhServiceAction *a){(void)user;last=*a;actions++;}
static void publish_revision(RhRuntime *r,const char *fixture,int rev,uint32_t now){
    char path[4096];int len=snprintf(path,sizeof path,"%s.rev%d",fixture,rev);
    assert(len>0&&(size_t)len<sizeof path);
    FILE *f=fopen(path,"rb");assert(f&&!fseek(f,0,SEEK_END));
    long n=ftell(f);assert(n>0&&n<RH_WIRE_MAX);rewind(f);
    unsigned char *p=malloc((size_t)n);assert(p&&fread(p,1,(size_t)n,f)==(size_t)n);fclose(f);
    assert(rh_runtime_submit(r,p,(size_t)n));free(p);
    RhRuntimeFrame frame;
    assert(rh_runtime_frame(r,320,180,now,.016f,&frame)&&frame.epoch==7&&frame.revision==(uint64_t)rev);
}
static EGLContext create_context(EGLDisplay d,EGLConfig c,EGLSurface s){
    EGLint ca[]={EGL_CONTEXT_CLIENT_VERSION,2,EGL_NONE};
    EGLContext ctx=eglCreateContext(d,c,EGL_NO_CONTEXT,ca);
    assert(ctx!=EGL_NO_CONTEXT&&eglMakeCurrent(d,s,s,ctx));return ctx;
}
int main(int argc,char **argv){
    RhCardRect rank=rh_rank_rect((RhCardRect){300,100,200,300},200,260,100);
    assert(fabsf(rank.x-200)<.01f&&fabsf(rank.w-125)<.01f);
    assert(fabsf(rank.y-(400-162.5f*.8f))<.01f);
    RhCardRect ficha=rh_ficha_island((RhCardRect){200,100,540,300});
    assert(ficha.x==422&&ficha.y==112&&ficha.w==318&&ficha.h==276);
    RhHeroCopy copy=rh_hero_copy(974,90,1,1,0,168,72,22,54,1,0);
    assert(copy.action==902&&copy.synopsis==790&&copy.secondary==750&&copy.meta==708&&copy.logo==518);
    float ys[RH_TV_COUNT];assert(rh_tv_layout(63,ys)==608.f&&ys[0]==120&&ys[5]==199&&ys[4]==515);
    assert(rh_tv_move(63,0,1)==5&&rh_tv_move(63,5,1)==1&&rh_tv_move(63,0,-1)==0);
    assert(rh_tv_move(63|384,1,1)==RH_TV_GUIDE&&rh_tv_move(63|384,2,1)==RH_TV_STATS);
    RhCardRect opt=rh_ctx_rect((RhCardRect){400,200,200,300},1920,1080,420,400,30);
    assert(opt.x==630&&opt.y==150&&opt.w==420&&opt.h==400);
    RhCardRect info;assert(rh_ctx_info_rect((RhCardRect){400,200,200,300},1920,1080,&opt,&info));
    assert(info.x==400&&info.y==200&&info.w==200&&info.h==300&&opt.x==612);
    assert(!rh_ctx_info_rect((RhCardRect){10,100,200,300},600,1080,&opt,&info));
    assert(rh_style_index(11)==9&&!rh_style_visible(9)&&!rh_style_visible(10));
    assert(rh_dp_to_milli(126)==1000&&rh_milli_to_dp(1000)==126&&rh_dp_to_milli(340)==2698);
    assert(rh_style_max_dp(16)==340&&rh_style_max_dp(2)==260&&!rh_style_resizable(13));
    assert(argc==2);
    FILE *f=fopen(argv[1],"rb");assert(f&&!fseek(f,0,SEEK_END));
    long n=ftell(f);assert(n>0&&n<RH_WIRE_MAX);rewind(f);
    unsigned char *wire=malloc((size_t)n);assert(wire&&fread(wire,1,(size_t)n,f)==(size_t)n);fclose(f);
    EGLDisplay d=eglGetDisplay(EGL_DEFAULT_DISPLAY);assert(eglInitialize(d,NULL,NULL)&&eglBindAPI(EGL_OPENGL_ES_API));
    EGLint a[]={EGL_SURFACE_TYPE,EGL_PBUFFER_BIT,EGL_RENDERABLE_TYPE,EGL_OPENGL_ES2_BIT,EGL_RED_SIZE,8,EGL_GREEN_SIZE,8,EGL_BLUE_SIZE,8,EGL_ALPHA_SIZE,8,EGL_NONE};
    EGLConfig c;EGLint count;assert(eglChooseConfig(d,a,&c,1,&count)&&count);
    EGLint sa[]={EGL_WIDTH,320,EGL_HEIGHT,180,EGL_NONE};EGLSurface surface=eglCreatePbufferSurface(d,c,sa);assert(surface!=EGL_NO_SURFACE);
    EGLContext ctx=create_context(d,c,surface);assert(SDL_Init(0)==0);
    RhRenderConfig config={{1920,1080,198,1816,1,1,1,1,0,1,1,1},0,1,0,1};
    RhRuntime *r=rh_runtime_create(&config,(RhRuntimeCallbacks){art,action,NULL});assert(r);
    const char *font="/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf";
    const char *fonts[6]={font,font,font,font,font,font};
    assert(rh_runtime_attach(r,fonts,8*1024*1024,8*1024*1024));
    assert(rh_runtime_begin(r,7)&&rh_runtime_submit(r,wire,(size_t)n));
    RhRuntimeFrame frame;
    assert(rh_runtime_frame(r,320,180,100,.016f,&frame)&&frame.epoch==7&&frame.revision==1);
    int green=0;
    for(int i=0;i<1000&&!green;i++){
        assert(rh_runtime_frame(r,320,180,(uint32_t)(116+i*16),.016f,&frame));
        unsigned char p[4];glReadPixels(260,140,1,1,GL_RGBA,GL_UNSIGNED_BYTE,p);
        green=p[1]>p[0]+20;SDL_Delay(1);
    }
    assert(green&&atomic_load(&decoded)>0&&frame.draws>0&&frame.revision==0);
    int before=actions;
    rh_runtime_host_hold(r,1,1000);assert(rh_runtime_hold_progress(r,1299)==0);assert(fabsf(rh_runtime_hold_progress(r,1450)-.5f)<.01f);
    rh_runtime_host_hold(r,0,1450);assert(rh_runtime_hold_progress(r,1540)==0);
    rh_runtime_host_hold_kind(r,1,2000,0);assert(rh_runtime_hold_progress(r,2199)==0);assert(fabsf(rh_runtime_hold_progress(r,2450)-.5f)<.01f);rh_runtime_host_hold_kind(r,0,2450,0);
    assert(fabsf(rh_hero_focus_scale(1,1,0,0)-1)<.001f);
    assert(fabsf(rh_hero_focus_scale(1,1,400,0)-1.3f)<.001f);
    assert(rh_hero_focus_scale(1.3f,0,400,0)==1.f);
    assert(rh_runtime_key(r,RH_NAV_UP,1,0,0)==RH_HOME_MOVED);
    rh_runtime_clock_state(r,31,1);rh_runtime_clock_state(r,31,0);
    assert(rh_runtime_activate(r,1));
    assert(rh_runtime_key(r,RH_NAV_RIGHT,1,0,0)==RH_HOME_MOVED);
    assert(rh_runtime_activate(r,0)&&last.kind==RH_ACTION_HOST&&last.col==110);
    assert(rh_runtime_key(r,RH_NAV_DOWN,1,0,0)==RH_HOME_MOVED);
    assert(rh_runtime_key(r,RH_NAV_DOWN,1,0,0)==RH_HOME_MOVED);
    assert(rh_runtime_activate(r,0)); /* Edit shortcuts */
    assert(rh_runtime_activate(r,0)&&last.kind==RH_ACTION_HOST&&last.col==200);
    assert(rh_runtime_key(r,RH_NAV_BACK,1,0,0)==RH_HOME_MOVED);
    assert(rh_runtime_key(r,RH_NAV_BACK,1,0,0)==RH_HOME_MOVED);
    assert(rh_runtime_key(r,RH_NAV_LEFT,1,0,0)==RH_HOME_MOVED);
    assert(rh_runtime_frame(r,320,180,17000,.016f,&frame));
    /* Direct touch must advance the sidebar, not the hero or Home shelf. */
    rh_runtime_touch(r,0,RH_TOUCH_DOWN,1,.1f,.40f,17001);
    rh_runtime_touch(r,0,RH_TOUCH_MOVE,1,.1f,.25f,17080);
    rh_runtime_touch(r,0,RH_TOUCH_UP,1,.1f,.25f,17100);
    assert(rh_runtime_activate(r,0)&&last.kind==RH_ACTION_HOST&&last.col==101);
    before=actions;
    assert(rh_runtime_activate(r,0)&&actions==before+1&&last.kind==RH_ACTION_HERO&&last.epoch==7&&last.revision==1);
    assert(rh_runtime_activate(r,1)&&last.kind==RH_ACTION_TITLE_REFRESH&&last.row==-1);
    assert(rh_runtime_key(r,RH_NAV_DOWN,1,0,0)==RH_HOME_MOVED);
    assert(rh_runtime_activate(r,0)&&last.kind==RH_ACTION_TITLE_LIBRARY&&last.row==-1);
    /* Dialog focus loss cancels inputs, not the menu. Pending publication
     * must retain its focus and suppress duplicate updates. */
    rh_runtime_cancel_input(r);
    publish_revision(r,argv[1],2,18000);
    before=actions;assert(!rh_runtime_activate(r,0)&&actions==before);
    assert(rh_runtime_key(r,RH_NAV_DOWN,1,0,0)==RH_HOME_MOVED);
    before=actions;assert(!rh_runtime_activate(r,0)&&actions==before);
    publish_revision(r,argv[1],3,18016);
    assert(rh_runtime_activate(r,0)&&last.kind==RH_ACTION_TITLE_WATCHED&&last.row==-1&&last.revision==3);
    assert(rh_runtime_key(r,RH_NAV_BACK,1,0,0)==RH_HOME_MOVED);
    assert(rh_runtime_key(r,RH_NAV_DOWN,1,0,0)==RH_HOME_MOVED);
    assert(rh_runtime_activate(r,0)&&last.kind==RH_ACTION_CONTINUE);
    before=actions;assert(rh_runtime_activate(r,1)&&actions==before);
    assert(rh_runtime_frame(r,320,180,19000,.016f,&frame));
    assert(rh_runtime_key(r,RH_NAV_DOWN,1,0,0)==RH_HOME_MOVED);
    assert(rh_runtime_key(r,RH_NAV_DOWN,1,0,0)==RH_HOME_MOVED);
    assert(rh_runtime_activate(r,0)&&last.kind==RH_ACTION_CW_OPTION&&last.col==2);
    assert(rh_runtime_key(r,RH_NAV_DOWN,1,0,0)==RH_HOME_MOVED);
    assert(rh_runtime_activate(r,1));
    assert(rh_runtime_key(r,RH_NAV_DOWN,1,0,0)==RH_HOME_MOVED);
    assert(rh_runtime_key(r,RH_NAV_DOWN,1,0,0)==RH_HOME_MOVED);
    assert(rh_runtime_activate(r,0)); /* Row style */
    assert(rh_runtime_key(r,RH_NAV_DOWN,1,0,0)==RH_HOME_MOVED); /* Portrait */
    assert(rh_runtime_activate(r,1)); /* hold opens size */
    assert(rh_runtime_key(r,RH_NAV_RIGHT,1,0,0)==RH_HOME_MOVED);
    rh_runtime_key(r,RH_NAV_RIGHT,0,0,0);
    assert(rh_runtime_frame(r,320,180,19016,.016f,&frame));
    assert(rh_runtime_activate(r,0)&&last.kind==RH_ACTION_STYLE_APPLY&&last.col==11008);
    assert(rh_runtime_key(r,RH_NAV_BACK,1,0,0)==RH_HOME_MOVED);
    assert(rh_runtime_key(r,RH_NAV_BACK,1,0,0)==RH_HOME_MOVED);
    assert(rh_runtime_request(r,RH_ACTION_LOAD,2,-1)&&last.kind==RH_ACTION_LOAD);
    assert(!rh_runtime_request(r,RH_ACTION_OPEN,2,0));
    assert(rh_runtime_frame(r,320,180,20000,.016f,&frame)&&frame.draws>0);
    before=actions;
    rh_runtime_touch(r,1,RH_TOUCH_DOWN,1,.5f,.5f,20001);
    rh_runtime_cancel_input(r);
    rh_runtime_touch(r,1,RH_TOUCH_UP,1,.5f,.5f,20050);
    assert(actions==before);
    rh_runtime_top(r);rh_runtime_menu_mask(r,63|768);
    assert(rh_runtime_key(r,RH_NAV_UP,1,0,0)==RH_HOME_MOVED);
    assert(rh_runtime_key(r,RH_NAV_LEFT,1,0,0)==RH_HOME_MOVED);
    for(int i=0;i<3;i++)assert(rh_runtime_key(r,RH_NAV_DOWN,1,0,0)==RH_HOME_MOVED);
    assert(rh_runtime_activate(r,0)&&last.kind==RH_ACTION_HOST&&last.col==115);
    assert(rh_runtime_frame(r,320,180,20060,.016f,&frame));
    assert(rh_runtime_activate(r,0)&&last.kind==RH_ACTION_OPEN&&last.row==-3);
    assert(rh_runtime_frame(r,320,180,24000,.016f,&frame));
    assert(rh_runtime_clock_command(r,0));
    assert(rh_runtime_key(r,RH_NAV_DOWN,1,0,0)==RH_HOME_MOVED);
    assert(rh_runtime_key(r,RH_NAV_DOWN,1,0,0)==RH_HOME_MOVED);
    assert(rh_runtime_activate(r,0)&&last.kind==RH_ACTION_HOST&&last.col==118);
    /* Lose the original context and create an unrelated context before detaching.
     * Old object names may overlap; abandoning must not delete new context GL names. */
    assert(eglMakeCurrent(d,EGL_NO_SURFACE,EGL_NO_SURFACE,EGL_NO_CONTEXT));
    assert(eglDestroyContext(d,ctx));ctx=create_context(d,c,surface);
    GLuint sentinel;glGenTextures(1,&sentinel);glBindTexture(GL_TEXTURE_2D,sentinel);
    unsigned char pixel[4]={255,0,0,255};glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA,1,1,0,GL_RGBA,GL_UNSIGNED_BYTE,pixel);
    rh_runtime_detach(r,0);assert(glIsTexture(sentinel));glDeleteTextures(1,&sentinel);
    assert(rh_runtime_attach(r,fonts,8*1024*1024,8*1024*1024));
    assert(rh_runtime_frame(r,320,180,24016,.016f,&frame)&&frame.draws>0);
    /* Catalog posters: the selected title moves one column during a library
     * refresh. The menu must bind the same identity, not the old index. */
    rh_runtime_top(r);
    assert(rh_runtime_key(r,RH_NAV_DOWN,1,0,0)==RH_HOME_MOVED);
    assert(rh_runtime_key(r,RH_NAV_DOWN,1,0,0)==RH_HOME_MOVED);
    assert(rh_runtime_activate(r,1)&&last.kind==RH_ACTION_TITLE_REFRESH&&last.row==1&&last.col==0);
    assert(rh_runtime_activate(r,0)&&last.kind==RH_ACTION_TITLE_LIBRARY&&last.row==1&&last.col==0);
    rh_runtime_cancel_input(r);
    publish_revision(r,argv[1],4,25000);
    before=actions;assert(!rh_runtime_activate(r,0)&&actions==before);
    assert(rh_runtime_key(r,RH_NAV_DOWN,1,0,0)==RH_HOME_MOVED);
    before=actions;assert(!rh_runtime_activate(r,0)&&actions==before);
    publish_revision(r,argv[1],5,25016);
    assert(rh_runtime_activate(r,0)&&last.kind==RH_ACTION_TITLE_WATCHED&&last.row==1&&last.col==1&&last.revision==5);
    assert(rh_runtime_key(r,RH_NAV_UP,1,0,0)==RH_HOME_MOVED);
    assert(rh_runtime_activate(r,0)&&last.kind==RH_ACTION_TITLE_LIBRARY&&last.col==1);
    assert(rh_runtime_key(r,RH_NAV_BACK,1,0,0)==RH_HOME_MOVED);
    /* Enable both profile depth surfaces and render a lifted poster. */
    rh_runtime_depth(r,3,75,50,20);
    assert(rh_runtime_activate(r,1));
    assert(rh_runtime_frame(r,320,180,25200,.016f,&frame)&&frame.draws>0);
    assert(rh_runtime_key(r,RH_NAV_BACK,1,0,0)==RH_HOME_MOVED);
    rh_runtime_depth(r,0,0,0,0);
    /* Same renderer on a host page: preserve its framebuffer and emit route commands. */
    GLuint backdrop;glGenTextures(1,&backdrop);glBindTexture(GL_TEXTURE_2D,backdrop);
    unsigned char blue[4]={12,48,210,255};glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA,1,1,0,GL_RGBA,GL_UNSIGNED_BYTE,blue);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
    rh_runtime_sidebar_mode(r,4,backdrop);
    for(int i=0;i<60;i++)assert(rh_runtime_frame(r,320,180,26000+i*16,.016f,&frame));
    unsigned char screen_pixel[4];glReadPixels(300,90,1,1,GL_RGBA,GL_UNSIGNED_BYTE,screen_pixel);assert(screen_pixel[2]>180&&screen_pixel[0]<30);
    assert(rh_runtime_activate(r,0)&&last.kind==RH_ACTION_HOST&&last.col==104);
    rh_runtime_sidebar_mode(r,4,backdrop);
    assert(rh_runtime_key(r,RH_NAV_DOWN,1,0,0)==RH_HOME_MOVED);
    assert(rh_runtime_activate(r,0)&&last.kind==RH_ACTION_FOLDER&&last.row==-2&&last.col==0);
    rh_runtime_sidebar_mode(r,4,backdrop);
    assert(rh_runtime_key(r,RH_NAV_BACK,1,0,0)==RH_HOME_MOVED);
    for(int i=0;i<120;i++)assert(rh_runtime_frame(r,320,180,28000+i*16,.016f,&frame));
    assert(last.kind==RH_ACTION_HOST&&last.col==119);
    rh_runtime_sidebar_mode(r,20,backdrop);
    float pill[4]={0};
    for(int i=0;i<60;i++)assert(rh_runtime_frame(r,320,180,30000+i*16,.016f,&frame));
    assert(rh_runtime_sidebar_pill_bounds(r,pill)&&pill[0]>0&&pill[1]>0&&pill[2]>pill[3]);
    before=actions;assert(!rh_runtime_activate(r,0)&&actions==before);
    rh_runtime_sidebar_mode(r,-1,0);glDeleteTextures(1,&backdrop);
    assert(rh_runtime_begin(r,8)&&!rh_runtime_activate(r,0)&&!rh_runtime_submit(r,wire,(size_t)n));
    assert(rh_runtime_frame(r,320,180,20032,.016f,&frame)&&frame.draws==0);
    rh_runtime_destroy(r,1);free(wire);SDL_Quit();
    assert(eglMakeCurrent(d,EGL_NO_SURFACE,EGL_NO_SURFACE,EGL_NO_CONTEXT));eglDestroyContext(d,ctx);eglDestroySurface(d,surface);eglTerminate(d);
    puts("PASS native runtime real pixels, action callbacks, context replacement and profile revocation");return 0;
}
