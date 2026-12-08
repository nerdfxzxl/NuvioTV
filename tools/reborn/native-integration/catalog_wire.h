#ifndef REBORN_CATALOG_WIRE_H
#define REBORN_CATALOG_WIRE_H
#include <stddef.h>
#include <stdint.h>
#include "catalogo.h"
#define REBORN_WIRE_MAX (16 * 1024 * 1024)
typedef struct {
    uint64_t generation, sequence;
    int item_count, row_count;
    CatItem *items;
    CatFileira *rows;
} RebornCatalog;
/* Decode owned storage only. Publish using cat_definir_tudo on the native
 * render thread, after checking profile generation and sequence there. */
int reborn_catalog_decode(const unsigned char *data, size_t len,
    const char *art_root, RebornCatalog *out);
void reborn_catalog_free(RebornCatalog *out);
#endif
