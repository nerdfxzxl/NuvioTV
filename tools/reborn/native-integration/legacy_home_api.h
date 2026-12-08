#ifndef REBORN_LEGACY_HOME_API_H
#define REBORN_LEGACY_HOME_API_H
#include "home.h"
#include "catalogo.h"

/* A link-time contract to the ORIGINAL renderer. Its SDL/GL initialization,
 * lifecycle and data publication must be owned by one native render thread.
 * Do not invoke this table directly from arbitrary Android UI threads.
 */
typedef struct {
    int (*initialize)(const char *art_directory);
    void (*event)(const SDL_Event *event);
    void (*update)(float seconds, Uint32 now);
    void (*draw)(Uint32 now);
    void (*close)(void);
    void (*publish_catalog)(const CatItem *items, int count,
                            const CatFileira *rows, int row_count);
    int (*focused_item)(HomeItem *out);
    int (*consume_open)(void);
    int (*consume_menu)(void);
    int (*consume_clock)(void);
} RebornLegacyHomeApi;
extern const RebornLegacyHomeApi reborn_legacy_home_api;
#endif
