#include "catalog_mailbox.h"
#include <assert.h>
#include <stdlib.h>
#include <stdio.h>
static RebornCatalog packet(uint64_t g,uint64_t s) {
    RebornCatalog p={.generation=g,.sequence=s,.item_count=1};
    p.items=calloc(1,sizeof(CatItem)); assert(p.items); return p;
}
int main(void) {
    uint64_t g=0,s=0; RebornCatalog out={0};
    assert(!rb_catalog_take(&g,&out)&&!g);
    assert(rb_catalog_begin(10)); assert(!rb_catalog_begin(10));
    RebornCatalog a=packet(10,1),b=packet(10,2),c=packet(10,1);
    assert(rb_catalog_offer(&a)&&!a.items);
    assert(rb_catalog_offer(&b)&&!b.items);
    assert(!rb_catalog_offer(&c)&&c.items); reborn_catalog_free(&c);
    assert(rb_catalog_take(&g,&out)&&g==10&&out.sequence==2);
    assert(!rb_catalog_take(&g,&a));
    rb_catalog_applied(&g,&s); assert(g==10&&!s);
    rb_catalog_ack(10,2); rb_catalog_applied(&g,&s); assert(s==2);
    assert(rb_catalog_begin(11)); rb_catalog_ack(10,2);
    rb_catalog_applied(&g,&s); assert(g==11&&!s);
    assert(!rb_catalog_offer(&out)); reborn_catalog_free(&out);
    RebornCatalog d=packet(11,1); assert(rb_catalog_offer(&d));
    assert(rb_catalog_begin(12)); assert(!rb_catalog_take(&g,&out)&&g==12);
    puts("Catalog mailbox ownership and generation tests passed");
}
