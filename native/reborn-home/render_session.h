#ifndef RH_RENDER_SESSION_H
#define RH_RENDER_SESSION_H
#include "home_session.h"
#include "stage.h"
#include "expansion.h"
#define RH_CARD_WINDOW 41
typedef struct {
    int preference,stacked;
    float size_factor;
    RhGeometryVariant variant;
} RhRowConfig;
typedef struct {
    RhGeometry geometry;
    int mobile,expand,instant,reduced;
} RhRenderConfig;
typedef struct {
    int tag[RH_CARD_WINDOW];
    RhCardAnim cards[RH_CARD_WINDOW];
    RhStage stage;
    float focus;
} RhRenderRowState;
typedef struct {
    RhHomeSession home;
    RhRenderConfig config;
    RhRowConfig rows[RH_HOME_MAX_ROWS];
    RhRenderRowState state[RH_HOME_MAX_ROWS];
    RhExpansion expansion;
    int stage_split,geometry_dirty,free_y,user_interacted,restored;
    int style_preview_row;
    TipoFileira style_preview_type;
    unsigned char free_x[RH_HOME_MAX_ROWS];
} RhRenderSession;
typedef struct {
    int row,col,focused,view_all;
    TipoFileira type;
    RhCardRect rect;
    float alpha,focus,open;
} RhRenderCard;
typedef struct {
    int row,focused;
    TipoFileira type;
    float y,alpha,focus,card_y;
} RhRenderRow;
typedef struct {
    void (*row)(void *,const RhRenderRow *);
    void (*card)(void *,const RhRenderCard *);
} RhRenderSink;
void rh_render_reset(RhRenderSession *s,const RhRenderConfig *config);
/* Inputs remain borrowed via HomeSnapshot. Row configs are copied; the
 * host supplies resolved row types and immutable item identities. */
int rh_render_publish(RhRenderSession *s,const RhHomeSnapshot *snapshot,const RhRowConfig *rows);
int rh_render_configure(RhRenderSession *s,const RhRenderConfig *config);
int rh_render_preview_style(RhRenderSession *s,int row,TipoFileira type,const RhRowConfig *cfg,int preview);
enum {RH_SCROLL_NONE=-3,RH_SCROLL_HERO=-2,RH_SCROLL_Y=-1};
/* Free-touch offsets remain owned by the render session until a remote
 * action resumes from the currently visible content (not the old focus). */
int rh_render_touch_begin(RhRenderSession *s,int vertical,float x,float y);
int rh_render_touch_delta(RhRenderSession *s,int target,float delta);
void rh_render_touch_resume(RhRenderSession *s);
void rh_render_touch_select(RhRenderSession *s,int row,int col);
void rh_render_touch_clear(RhRenderSession *s);
int rh_render_stack_open(RhRenderSession *s,int row);
int rh_render_restore(RhRenderSession *s,int row,int col);
RhHomeAction rh_render_key(RhRenderSession *s,RhHomeKey key,int repeat,int menu_top);
void rh_render_release(RhRenderSession *s,RhHomeKey key);
/* Render thread only; sink consumes descriptors immediately. No allocation,
 * GL calls or network I/O in frame. */
void rh_render_frame(RhRenderSession *s,uint32_t now,float dt,const RhRenderSink *sink,void *user);
#endif
