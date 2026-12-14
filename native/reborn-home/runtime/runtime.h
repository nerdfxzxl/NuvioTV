#ifndef RH_RUNTIME_H
#define RH_RUNTIME_H
#include "services/mailbox.h"
#include "graphics/art_cache.h"
#include "graphics/text_cache.h"
typedef struct RhRuntime RhRuntime;
typedef RhPixels (*RhRuntimeArtwork)(void *,uint64_t,uint64_t,const char *,int);
typedef void (*RhRuntimeAction)(void *,const RhServiceAction *);
typedef struct {RhRuntimeArtwork artwork;RhRuntimeAction action;void *user;} RhRuntimeCallbacks;
typedef struct {uint64_t epoch,revision;unsigned draws;} RhRuntimeFrame;
/* One renderer-thread owner. The only other thread is the artwork worker.
 * No SDLActivity, application router, audio/player, or network owner. */
RhRuntime *rh_runtime_create(const RhRenderConfig *cfg,RhRuntimeCallbacks cb);
int rh_runtime_attach(RhRuntime *r,const char *const fonts[6],size_t gpu,size_t cpu);
void rh_runtime_detach(RhRuntime *r,int context_valid);
void rh_runtime_destroy(RhRuntime *r,int context_valid);
int rh_runtime_begin(RhRuntime *r,uint64_t epoch);
int rh_runtime_submit(RhRuntime *r,const void *wire,size_t len);
int rh_runtime_configure(RhRuntime *r,const RhRenderConfig *cfg);
void rh_runtime_presentation(RhRuntime *r,unsigned flags);
void rh_runtime_depth(RhRuntime *r,int mask,int edge,int sheen,int coverage);
int rh_runtime_frame(RhRuntime *r,int w,int h,uint32_t now,float dt,RhRuntimeFrame *out);
RhHomeAction rh_runtime_key(RhRuntime *r,RhHomeKey key,int down,int repeat,int menu_top);
int rh_runtime_activate(RhRuntime *r,int long_press);
int rh_runtime_request(RhRuntime *r,int kind,int row,int col);
void rh_runtime_cancel_input(RhRuntime *r);
void rh_runtime_touch(RhRuntime *r,int mode,int event,int64_t finger,float x,float y,uint32_t now);
void rh_runtime_top(RhRuntime *r);
void rh_runtime_menu_mask(RhRuntime *r,int mask);
/* Shared sidebar over an externally owned, immutable host screen texture. */
void rh_runtime_sidebar_mode(RhRuntime *r,int selected,GLuint backdrop);
int rh_runtime_sidebar_pill_bounds(RhRuntime *r,float bounds[4]);
void rh_runtime_accent(RhRuntime *r,unsigned color);
void rh_runtime_profile(RhRuntime *r,const char *name,const char *avatar,unsigned color);
void rh_runtime_host_hold(RhRuntime *r,int down,uint32_t now);
void rh_runtime_host_hold_kind(RhRuntime *r,int down,uint32_t now,int channel);
void rh_runtime_open_aux(RhRuntime *r,int mode);
void rh_runtime_clock_state(RhRuntime *r,int flags,int state);
int rh_runtime_clock_command(RhRuntime *r,int held);
float rh_runtime_hold_progress(RhRuntime *r,uint32_t now);
void rh_runtime_video(RhRuntime *r,const char *token,GLuint texture,const float matrix[16],float aspect,int ready);
#endif
