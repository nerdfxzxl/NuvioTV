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
/* The pinned glass shader expects a full-screen preblurred texture. On GLES2
 * Android, capture a bounded rectangle instead and remap its screen UVs.
 * The separable-equivalent 3x3 weighted filter runs only inside the glass
 * panel; no full-screen framebuffer allocation, CPU readback or extra FBO. */
static int glass_source(char *src,size_t cap){
    static const char *needle="texture2D(uTex,";
    static const char *replacement="rh_glass_sample(";
    static const char *helper=
        "uniform highp vec4 uCapture;\n"
        "vec4 rh_glass_sample(highp vec2 uv){\n"
        "  highp vec2 p=(uv-uCapture.xy)/uCapture.zw;\n"
        "  highp vec2 st=vec2(uUvPx.x,-uUvPx.y)*12.0/uCapture.zw;\n"
        "  vec4 c=texture2D(uTex,p)*0.25;\n"
        "  c+=(texture2D(uTex,p+vec2(st.x,0.0))+texture2D(uTex,p-vec2(st.x,0.0))+texture2D(uTex,p+vec2(0.0,st.y))+texture2D(uTex,p-vec2(0.0,st.y)))*0.125;\n"
        "  c+=(texture2D(uTex,p+st)+texture2D(uTex,p-st)+texture2D(uTex,p+vec2(st.x,-st.y))+texture2D(uTex,p+vec2(-st.x,st.y)))*0.0625;\n"
        "  return c;\n"
        "}\n";
    char *main=strstr(src,"void main(){");if(!main)return 0;
    char *tmp=malloc(cap);if(!tmp)return 0;
    size_t prefix=(size_t)(main-src),hl=strlen(helper),used=prefix+hl;
    if(used>=cap){free(tmp);return 0;}
    memcpy(tmp,src,prefix);memcpy(tmp+prefix,helper,hl);
    const char *p=main;size_t nl=strlen(needle),rl=strlen(replacement);
    while(*p){
        if(!strncmp(p,needle,nl)){
            if(used+rl>=cap){free(tmp);return 0;}
            memcpy(tmp+used,replacement,rl);used+=rl;p+=nl;
        }else{
            if(used+1>=cap){free(tmp);return 0;}
            tmp[used++]=*p++;
        }
    }
    tmp[used]=0;memcpy(src,tmp,used+1);free(tmp);return 1;
}
static int prepare(RhGles *g,GfxModo m){
    RhGlProgram *p=&g->modes[m];if(p->program)return 1;
    char src[26000];if(!rh_fragment_source(m,src,sizeof src))return 0;
    if(m==GFX_VIDRO&&!glass_source(src,sizeof src))return 0;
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
        U(glass_noise,"uRuido");U(glass_noise_scale,"uRuidoEsc");U(glass_capture,"uCapture");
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
    if(g->glass_noise)glDeleteTextures(1,&g->glass_noise);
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
static int glass_noise(RhGles *g){
    if(g->glass_noise)return 1;
    unsigned char tile[16*16*4];unsigned rng=0x8957e9u;
    for(int i=0;i<16*16;i++){
        rng=rng*1664525u+1013904223u;unsigned a=rng>>24;
        rng=rng*1664525u+1013904223u;unsigned b=rng>>24;
        unsigned char v=(unsigned char)((a+b)/2);
        tile[4*i]=tile[4*i+1]=tile[4*i+2]=v;tile[4*i+3]=255;
    }
    glGenTextures(1,&g->glass_noise);glActiveTexture(GL_TEXTURE3);glBindTexture(GL_TEXTURE_2D,g->glass_noise);
    glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA,16,16,0,GL_RGBA,GL_UNSIGNED_BYTE,tile);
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
    int bar=d->glass_bar,source=d->texture!=0&&d->glass_capture[2]>0&&d->glass_capture[3]>0;
    float bevel=fmaxf(1,fminf(hh,(bar?12.f:28.f)*sy));
    glUniform4f(p->glass_v0,hw,hh,rp,bevel);
    glUniform4f(p->glass_v1,(bar?24.f:38.f)*sy,bar?.6f:0,fmaxf(sy,1),source?1:0);
    glUniform2f(p->glass_uv,1.f/g->width,-1.f/g->height);
    float tint=fmaxf(0,fminf(1,d->glass_tint));
    glUniform4f(p->glass_top,.071f,.078f,.094f,.90f*tint);
    glUniform4f(p->glass_bottom,.071f,.078f,.094f,fminf(1,1.06f*tint));
    glUniform4f(p->glass_rim,1,1,1,bar?.12f:.20f);
    glUniform4f(p->glass_rim_light,1,1,1,.25f);
    glUniform4f(p->glass_edge,1,1,1,.14f);
    glUniform3f(p->glass_direction,-.35f,-.94f,0);
    glUniform4f(p->glass_spec,-.7071f,-.7071f,3,bar?0:.80f);
    glUniform4f(p->glass_density,.18f,.80f,.90f,source?1:0);
    glUniform4f(p->glass_sample,(d->x+d->w*.5f)/g->logical_w,1-(d->y+d->h*.5f)/g->logical_h,d->w*.25f/g->logical_w,d->h*.25f/g->logical_h);
    glUniform4f(p->glass_capture,d->glass_capture[0],d->glass_capture[1],source?d->glass_capture[2]:1,source?d->glass_capture[3]:1);
    glUniform1i(p->glass_noise,3);glUniform2f(p->glass_noise_scale,g->width/16.f,g->height/16.f);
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
    glDrawArrays(GL_TRIANGLE_STRIP,0,4);g->draws++;return 1;
}

int rh_gl_glass(RhGles *g,float x,float y,float w,float h,float radius,float tint,float alpha,int bar,int frost){
    if(!g||w<=0||h<=0||alpha<=.001f||g->width<=0||g->height<=0)return 0;
    RhGlDraw d={0};d.mode=GFX_VIDRO;d.x=x;d.y=y;d.w=w;d.h=h;d.radius=radius;d.color[3]=alpha;d.glass_bar=bar;d.glass_tint=tint;
    float sx=g->width/g->logical_w,sy=g->height/g->logical_h;
    /* Capture in GL bottom-left coordinates. Padding covers the lens push and
     * blur sample radius; clamp to the actual current framebuffer. */
    int l=(int)fmaxf(0,floorf(x*sx-64)),rr=(int)fminf(g->width,ceilf((x+w)*sx+64));
    int b=(int)fmaxf(0,floorf(g->height-(y+h)*sy-64)),tt=(int)fminf(g->height,ceilf(g->height-y*sy+64));
    int cw=rr-l,ch=tt-b;
    if(frost&&cw>0&&ch>0&&cw<=2048&&ch<=2048){
        if(!g->glass_scene)glGenTextures(1,&g->glass_scene);
        if(g->glass_scene){
            glActiveTexture(GL_TEXTURE0);glBindTexture(GL_TEXTURE_2D,g->glass_scene);rh_gl_forget_texture(g);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
            if(g->glass_w!=cw||g->glass_h!=ch){glCopyTexImage2D(GL_TEXTURE_2D,0,GL_RGBA,l,b,cw,ch,0);g->glass_w=cw;g->glass_h=ch;}
            else glCopyTexSubImage2D(GL_TEXTURE_2D,0,0,0,l,b,cw,ch);
            if(glGetError()==GL_NO_ERROR){
                d.texture=g->glass_scene;d.glass_capture[0]=l/(float)g->width;d.glass_capture[1]=b/(float)g->height;
                d.glass_capture[2]=cw/(float)g->width;d.glass_capture[3]=ch/(float)g->height;
            }else g->glass_w=g->glass_h=0;
        }
    }
    return rh_gl_draw(g,&d);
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
    glBindTexture(GL_TEXTURE_EXTERNAL_OES,0);
    return 1;
#else
    (void)g;(void)texture;(void)matrix;(void)aspect;(void)x;(void)y;(void)w;(void)h;(void)radius;(void)alpha;
    return 0;
#endif
}
