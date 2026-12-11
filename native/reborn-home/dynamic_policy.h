#ifndef RH_DYNAMIC_POLICY_H
#define RH_DYNAMIC_POLICY_H
#include "row_style.h"
typedef struct {
    const char *key, *title, *catalog_id; /* public identifiers only; never URL */
    int count, preference, has_catalog;
    TipoFileira type;
} RhAutoRow;
TipoFileira rh_catalog_profile(const char *name);
/* Supply initial types and resolved preferences in source row order.
 * key must be non-null. Mutates only automatic row types. */
void rh_dynamic_auto(RhAutoRow *rows,int count);
#endif
