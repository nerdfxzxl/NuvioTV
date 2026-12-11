#ifndef RH_HOME_SESSION_H
#define RH_HOME_SESSION_H
#include "dynamic_geometry.h"
#include "legacy/focus.h"
#include "legacy/anim.h"
#include <stdint.h>
#define RH_HOME_MAX_ROWS 248
#define RH_HOME_MAX_ITEMS 10000
typedef struct { const char *id, *type; } RhItemIdentity;
typedef struct {
    const char *key;
    const RhItemIdentity *items;
    int count, view_all;
    RhRowGeometry geometry;
} RhHomeRow;
/* Immutable snapshot borrowed from the single catalog owner. Keep it alive
 * until a later successful publication or reset. No external I/O here. */
typedef struct {
    const RhHomeRow *rows;
    int count, hero_available;
    uint64_t generation;
} RhHomeSnapshot;
typedef struct {
    RhHomeSnapshot snapshot;
    Foco focus;
    RhRowGeometry geometry[RH_HOME_MAX_ROWS];
    float scroll_x[RH_HOME_MAX_ROWS], velocity_x[RH_HOME_MAX_ROWS];
    float scroll_y, velocity_y;
    int hero_focus, left_held, published;
} RhHomeSession;
typedef enum {
    RH_NAV_LEFT, RH_NAV_RIGHT, RH_NAV_UP, RH_NAV_DOWN, RH_NAV_BACK
} RhHomeKey;
typedef enum {
    RH_HOME_NONE, RH_HOME_MOVED, RH_HOME_MENU, RH_HOME_CLOCK,
    RH_HOME_HERO_PREV, RH_HOME_HERO_NEXT, RH_HOME_BACK_AT_ROOT
} RhHomeAction;
void rh_home_reset(RhHomeSession *s);
/* Publish on render thread. Reject invalid/older snapshots transactionally.
 * Profile changes require reset; generation is scoped to that profile. */
int rh_home_publish(RhHomeSession *s,const RhHomeSnapshot *snapshot);
RhHomeAction rh_home_key(RhHomeSession *s,RhHomeKey key,int repeat,int menu_top);
void rh_home_release(RhHomeSession *s,RhHomeKey key);
void rh_home_step(RhHomeSession *s,const RhGeometry *g,float open,float dt,int reduced);
#endif
