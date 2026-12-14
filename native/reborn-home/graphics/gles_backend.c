#include "gles_backend.h"
#include "shader_bank.h"
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#ifdef __ANDROID__
#include <GLES2/gl2ext.h>
#endif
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
    case GFX_HERO:case GFX_HERO_CHEIO:case GFX_VITRINE:case GFX_VEU_BAIXO:case GFX_VEU_TOPO:
    case GFX_VEU_CARD:case GFX_BRILHO_TOPO:case GFX_AVATAR:case GFX_DISCO:case GFX_PLAY:
    case GFX_VIDRO:return 1;
    default:return 0;
    }
}
static int prepare(RhGles *g,GfxModo m){
    RhGlProgram *p=&g->modes[m];if(p->program)return 1;
    char src[26000];if(!rh_fragment_source(m,src,sizeof src))return 0;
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
    if(m==GFX_VIDRO){
        U(glass_v0,"uV0");U(glass_v1,"uV1");U(glass_uv,"uUvPx");
        U(glass_top,"uScrT");U(glass_bottom,"uScrB");U(glass_rim,"uAro");
        U(glass_rim_light,"uAroLuz");U(glass_edge,"uLuzBorda");U(glass_direction,"uLuzDir");
        U(glass_spec,"uEspec");U(glass_density,"uDens");U(glass_sample,"uAmostra");
        U(glass_noise,"uRuido");U(glass_noise_scale,"uRuidoEsc");
    }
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
    if(g->video_program)glDeleteProgram(g->video_program);
    if(g->glass_scene)glDeleteTextures(1,&g->glass_scene);
    glDeleteTextures(4,g->glass_tex);glDeleteFramebuffers(4,g->glass_fbo);
    for(int i=0;i<RH_GLASS_SLOTS;i++){glDeleteTextures(1,&g->glass_slots[i].texture);glDeleteFramebuffers(1,&g->glass_slots[i].fbo);}
    if(g->glass_blur_program)glDeleteProgram(g->glass_blur_program);
    if(g->glass_noise)glDeleteTextures(1,&g->glass_noise);
    if(g->vertex)glDeleteShader(g->vertex);
    memset(g,0,sizeof *g);
}
void rh_gl_begin(RhGles *g,int w,int h,float lw,float lh){
    g->width=w;g->height=h;g->logical_w=lw;g->logical_h=lh;
    g->mode=-1;g->texture=0;g->blend=1;g->draws=g->program_changes=g->texture_binds=0;
    g->glass_passes=g->glass_captures=g->glass_reuses=0;g->scene_tracked=0;g->glass_frame++;
    g->glass_frosted=g->glass_flat=0;g->glass_area=0;g->clip_depth=g->clip_overflow=0;
    glViewport(0,0,w,h);glDisable(GL_SCISSOR_TEST);glDisable(GL_DEPTH_TEST);glDisable(GL_CULL_FACE);
    glBindBuffer(GL_ARRAY_BUFFER,g->vbo);glEnableVertexAttribArray(0);
    glVertexAttribPointer(0,2,GL_FLOAT,GL_FALSE,0,(const void *)0);
    glEnable(GL_BLEND);glBlendFuncSeparate(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA,GL_ONE,GL_ONE_MINUS_SRC_ALPHA);
    glActiveTexture(GL_TEXTURE0);glBindTexture(GL_TEXTURE_2D,0);
}
static uint64_t scene_mix(uint64_t h,const void *p,size_t n){
    const unsigned char *b=p;for(size_t i=0;i<n;i++){h^=b[i];h*=UINT64_C(1099511628211);}return h;
}
void rh_gl_track_black_scene(RhGles *g){
    g->scene_tracked=1;g->scene_hash=UINT64_C(1469598103934665603);
    g->scene_hash=scene_mix(g->scene_hash,&g->width,sizeof g->width);
    g->scene_hash=scene_mix(g->scene_hash,&g->height,sizeof g->height);
    g->scene_hash=scene_mix(g->scene_hash,&g->logical_w,sizeof g->logical_w);
    g->scene_hash=scene_mix(g->scene_hash,&g->logical_h,sizeof g->logical_h);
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
    if(g->scene_tracked){int box[4]={l,b,r,t};g->scene_hash=scene_mix(g->scene_hash,box,sizeof box);}
}
void rh_gl_unclip(void){glDisable(GL_SCISSOR_TEST);}
static void clip_bounds(RhGles *g,const int b[4]){
    glEnable(GL_SCISSOR_TEST);glScissor(b[0],b[1],b[2]>b[0]?b[2]-b[0]:0,b[3]>b[1]?b[3]-b[1]:0);
    if(g->scene_tracked)g->scene_hash=scene_mix(g->scene_hash,b,4*sizeof(int));
}
void rh_gl_push_clip(RhGles *g,float x,float y,float w,float h){
    if(g->clip_depth>=8){g->clip_overflow++;return;}
    float sx=g->width/g->logical_w,sy=g->height/g->logical_h;
    int b[4]={(int)floorf(x*sx),(int)floorf(g->height-(y+h)*sy),(int)ceilf((x+w)*sx),(int)ceilf(g->height-y*sy)};
    int full[4]={0,0,g->width,g->height};const int *parent=g->clip_depth?g->clip_bounds[g->clip_depth-1]:full;
    for(int i=0;i<4;i++)b[i]=i<2?(b[i]>parent[i]?b[i]:parent[i]):(b[i]<parent[i]?b[i]:parent[i]);
    memcpy(g->clip_bounds[g->clip_depth++],b,sizeof b);clip_bounds(g,b);
}
void rh_gl_pop_clip(RhGles *g){
    if(g->clip_overflow){g->clip_overflow--;return;}
    if(g->clip_depth>0)g->clip_depth--;
    if(g->clip_depth)clip_bounds(g,g->clip_bounds[g->clip_depth-1]);
    else glDisable(GL_SCISSOR_TEST);
}
void rh_gl_forget_texture(RhGles *g){if(g){g->texture=~(GLuint)0;g->texture_epoch++;for(int i=0;i<RH_GLASS_SLOTS;i++)g->glass_slots[i].valid=0;}}
/* Pinned Legacy gfx.c vidHash32/vidRuidoPreparar. */
#define RH_VID_NOISE_N 256
static unsigned glass_hash32(unsigned x){
    x^=x>>16;x*=0x7FEB352Du;x^=x>>15;x*=0x846CA68Bu;x^=x>>16;return x;
}
static int glass_noise(RhGles *g){
    if(g->glass_noise)return 1;
    unsigned char *tile=malloc(RH_VID_NOISE_N*RH_VID_NOISE_N*4);
    if(!tile)return 0;
    for(unsigned i=0;i<RH_VID_NOISE_N*RH_VID_NOISE_N;i++){
        unsigned a=glass_hash32(i^0x9E3779B9u)>>24,b=glass_hash32(i^0x85EBCA6Bu)>>24;
        tile[4*i]=tile[4*i+1]=tile[4*i+2]=(unsigned char)((a+b+1)/2);tile[4*i+3]=255;
    }
    glGenTextures(1,&g->glass_noise);glActiveTexture(GL_TEXTURE3);glBindTexture(GL_TEXTURE_2D,g->glass_noise);
    glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA,RH_VID_NOISE_N,RH_VID_NOISE_N,0,GL_RGBA,GL_UNSIGNED_BYTE,tile);
    free(tile);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_REPEAT);
    glActiveTexture(GL_TEXTURE0);
    return g->glass_noise!=0;
}
static void glass_uniforms(RhGles *g,RhGlProgram *p,const RhGlDraw *d,float radius){
    float sx=g->width/g->logical_w,sy=g->height/g->logical_h;
    float hw=d->w*sx*.5f,hh=d->h*sy*.5f,rp=fminf(fminf(hw,hh),radius*d->h*sy);
    int bar=d->glass_bar,source=d->texture!=0;
    float bevel=fmaxf(1,fminf(hh,(bar?12.f:28.f)*sy));
    glUniform4f(p->glass_v0,hw,hh,rp,bevel);
    glUniform4f(p->glass_v1,(bar?24.f:38.f)*sy,bar?.6f:0,fmaxf(sy,1),source?1:0);
    glUniform2f(p->glass_uv,1.f/g->width,-1.f/g->height);
    float tint=fmaxf(0,fminf(1,d->glass_tint));
    /* Reborn clear glass: retain more backdrop, stronger directional rim,
     * neutral smoke rather than black scrim. Same blur passes and shader. */
    if(bar){
        glUniform4f(p->glass_top,.25f,.27f,.30f,.22f*tint);
        glUniform4f(p->glass_bottom,.13f,.15f,.18f,.32f*tint);
    }else{
        glUniform4f(p->glass_top,.22f,.24f,.27f,source?.25f*tint:.62f*tint);
        glUniform4f(p->glass_bottom,.12f,.14f,.17f,source?.35f*tint:.80f*tint);
    }
    glUniform4f(p->glass_rim,1,1,1,.23f);
    glUniform4f(p->glass_rim_light,1,1,1,.46f);
    glUniform4f(p->glass_edge,1,1,1,.25f);
    glUniform3f(p->glass_direction,-.35f,-.94f,0);
    glUniform4f(p->glass_spec,-.7071f,-.7071f,3,bar?.40f:.72f);
    glUniform4f(p->glass_density,.25f,.40f,.50f,1.f);
    glUniform4f(p->glass_sample,(d->x+d->w*.5f)/g->logical_w,1-(d->y+d->h*.5f)/g->logical_h,d->w*.25f/g->logical_w,d->h*.25f/g->logical_h);
    glUniform1i(p->glass_noise,3);glUniform2f(p->glass_noise_scale,g->width/(float)RH_VID_NOISE_N,g->height/(float)RH_VID_NOISE_N);
    glActiveTexture(GL_TEXTURE3);glBindTexture(GL_TEXTURE_2D,g->glass_noise);glActiveTexture(GL_TEXTURE0);
}
int rh_gl_draw(RhGles *g,const RhGlDraw *d){
    if(!g||!d||!g->vbo||!rh_gl_supported(d->mode)||!(d->w>0&&d->h>0&&g->logical_w>0&&g->logical_h>0))return 0;
    if(!prepare(g,d->mode))return 0;
    if(d->mode==GFX_VIDRO&&!glass_noise(g))return 0;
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
    if(d->mode==GFX_VIDRO)glass_uniforms(g,p,d,radius);
    if(d->texture!=g->texture){glBindTexture(GL_TEXTURE_2D,d->texture);g->texture=d->texture;g->texture_binds++;}
    int blend=!d->opaque;
    if(blend!=g->blend){if(blend)glEnable(GL_BLEND);else glDisable(GL_BLEND);g->blend=blend;}
    glDrawArrays(GL_TRIANGLE_STRIP,0,4);g->draws++;
    if(g->scene_tracked){
        /* Hash semantic draw fields, not struct padding. Include actual clipping. */
        g->scene_hash=scene_mix(g->scene_hash,&d->mode,sizeof d->mode);
        if(d->mode==GFX_VIDRO&&d->texture){
            /* The pixels are a function of the draw prefix and region; slot identity is not content. */
            const unsigned frosted=1;g->scene_hash=scene_mix(g->scene_hash,&frosted,sizeof frosted);
        }else g->scene_hash=scene_mix(g->scene_hash,&d->texture,sizeof d->texture);
        float vals[]={d->x,d->y,d->w,d->h,d->radius,d->texture_aspect,d->color[0],d->color[1],d->color[2],d->color[3],d->focus,d->par[0],d->par[1],d->border,d->reflex,d->cover,d->dither,d->light,d->background[0],d->background[1],d->background[2],d->glass_tint};
        int flags[]={d->opaque,d->glass_bar,glIsEnabled(GL_SCISSOR_TEST)};
        g->scene_hash=scene_mix(g->scene_hash,vals,sizeof vals);g->scene_hash=scene_mix(g->scene_hash,flags,sizeof flags);
    }
    return 1;
}

/* Legacy gfx.c VID_VS, VID_FS, vidAlvo, vidCapturar:
 * actual screen-region capture, capped half-resolution target, box
 * reduction and two quarter-resolution Kawase passes (.35/.75).
 * Full-screen UVs keep GFX_VIDRO unchanged. Android owns the EGL target;
 * preserve framebuffer, viewport, scissor and blend across the passes.
 * Retain scratch allocations until surface resize/context destruction. */
static const char *RH_VID_VS=
    "attribute vec2 aPos;uniform highp vec4 uR;varying highp vec2 vC;"
    "void main(){vC=mix(uR.xy,uR.zw,aPos);gl_Position=vec4(vC*2.0-1.0,0.0,1.0);}";
static const char *RH_VID_FS=
    "precision mediump float;varying highp vec2 vC;uniform sampler2D uT;uniform highp vec2 uO;"
    "void main(){vec4 c=texture2D(uT,vC+vec2(uO.x,uO.y));"
    "c+=texture2D(uT,vC+vec2(-uO.x,uO.y));"
    "c+=texture2D(uT,vC+vec2(uO.x,-uO.y));"
    "c+=texture2D(uT,vC+vec2(-uO.x,-uO.y));gl_FragColor=c*.25;}";
static GLuint glass_tex(int w,int h,GLenum fmt){
    GLuint t=0;glGenTextures(1,&t);glBindTexture(GL_TEXTURE_2D,t);
    glTexImage2D(GL_TEXTURE_2D,0,fmt,w,h,0,fmt,GL_UNSIGNED_BYTE,NULL);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
    return t;
}
static int glass_target(GLuint *t,GLuint *f,int w,int h){
    const GLenum formats[]={GL_RGB,GL_RGBA};
    for(int i=0;i<2;i++){
        *t=glass_tex(w,h,formats[i]);glGenFramebuffers(1,f);glBindFramebuffer(GL_FRAMEBUFFER,*f);
        glFramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,*t,0);
        if(*t&&*f&&glCheckFramebufferStatus(GL_FRAMEBUFFER)==GL_FRAMEBUFFER_COMPLETE&&glGetError()==GL_NO_ERROR)return 1;
        glDeleteFramebuffers(1,f);glDeleteTextures(1,t);*f=*t=0;
        for(int n=0;n<8&&glGetError()!=GL_NO_ERROR;n++){}
    }
    return 0;
}
static void glass_release_targets(RhGles *g){
    for(int i=0;i<RH_GLASS_SLOTS;i++){glDeleteTextures(1,&g->glass_slots[i].texture);glDeleteFramebuffers(1,&g->glass_slots[i].fbo);g->glass_slots[i]=(RhGlassSlot){0};}
    glDeleteTextures(1,&g->glass_scene);g->glass_scene=0;
    glDeleteTextures(4,g->glass_tex);glDeleteFramebuffers(4,g->glass_fbo);
    memset(g->glass_tex,0,sizeof g->glass_tex);memset(g->glass_fbo,0,sizeof g->glass_fbo);
}
static int glass_prepare(RhGles *g){
    if(g->glass_w!=g->width||g->glass_h!=g->height){
        glass_release_targets(g);g->glass_failed=0;g->glass_w=g->width;g->glass_h=g->height;
    }
    if(g->glass_failed)return 0;
    if(g->glass_scene)return 1;
    if(!g->glass_blur_program){
        GLuint v=compile(GL_VERTEX_SHADER,RH_VID_VS),f=compile(GL_FRAGMENT_SHADER,RH_VID_FS);
        if(!v||!f){if(v)glDeleteShader(v);if(f)glDeleteShader(f);g->glass_failed=1;return 0;}
        GLuint prog=glCreateProgram();glAttachShader(prog,v);glAttachShader(prog,f);glBindAttribLocation(prog,0,"aPos");glLinkProgram(prog);
        GLint ok=0;glGetProgramiv(prog,GL_LINK_STATUS,&ok);glDeleteShader(v);glDeleteShader(f);
        if(!ok){glDeleteProgram(prog);g->glass_failed=1;return 0;}
        g->glass_blur_program=prog;g->glass_rect=glGetUniformLocation(prog,"uR");
        g->glass_sampler=glGetUniformLocation(prog,"uT");g->glass_offset=glGetUniformLocation(prog,"uO");
    }
    GLint max=0;glGetIntegerv(GL_MAX_TEXTURE_SIZE,&max);
    if(g->width>max||g->height>max){g->glass_failed=1;return 0;}
    g->glass_bw=(int)fminf(960,fmaxf(2,g->width/2));g->glass_bh=(int)fminf(540,fmaxf(2,g->height/2));
    g->glass_scene=glass_tex(g->width,g->height,GL_RGB);
    int ok=g->glass_scene!=0&&glGetError()==GL_NO_ERROR;
    for(int i=0;i<4&&ok;i++)ok=glass_target(&g->glass_tex[i],&g->glass_fbo[i],
        i==0?g->glass_bw:g->glass_bw/2,i==0?g->glass_bh:g->glass_bh/2);
    if(!ok){glass_release_targets(g);g->glass_failed=1;return 0;}
    return 1;
}
static void glass_pass(RhGles *g,GLuint src,GLuint dst,int w,int h,const float uv[4],float ox,float oy){
    glBindFramebuffer(GL_FRAMEBUFFER,dst);glViewport(0,0,w,h);
    glUniform4fv(g->glass_rect,1,uv);glUniform2f(g->glass_offset,ox,oy);
    glBindTexture(GL_TEXTURE_2D,src);glDrawArrays(GL_TRIANGLE_STRIP,0,4);
    g->glass_passes++;
}
static GLuint glass_capture(RhGles *g,float x,float y,float w,float h){
    float region[4]={x,y,w,h};
    uint64_t key=scene_mix(g->scene_hash,&g->texture_epoch,sizeof g->texture_epoch);
    int slot=0;
    if(g->scene_tracked&&g->glass_w==g->width&&g->glass_h==g->height){
        for(int i=0;i<RH_GLASS_SLOTS;i++){
            RhGlassSlot *s=&g->glass_slots[i];
            if(s->valid&&s->hash==key&&!memcmp(region,s->region,sizeof region)){
                s->used=g->glass_frame;g->glass_reuses++;return s->texture;
            }
            if(!s->valid|| (g->glass_slots[slot].valid&&g->glass_frame-s->used>g->glass_frame-g->glass_slots[slot].used))slot=i;
        }
    }
    GLint fbo=0,vp[4];glGetIntegerv(GL_FRAMEBUFFER_BINDING,&fbo);glGetIntegerv(GL_VIEWPORT,vp);
    GLboolean scissor=glIsEnabled(GL_SCISSOR_TEST),blend=glIsEnabled(GL_BLEND);
    glActiveTexture(GL_TEXTURE0);GLuint result=0;
    if(glass_prepare(g)){
        int qw=g->glass_bw/2,qh=g->glass_bh/2;
        RhGlassSlot *s=&g->glass_slots[slot];s->valid=0;
        int allocated=s->texture||glass_target(&s->texture,&s->fbo,qw,qh);
        GLuint dst=allocated?s->fbo:g->glass_fbo[3];
        /* VID_ALCANCE=68 logical units and 4 extra quarter-texels. */
        float uv[4]={fmaxf(0,(x-68)/g->logical_w-4.f/qw),
            fmaxf(0,1-(y+h+68)/g->logical_h-4.f/qh),
            fminf(1,(x+w+68)/g->logical_w+4.f/qw),
            fminf(1,1-(y-68)/g->logical_h+4.f/qh)};
        int l=(int)floorf(uv[0]*g->width),b=(int)floorf(uv[1]*g->height);
        int rr=(int)ceilf(uv[2]*g->width),tt=(int)ceilf(uv[3]*g->height);
        if(rr>l&&tt>b){
            glBindFramebuffer(GL_FRAMEBUFFER,(GLuint)fbo);glBindTexture(GL_TEXTURE_2D,g->glass_scene);
            glCopyTexSubImage2D(GL_TEXTURE_2D,0,l,b,l,b,rr-l,tt-b);
            glDisable(GL_SCISSOR_TEST);glDisable(GL_BLEND);glUseProgram(g->glass_blur_program);glUniform1i(g->glass_sampler,0);
            if(g->width>2*g->glass_bw||g->height>2*g->glass_bh){
                float ox=fmaxf(0,g->width/(float)g->glass_bw*.5f-1),oy=fmaxf(0,g->height/(float)g->glass_bh*.5f-1);
                glass_pass(g,g->glass_scene,g->glass_fbo[0],g->glass_bw,g->glass_bh,uv,ox/g->width,oy/g->height);
                glass_pass(g,g->glass_tex[0],g->glass_fbo[1],qw,qh,uv,0,0);
            }else{
                float ox=fmaxf(0,g->width/(float)qw*.5f-1),oy=fmaxf(0,g->height/(float)qh*.5f-1);
                glass_pass(g,g->glass_scene,g->glass_fbo[1],qw,qh,uv,ox/g->width,oy/g->height);
            }
            glass_pass(g,g->glass_tex[1],g->glass_fbo[2],qw,qh,uv,.35f/qw,.35f/qh);
            glass_pass(g,g->glass_tex[2],dst,qw,qh,uv,.75f/qw,.75f/qh);
            if(glGetError()==GL_NO_ERROR){result=allocated?s->texture:g->glass_tex[3];g->glass_captures++;if(allocated){s->valid=g->scene_tracked;s->hash=key;s->used=g->glass_frame;memcpy(s->region,region,sizeof region);}}
        }
    }
    glBindFramebuffer(GL_FRAMEBUFFER,(GLuint)fbo);glViewport(vp[0],vp[1],vp[2],vp[3]);
    if(scissor)glEnable(GL_SCISSOR_TEST);else glDisable(GL_SCISSOR_TEST);
    if(blend)glEnable(GL_BLEND);else glDisable(GL_BLEND);
    g->mode=-1;g->blend=blend;g->texture=~(GLuint)0;
    return result;
}
/* Legacy gfx.c governor: four comparable 150-frame slow windows, then one
 * controlled smoked-glass trial. Retain degradation only if mean cost improves
 * by 20%; a changed workload cancels the trial. Never benchmark absent glass. */
void rh_gl_govern_glass(RhGles *g,double ms,double target_ms){
    if(!g||g->gov_done||ms<=0||ms>250||target_ms<=0)return;
    if(g->gov_trial?g->glass_flat==0:(g->gov_degraded||g->glass_frosted==0))return;
    int area=(int)fmin(63,g->glass_area/250000.0);
    int sig=(int)(g->glass_frosted+g->glass_flat)*64+area;
    if(!g->gov_n)g->gov_sig=sig;else g->gov_changed+=sig!=g->gov_sig;
    g->gov_n++;g->gov_sum+=ms;g->gov_slow+=ms>target_ms*1.5;
    if(g->gov_n<150)return;
    int comparable=g->gov_changed<=15;
    if(g->gov_trial){
        g->gov_trial=0;g->gov_done=1;
        g->gov_degraded=comparable&&g->gov_sig==g->gov_base_sig&&g->gov_sum/g->gov_n<g->gov_base*.8;
    }else if(!comparable)g->gov_consecutive=0;
    else{
        if(g->gov_sig!=g->gov_base_sig)g->gov_consecutive=0;
        g->gov_base_sig=g->gov_sig;
        g->gov_consecutive=g->gov_slow*5>=g->gov_n?g->gov_consecutive+1:0;
        g->gov_base=g->gov_sum/g->gov_n;
        if(g->gov_consecutive>=4)g->gov_degraded=g->gov_trial=1;
    }
    g->gov_n=g->gov_slow=g->gov_changed=0;g->gov_sum=0;
}
int rh_gl_glass(RhGles *g,float x,float y,float w,float h,float radius,float tint,float alpha,int bar,int frost){
    if(!g||w<=0||h<=0||alpha<=.001f||g->width<=0||g->height<=0)return 0;
    if(x>=g->logical_w||y>=g->logical_h||x+w<=0||y+h<=0)return 1;
    RhGlDraw d={0};d.mode=GFX_VIDRO;d.x=x;d.y=y;d.w=w;d.h=h;d.radius=radius;d.color[3]=alpha;d.glass_bar=bar;d.glass_tint=tint;
    if(frost&&!g->gov_degraded)d.texture=glass_capture(g,x,y,w,h);
    int ok=rh_gl_draw(g,&d);
    if(ok){if(d.texture)g->glass_frosted++;else if(frost)g->glass_flat++;
        if(frost)g->glass_area+=(double)w*h*g->width*g->height/(g->logical_w*g->logical_h);}
    return ok;
}

/* Android MediaCodec -> SurfaceTexture -> external GL texture. Only a
 * matching focused title is composited by the native renderer. */
int rh_gl_video(RhGles *g,GLuint texture,const float matrix[16],float aspect,float x,float y,float w,float h,float radius,float alpha){
#ifdef __ANDROID__
    if(!g||!texture||!matrix||aspect<=0||w<=0||h<=0||alpha<=.001f||g->video_failed)return 0;
    if(!g->video_program){
        const char *vs=
            "attribute vec2 aPos;uniform vec4 uRect;uniform vec2 uTela;varying mediump vec2 vUv;"
            "void main(){vUv=aPos;vec2 p=uRect.xy+aPos*uRect.zw;gl_Position=vec4(2.0*p.x/uTela.x-1.0,1.0-2.0*p.y/uTela.y,0.0,1.0);}";
        const char *fs=
            "#extension GL_OES_EGL_image_external : require\n"
            "precision mediump float;varying mediump vec2 vUv;uniform samplerExternalOES uVideo;uniform mat4 uTransform;"
            "uniform vec2 uSize;uniform float uRadius,uAspect,uAlpha;"
            "void main(){vec2 p=abs((vUv-0.5)*uSize)-uSize*0.5+vec2(uRadius);"
            "float d=length(max(p,0.0))+min(max(p.x,p.y),0.0)-uRadius;"
            "float a=(1.0-smoothstep(-1.0,1.0,d))*uAlpha;if(a<=0.0)discard;"
            "vec2 uv=vec2(vUv.x,1.0-vUv.y);float k=(uSize.x/uSize.y)/uAspect;"
            "if(k>1.0)uv.y=(uv.y-0.5)/k+0.5;else uv.x=(uv.x-0.5)*k+0.5;"
            "vec4 c=texture2D(uVideo,(uTransform*vec4(uv,0.0,1.0)).xy);gl_FragColor=vec4(c.rgb,a);}";
        GLuint v=compile(GL_VERTEX_SHADER,vs),f=compile(GL_FRAGMENT_SHADER,fs);
        if(!v||!f){if(v)glDeleteShader(v);if(f)glDeleteShader(f);g->video_failed=1;return 0;}
        GLuint p=glCreateProgram();glAttachShader(p,v);glAttachShader(p,f);glBindAttribLocation(p,0,"aPos");glLinkProgram(p);
        GLint ok=0;glGetProgramiv(p,GL_LINK_STATUS,&ok);glDeleteShader(v);glDeleteShader(f);
        if(!ok){glDeleteProgram(p);g->video_failed=1;return 0;}
        g->video_program=p;
    }
    GLuint p=g->video_program;
    glUseProgram(p);g->mode=-1;
    glUniform4f(glGetUniformLocation(p,"uRect"),x,y,w,h);
    glUniform2f(glGetUniformLocation(p,"uTela"),g->logical_w,g->logical_h);
    glUniform2f(glGetUniformLocation(p,"uSize"),w,h);
    glUniform1f(glGetUniformLocation(p,"uRadius"),fmaxf(0,fminf(radius,fminf(w,h)*.5f)));
    glUniform1f(glGetUniformLocation(p,"uAspect"),aspect);
    glUniform1f(glGetUniformLocation(p,"uAlpha"),alpha);
    glUniformMatrix4fv(glGetUniformLocation(p,"uTransform"),1,GL_FALSE,matrix);
    glUniform1i(glGetUniformLocation(p,"uVideo"),0);
    glActiveTexture(GL_TEXTURE0);glBindTexture(GL_TEXTURE_EXTERNAL_OES,texture);
    if(!g->blend){glEnable(GL_BLEND);g->blend=1;}
    glDrawArrays(GL_TRIANGLE_STRIP,0,4);g->draws++;
    /* A video frame changes even if its external texture name is stable. */
    g->scene_tracked=0;for(int i=0;i<RH_GLASS_SLOTS;i++)g->glass_slots[i].valid=0;
    glBindTexture(GL_TEXTURE_EXTERNAL_OES,0);
    return 1;
#else
    (void)g;(void)texture;(void)matrix;(void)aspect;(void)x;(void)y;(void)w;(void)h;(void)radius;(void)alpha;
    return 0;
#endif
}
