#ifndef RH_TEXT_CACHE_H
#define RH_TEXT_CACHE_H
#include "gles_backend.h"
#include "text_styles.h"
#include <stdint.h>
#include <stddef.h>
typedef struct RhTextCache RhTextCache;
typedef struct {GLuint tex;float w,h;int pw,ph;} RhTextLine;
/* Caller selects real Legacy family files: regular, medium, bold,
 * mono regular, mono bold, thin. Paths are copied. SDL_ttf must be initialized.
 * Context and all cache calls are render-thread owned. */
RhTextCache *rh_text_create(RhGles *gl,const char *const paths[6],size_t budget);
void rh_text_destroy(RhTextCache *c);
void rh_text_destroy_context(RhTextCache *c,int valid);
void rh_text_begin(RhTextCache *c);
RhTextLine rh_text_line(RhTextCache *c,TxtEstilo style,const char *utf8,float scale,unsigned rgb);
/* Width participates in the cache key. Caller clips to the available height. */
RhTextLine rh_text_block(RhTextCache *c,TxtEstilo style,const char *utf8,float scale,unsigned rgb,float width);
RhTextLine rh_text_bounded(RhTextCache *c,TxtEstilo style,const char *utf8,float width,int lines,unsigned rgb);
int rh_text_draw(RhTextCache *c,RhTextLine line,float x,float y,float alpha);
unsigned rh_text_rasterized(const RhTextCache *c);
#endif
