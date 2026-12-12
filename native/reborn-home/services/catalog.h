#ifndef RH_SERVICE_CATALOG_H
#define RH_SERVICE_CATALOG_H
#include "render_session.h"
#include <stdint.h>
#define RH_WIRE_MAX (16u*1024u*1024u)
#define RH_HERO_MAX 6
typedef enum {RH_ROW_CATALOG=0,RH_ROW_CONTINUE=1,RH_ROW_UPCOMING=2,RH_ROW_FOLDER=3,RH_ROW_LOADING=4} RhServiceRowKind;
typedef struct {
    char *id,*type,*title,*poster,*backdrop,*logo,*meta,*synopsis;
    int progress,season,episode,remaining_min,rating_tenths,next_up;
    char *air_label;
    int title_flags;
} RhServiceCard;
typedef struct {
    char *key,*title,*catalog_id;
    RhServiceRowKind kind;
    int preference,size_milli,shape,count,view_all;
    int style_sizes[FIL_TIPO_N];
    RhServiceCard *cards;
} RhServiceRow;
typedef struct {
    uint64_t epoch,revision;
    int count,hero_count,restore_row,restore_col;
    RhServiceRow *rows;
    RhServiceCard *heroes,*streaming,*guide;
    int streaming_count,guide_count,guide_state,resume_row,resume_col;
    int stats_state,stats_movies,stats_episodes,stats_shows,stats_active_days,stats_n_days,stats_days[31],stats_recent_count;
    char *stats_month,*stats_recent[5];
    RhHomeRow *home_rows;
    RhRowConfig *configs;
    RhItemIdentity *identities;
    RhHomeSnapshot home;
} RhServiceCatalog;
enum {RH_TITLE_SAVED=1,RH_TITLE_SAVED_KNOWN=2,RH_TITLE_WATCHED=4,RH_TITLE_REMOTE_LISTS=8,RH_TITLE_LIBRARY_PENDING=16,RH_TITLE_WATCHED_PENDING=32};
typedef enum {RH_ACTION_OPEN=1,RH_ACTION_LONG=2,RH_ACTION_FOCUS=3,RH_ACTION_LOAD=4,RH_ACTION_MORE=5,RH_ACTION_HERO=6,RH_ACTION_FOLDER=7,RH_ACTION_CONTINUE=8,RH_ACTION_SEE_ALL=9,RH_ACTION_STYLE=10,RH_ACTION_HOST=11,RH_ACTION_PREVIEW=12,RH_ACTION_STYLE_APPLY=13,RH_ACTION_CW_OPTION=14,RH_ACTION_TITLE_LIBRARY=15,RH_ACTION_TITLE_WATCHED=16,RH_ACTION_TITLE_REFRESH=17} RhServiceActionKind;
typedef struct {uint64_t epoch,revision;int kind,row,col;} RhServiceAction;
int rh_catalog_decode(const void *data,size_t len,RhServiceCatalog **out);
void rh_catalog_free(RhServiceCatalog *c);
int rh_catalog_prepare(RhServiceCatalog *c,const RhRenderConfig *cfg);
int rh_catalog_preview_style(const RhServiceCatalog *c,int row,int preference,int milli,RhRowConfig *out,TipoFileira *type);
int rh_catalog_action(const RhServiceCatalog *c,int kind,int row,int col,RhServiceAction *out);
#endif
