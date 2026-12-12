#include "services/catalog.h"
#include "services/mailbox.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static RhRenderSession session;
int main(int argc,char **argv){
    assert(argc==2);FILE *f=fopen(argv[1],"rb");assert(f);
    assert(!fseek(f,0,SEEK_END));long n=ftell(f);assert(n>0&&n<RH_WIRE_MAX);
    rewind(f);unsigned char *b=malloc((size_t)n);assert(b&&fread(b,1,(size_t)n,f)==(size_t)n);fclose(f);
    RhServiceCatalog *c=NULL;
    assert(rh_catalog_decode(b,(size_t)n,&c)&&c->epoch==7&&c->revision==1&&c->count==4&&c->hero_count==1);
    assert(c->rows[1].count==5&&strlen(c->rows[1].cards[0].poster)==64);
    assert(c->rows[1].style_sizes[1]==1000&&c->rows[1].style_sizes[19]==1200);
    assert(c->rows[0].cards[0].remaining_min==42&&c->rows[0].cards[0].rating_tenths==84);
    RhServiceCatalog *bad=NULL;assert(!rh_catalog_decode(b,(size_t)n-1,&bad)&&!bad);
    unsigned char save=b[0];b[0]=0;assert(!rh_catalog_decode(b,(size_t)n,&bad));b[0]=save;
    RhRenderConfig cfg={{1920,1080,198,1816,1,1,1,1,0,0,0,1},0,1,0,1};
    rh_render_reset(&session,&cfg);
    RhCatalogMailbox box;assert(rh_mailbox_init(&box)&&rh_mailbox_begin(&box,7));
    assert(rh_mailbox_offer(&box,c));
    RhServiceCatalog *active=NULL;assert(rh_service_apply(&box,&session,&active));
    assert(active&&session.home.hero_focus&&session.home.snapshot.count==4&&active->restore_row==-1);
    assert(active->home_rows[1].geometry.type==FILEIRA_TOP10_NUM);
    assert(active->home_rows[3].geometry.type==FILEIRA_CATALOGOS);
    RhServiceAction a;
    assert(rh_catalog_action(active,RH_ACTION_LOAD,2,-1,&a)&&a.epoch==7&&a.revision==1);
    assert(rh_catalog_action(active,RH_ACTION_SEE_ALL,1,5,&a));
    assert(!rh_catalog_action(active,RH_ACTION_OPEN,1,5,&a));
    assert(rh_catalog_action(active,RH_ACTION_HERO,-1,0,&a));
    assert(rh_catalog_action(active,RH_ACTION_TITLE_LIBRARY,-1,0,&a));
    assert(rh_catalog_action(active,RH_ACTION_TITLE_WATCHED,-1,0,&a));
    assert(!rh_catalog_action(active,RH_ACTION_TITLE_REFRESH,-1,1,&a));
    assert(!rh_catalog_action(active,RH_ACTION_STYLE_APPLY,-1,0,&a));
    assert(active->streaming_count==1&&rh_catalog_action(active,RH_ACTION_FOLDER,-2,0,&a));
    assert(active->guide_state==2&&active->guide_count==1&&rh_catalog_action(active,RH_ACTION_OPEN,-3,0,&a));
    assert(!rh_catalog_action(active,RH_ACTION_OPEN,-3,1,&a));
    assert(!rh_catalog_action(active,RH_ACTION_FOLDER,-3,0,&a));
    assert(active->resume_row==0&&active->resume_col==0&&active->rows[0].cards[0].progress==30);
    assert(active->stats_state==2&&active->stats_movies==3&&active->stats_days[0]==7&&!strcmp(active->stats_recent[0],"Recent"));
    assert(!rh_catalog_action(active,RH_ACTION_FOLDER,-2,1,&a));
    assert(!rh_catalog_action(active,RH_ACTION_OPEN,-2,0,&a));
    assert(rh_catalog_action(active,RH_ACTION_STYLE_APPLY,1,191200,&a));
    assert(!rh_catalog_action(active,RH_ACTION_STYLE_APPLY,1,91000,&a));
    RhRowConfig preview;TipoFileira type;
    assert(rh_catalog_preview_style(active,1,1,1200,&preview,&type)&&type==FILEIRA_POSTER);
    assert(rh_render_preview_style(&session,1,type,&preview,1)&&session.home.geometry[1].type==FILEIRA_POSTER);
    assert(active->home_rows[1].geometry.type==FILEIRA_TOP10_NUM);
    assert(rh_render_preview_style(&session,1,active->home_rows[1].geometry.type,&active->configs[1],0)&&session.home.geometry[1].type==FILEIRA_TOP10_NUM);
    assert(active->rows[1].cards[0].title_flags==3);
    assert(rh_catalog_action(active,RH_ACTION_TITLE_LIBRARY,1,0,&a));
    assert(rh_catalog_action(active,RH_ACTION_TITLE_WATCHED,1,0,&a));
    assert(rh_catalog_action(active,RH_ACTION_TITLE_REFRESH,1,0,&a));
    assert(!rh_catalog_action(active,RH_ACTION_TITLE_LIBRARY,0,0,&a));
    assert(!rh_catalog_action(active,RH_ACTION_TITLE_WATCHED,1,5,&a));
    assert(rh_catalog_action(active,RH_ACTION_CW_OPTION,0,2,&a));
    assert(!rh_catalog_action(active,RH_ACTION_CW_OPTION,0,8,&a));
    assert(!rh_catalog_action(active,RH_ACTION_CW_OPTION,1,2,&a));
    assert(rh_catalog_decode(b,(size_t)n,&c));assert(!rh_mailbox_offer(&box,c));
    assert(rh_render_key(&session,RH_NAV_DOWN,0,0)==RH_HOME_MOVED);
    assert(rh_mailbox_begin(&box,8));
    assert(!rh_service_apply(&box,&session,&active)&&!active&&!session.home.published);
    assert(rh_catalog_decode(b,(size_t)n,&c));assert(!rh_mailbox_offer(&box,c));
    rh_mailbox_destroy(&box);free(b);
    puts("PASS Kotlin-to-C catalog wire, automatic styles, native publication, action bounds and profile reset");return 0;
}
