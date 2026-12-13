#include "text_cache.h"
#include <SDL.h>
#include <SDL_ttf.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
#define LINES 512
#define FACES 96
#define MIN_RASTER 4
#define MAX_RASTER 64
#define FRAME_MS 24.0
typedef struct {char *s;unsigned hash,rgb;int style,px,scale_q,wrap_px;uint64_t used,frame;RhTextLine line;size_t bytes;} Entry;
typedef struct {TTF_Font *font;int size,weight;uint64_t used;} Face;
typedef struct {char *source,*fitted;int style,width,lines;uint64_t used;} FitEntry;
struct RhTextCache {
    FitEntry fits[16];
    RhGles *gl;char *paths[6];size_t budget,bytes;uint64_t frame,serial;
    unsigned rasterized,frame_count;double frame_ms;Entry lines[LINES];Face faces[FACES];
};
static char *copy(const char *s){if(!s)return NULL;size_t n=strlen(s)+1;char *p=malloc(n);if(p)memcpy(p,s,n);return p;}
static void drop(RhTextCache *c,Entry *e){
    if(e->line.tex){glDeleteTextures(1,&e->line.tex);rh_gl_forget_texture(c->gl);}
    free(e->s);c->bytes-=e->bytes;memset(e,0,sizeof *e);
}
static int evict(RhTextCache *c){
    int best=-1;
    for(int i=0;i<LINES;i++)if(c->lines[i].s&&c->lines[i].frame!=c->frame&&
        (best<0||c->lines[i].used<c->lines[best].used))best=i;
    if(best>=0)drop(c,&c->lines[best]);
    return best;
}
static TTF_Font *face(RhTextCache *c,int size,int weight){
    if(weight<0||weight>=6)weight=0;
    int best=0;
    for(int i=0;i<FACES;i++){
        Face *f=&c->faces[i];
        if(f->font&&f->size==size&&f->weight==weight){f->used=++c->serial;return f->font;}
        if(!f->font||f->used<c->faces[best].used)best=i;
    }
    Face *f=&c->faces[best];if(f->font)TTF_CloseFont(f->font);
    f->font=TTF_OpenFont(c->paths[weight]?c->paths[weight]:c->paths[0],size);
    f->size=size;f->weight=weight;f->used=++c->serial;return f->font;
}
RhTextCache *rh_text_create(RhGles *gl,const char *const paths[6],size_t budget){
    if(!gl||!paths||!paths[0]||!budget||!TTF_WasInit())return NULL;
    RhTextCache *c=calloc(1,sizeof *c);if(!c)return NULL;
    c->gl=gl;c->budget=budget;c->frame=1;
    for(int i=0;i<6;i++)if(paths[i]&&!(c->paths[i]=copy(paths[i]))){rh_text_destroy(c);return NULL;}
    return c;
}
void rh_text_destroy_context(RhTextCache *c,int valid){
    if(!c)return;
    for(int i=0;i<LINES;i++){
        if(!valid)c->lines[i].line.tex=0;
        drop(c,&c->lines[i]);
    }
    for(int i=0;i<16;i++){free(c->fits[i].source);free(c->fits[i].fitted);}
    for(int i=0;i<FACES;i++)if(c->faces[i].font)TTF_CloseFont(c->faces[i].font);
    for(int i=0;i<6;i++)free(c->paths[i]);
    free(c);
}
void rh_text_destroy(RhTextCache *c){rh_text_destroy_context(c,1);}
void rh_text_begin(RhTextCache *c){c->frame++;c->frame_count=0;c->frame_ms=0;}
static RhTextLine text_line(RhTextCache *c,TxtEstilo style,const char *s,float scale,unsigned rgb,int wrap_px){
    RhTextLine empty={0};int size,weight;
    if(!c||!s||!*s||strlen(s)>8192||!isfinite(scale)||scale<.25f||scale>4||
        !rh_text_style(style,&size,&weight))return empty;
    int q=(int)lroundf(scale*1000),px=(int)lroundf(size*q/1000.0f);
    if(px<1)px=1;
    unsigned hash=2166136261u;
    for(const unsigned char *p=(const unsigned char *)s;*p;p++){hash^=*p;hash*=16777619u;}
    hash^=(unsigned)style*16777619u^(unsigned)q^rgb^(unsigned)wrap_px*2654435761u;
    int free_slot=-1;
    /* Full probe across deletions: never aliases truncated UTF-8 keys. */
    for(int k=0;k<LINES;k++){
        int i=(int)((hash+(unsigned)k)%LINES);Entry *e=&c->lines[i];
        if(!e->s){if(free_slot<0)free_slot=i;continue;}
        if(e->hash==hash&&e->style==(int)style&&e->scale_q==q&&e->wrap_px==wrap_px&&e->rgb==rgb&&!strcmp(e->s,s)){
            e->used=++c->serial;e->frame=c->frame;return e->line;
        }
    }
    if(c->frame_count>=MIN_RASTER&&(c->frame_count>=MAX_RASTER||c->frame_ms>=FRAME_MS))return empty;
    c->frame_count++;Uint64 start=SDL_GetPerformanceCounter();
    TTF_Font *f=face(c,px,weight);if(!f)return empty;
    SDL_Color color={(Uint8)(rgb>>16),(Uint8)(rgb>>8),(Uint8)rgb,255};
    SDL_Surface *raw=wrap_px!=0?TTF_RenderUTF8_Blended_Wrapped(f,s,color,(Uint32)(wrap_px>0?wrap_px:0)):TTF_RenderUTF8_Blended(f,s,color);
    if(!raw)return empty;
    SDL_Surface *cv=SDL_ConvertSurfaceFormat(raw,SDL_PIXELFORMAT_RGBA32,0);SDL_FreeSurface(raw);
    if(!cv)return empty;
    size_t bytes=(size_t)cv->w*(size_t)cv->h*4;
    if(cv->w<=0||cv->h<=0||cv->w>4096||cv->h>4096||cv->pitch!=cv->w*4||bytes>c->budget){SDL_FreeSurface(cv);return empty;}
    while(bytes>c->budget-c->bytes&&evict(c)>=0){}
    if(bytes>c->budget-c->bytes){SDL_FreeSurface(cv);return empty;}
    int slot=free_slot>=0?free_slot:evict(c);
    if(slot<0){SDL_FreeSurface(cv);return empty;}
    char *key=copy(s);if(!key){SDL_FreeSurface(cv);return empty;}
    GLuint tex=0;glGenTextures(1,&tex);glBindTexture(GL_TEXTURE_2D,tex);
    glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA,cv->w,cv->h,0,GL_RGBA,GL_UNSIGNED_BYTE,cv->pixels);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
    rh_gl_forget_texture(c->gl);
    RhTextLine line={tex,cv->w/(q/1000.0f),cv->h/(q/1000.0f),cv->w,cv->h};
    SDL_FreeSurface(cv);
    if(!tex||glGetError()!=GL_NO_ERROR){if(tex)glDeleteTextures(1,&tex);free(key);return empty;}
    c->lines[slot]=(Entry){key,hash,rgb,style,px,q,wrap_px,++c->serial,c->frame,line,bytes};
    c->bytes+=bytes;c->rasterized++;
    c->frame_ms+=(double)(SDL_GetPerformanceCounter()-start)*1000/SDL_GetPerformanceFrequency();
    return line;
}
RhTextLine rh_text_line(RhTextCache *c,TxtEstilo style,const char *s,float scale,unsigned rgb){
    return text_line(c,style,s,scale,rgb,0);
}
RhTextLine rh_text_block(RhTextCache *c,TxtEstilo style,const char *s,float scale,unsigned rgb,float width){
    if(!isfinite(width)||!isfinite(scale)||width<1||width*scale>4096)return (RhTextLine){0};
    return text_line(c,style,s,scale,rgb,(int)fmaxf(1,floorf(width*scale)));
}
RhTextLine rh_text_bounded(RhTextCache *c,TxtEstilo style,const char *s,float width,int lines,unsigned rgb){
    RhTextLine empty={0};int px,weight;
    if(!c||!s||!*s||strlen(s)>8192||!isfinite(width)||width<1||width>4096||lines<1||lines>8||!rh_text_style(style,&px,&weight))return empty;
    int w=(int)floorf(width),slot=0;
    for(int i=0;i<16;i++){
        FitEntry *e=&c->fits[i];
        if(e->source&&e->style==(int)style&&e->width==w&&e->lines==lines&&!strcmp(e->source,s)){
            e->used=++c->serial;return text_line(c,style,e->fitted,1,rgb,-1);
        }
        if(!e->source||e->used<c->fits[slot].used)slot=i;
    }
    TTF_Font *font=face(c,px,weight);if(!font)return empty;
    char result[8193],trial[8193];size_t used=0,start=0,len=strlen(s);int overflow=0;
    for(int line=0;line<lines&&start<len;line++){
        while(start<len&&(s[start]==' '||s[start]=='\n'||s[start]=='\r'))start++;
        if(start==len)break;
        size_t end=start,best=start,last_space=start;
        int last=line==lines-1;
        while(end<len&&s[end]!='\n'&&s[end]!='\r'){
            size_t next=end+1;while(next<len&&((unsigned char)s[next]&0xc0)==0x80)next++;
            size_t n=next-start;memcpy(trial,s+start,n);trial[n]=0;
            if(last&&next<len)memcpy(trial+n,"\xe2\x80\xa6",4);
            int tw=0;if(TTF_SizeUTF8(font,trial,&tw,NULL)!=0||tw>w)break;
            best=next;if(s[end]==' ')last_space=end;end=next;
        }
        if(best==start){best=start+1;while(best<len&&((unsigned char)s[best]&0xc0)==0x80)best++;}
        if(best<len&&s[best]!=' '&&s[best]!='\n'&&s[best]!='\r'&&last_space>start)best=last_space;
        if(last&&best<len)overflow=1;
        size_t n=best-start;while(n&&s[start+n-1]==' ')n--;
        if(used+n+5>=sizeof result)break;
        if(used)result[used++]='\n';
        memcpy(result+used,s+start,n);used+=n;
        if(overflow){memcpy(result+used,"\xe2\x80\xa6",3);used+=3;break;}
        start=best;
    }
    result[used]=0;
    FitEntry *e=&c->fits[slot];free(e->source);free(e->fitted);
    *e=(FitEntry){copy(s),copy(result),style,w,lines,++c->serial};
    if(!e->source||!e->fitted){free(e->source);free(e->fitted);memset(e,0,sizeof *e);}
    return text_line(c,style,result,1,rgb,-1);
}
int rh_text_draw(RhTextCache *c,RhTextLine l,float x,float y,float alpha){
    if(!c||!l.tex)return 0;
    RhGlDraw d={0};d.mode=GFX_TEXTO;d.texture=l.tex;d.x=x;d.y=y;d.w=l.w;d.h=l.h;
    d.color[0]=d.color[1]=d.color[2]=1;d.color[3]=alpha;
    return rh_gl_draw(c->gl,&d);
}
unsigned rh_text_rasterized(const RhTextCache *c){return c->rasterized;}
