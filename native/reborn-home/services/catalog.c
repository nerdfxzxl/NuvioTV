#include "catalog.h"
#include "dynamic_policy.h"
#include <stdlib.h>
#include <string.h>
typedef struct {const unsigned char *p;size_t left;} Reader;
static int u32(Reader *r,uint32_t *v){
    if(r->left<4)return 0;
    *v=(uint32_t)r->p[0]<<24|(uint32_t)r->p[1]<<16|(uint32_t)r->p[2]<<8|r->p[3];
    r->p+=4;r->left-=4;return 1;
}
static int u64(Reader *r,uint64_t *v){uint32_t a,b;if(!u32(r,&a)||!u32(r,&b))return 0;*v=(uint64_t)a<<32|b;return 1;}
static int number(Reader *r,int *v,int max){uint32_t n;if(!u32(r,&n)||n>(uint32_t)max)return 0;*v=(int)n;return 1;}
static int field(Reader *r,char **out,size_t max){
    uint32_t n;if(!u32(r,&n)||n>max||n>r->left||memchr(r->p,0,n))return 0;
    char *p=malloc((size_t)n+1);if(!p)return 0;
    memcpy(p,r->p,n);p[n]=0;r->p+=n;r->left-=n;*out=p;return 1;
}
static int token(const char *s,int empty){
    if(!s||(!*s&&!empty))return 0;
    if(!*s)return 1;
    if(strlen(s)!=64)return 0;
    for(;*s;s++)if(!((*s>='0'&&*s<='9')||(*s>='a'&&*s<='f')))return 0;
    return 1;
}
static int rowkey(const char *s){return token(s,0)||!strcmp(s,"continue_watching")||!strcmp(s,"upcoming_section");}
static int card(Reader *r,RhServiceCard *c,uint32_t magic){
    int ok=field(r,&c->id,64)&&token(c->id,0)&&field(r,&c->type,64)&&*c->type&&
        field(r,&c->title,512)&&field(r,&c->poster,64)&&token(c->poster,1)&&
        field(r,&c->backdrop,64)&&token(c->backdrop,1)&&field(r,&c->logo,64)&&token(c->logo,1)&&
        field(r,&c->meta,512)&&field(r,&c->synopsis,2048)&&number(r,&c->progress,100)&&
        number(r,&c->season,100000)&&number(r,&c->episode,100000);
    if(!ok)return 0;
    if(magic>=0x52424835u&&!(number(r,&c->remaining_min,100000)&&number(r,&c->rating_tenths,100)&&number(r,&c->next_up,1)&&field(r,&c->air_label,128)))return 0;
    return magic<0x52424836u||number(r,&c->title_flags,63);
}
static void free_card(RhServiceCard *c){
    free(c->id);free(c->type);free(c->title);free(c->poster);free(c->backdrop);free(c->logo);free(c->meta);free(c->synopsis);free(c->air_label);
}
void rh_catalog_free(RhServiceCatalog *c){
    if(!c)return;
    if(c->rows)for(int i=0;i<c->count;i++){
        RhServiceRow *r=&c->rows[i];
        if(r->cards)for(int j=0;j<r->count;j++)free_card(&r->cards[j]);
        free(r->cards);free(r->key);free(r->title);free(r->catalog_id);
    }
    if(c->heroes)for(int j=0;j<c->hero_count;j++)free_card(&c->heroes[j]);
    if(c->streaming)for(int j=0;j<c->streaming_count;j++)free_card(&c->streaming[j]);
    if(c->guide)for(int j=0;j<c->guide_count;j++)free_card(&c->guide[j]);
    for(int j=0;j<c->stats_recent_count;j++)free(c->stats_recent[j]);
    free(c->stats_month);free(c->guide);free(c->streaming);free(c->heroes);free(c->rows);free(c->home_rows);free(c->configs);free(c->identities);free(c);
}
int rh_catalog_decode(const void *data,size_t len,RhServiceCatalog **out){
    if(!out)return 0;
    *out=NULL;
    if(!data||len>RH_WIRE_MAX)return 0;
    Reader rd={data,len};uint32_t magic;int declared=0;
    RhServiceCatalog *c=calloc(1,sizeof *c);if(!c)return 0;
    if(!u32(&rd,&magic)||(magic!=0x52424833u&&magic!=0x52424834u&&magic!=0x52424835u&&magic!=0x52424836u&&magic!=0x52424837u&&magic!=0x52424838u&&magic!=0x52424839u)||!u64(&rd,&c->epoch)||!c->epoch||
        !u64(&rd,&c->revision)||!c->revision||!number(&rd,&c->count,RH_HOME_MAX_ROWS)||
        !number(&rd,&declared,RH_HOME_MAX_ITEMS)||!number(&rd,&c->hero_count,RH_HERO_MAX)||
        !number(&rd,&c->restore_row,c->count)||!number(&rd,&c->restore_col,RH_HOME_MAX_ITEMS))goto bad;
    if((c->restore_row==0)!=(c->restore_col==0))goto bad;
    c->restore_row--;c->restore_col--;
    c->rows=calloc((size_t)c->count,sizeof *c->rows);
    c->heroes=calloc((size_t)c->hero_count,sizeof *c->heroes);
    if((c->count&&!c->rows)||(c->hero_count&&!c->heroes))goto bad;
    int total=0;
    for(int i=0;i<c->count;i++){
        RhServiceRow *r=&c->rows[i];int kind;
        if(!field(&rd,&r->key,64)||!rowkey(r->key)||!field(&rd,&r->title,512)||
            !field(&rd,&r->catalog_id,128)||!number(&rd,&kind,RH_ROW_LOADING)||
            !number(&rd,&r->preference,FIL_TIPO_N-1)||!number(&rd,&r->size_milli,2700)||
            r->size_milli<500||!number(&rd,&r->shape,2)||!number(&rd,&r->view_all,1)||
            !number(&rd,&r->count,declared-total))goto bad;
        r->kind=(RhServiceRowKind)kind;
        for(int t=0;t<FIL_TIPO_N;t++){
            r->style_sizes[t]=1000;
            if(magic>=0x52424834u&&(!number(&rd,&r->style_sizes[t],2700)||r->style_sizes[t]<500))goto bad;
        }
        if(magic>=0x52424834u&&r->style_sizes[r->preference]!=r->size_milli)goto bad;
        r->style_sizes[r->preference]=r->size_milli;
        for(int k=0;k<i;k++)if(!strcmp(c->rows[k].key,r->key))goto bad;
        if(r->kind==RH_ROW_LOADING&&r->count)goto bad;
        total+=r->count;r->cards=calloc((size_t)r->count,sizeof *r->cards);
        if(r->count&&!r->cards)goto bad;
        for(int j=0;j<r->count;j++)if(!card(&rd,&r->cards[j],magic))goto bad;
    }
    if(total!=declared)goto bad;
    if(c->restore_row>=0&&c->restore_col>=c->rows[c->restore_row].count)goto bad;
    for(int j=0;j<c->hero_count;j++)if(!card(&rd,&c->heroes[j],magic))goto bad;
    if(magic>=0x52424837u){
        if(!number(&rd,&c->streaming_count,RH_HOME_MAX_ITEMS-total))goto bad;
        c->streaming=calloc((size_t)c->streaming_count,sizeof *c->streaming);
        if(c->streaming_count&&!c->streaming)goto bad;
        for(int j=0;j<c->streaming_count;j++)if(!card(&rd,&c->streaming[j],magic)||strcmp(c->streaming[j].type,"folder"))goto bad;
    }
    if(magic>=0x52424838u){
        if(!number(&rd,&c->guide_state,4)||!number(&rd,&c->guide_count,384))goto bad;
        c->guide=calloc((size_t)c->guide_count,sizeof *c->guide);if(c->guide_count&&!c->guide)goto bad;
        for(int j=0;j<c->guide_count;j++)if(!card(&rd,&c->guide[j],magic)||strcmp(c->guide[j].type,"channel"))goto bad;
        if(!number(&rd,&c->stats_state,3)||!field(&rd,&c->stats_month,128)||!number(&rd,&c->stats_movies,10000000)||
            !number(&rd,&c->stats_episodes,10000000)||!number(&rd,&c->stats_shows,10000000)||!number(&rd,&c->stats_active_days,31)||!number(&rd,&c->stats_n_days,31))goto bad;
        for(int j=0;j<c->stats_n_days;j++)if(!number(&rd,&c->stats_days[j],10000000))goto bad;
        if(!number(&rd,&c->stats_recent_count,5))goto bad;
        for(int j=0;j<c->stats_recent_count;j++)if(!field(&rd,&c->stats_recent[j],512))goto bad;
    }
    c->resume_row=c->resume_col=-1;
    if(magic>=0x52424839u){
        if(!number(&rd,&c->resume_row,c->count)||!number(&rd,&c->resume_col,RH_HOME_MAX_ITEMS))goto bad;
        if((c->resume_row==0)!=(c->resume_col==0))goto bad;
        c->resume_row--;c->resume_col--;
        if(c->resume_row>=0){
            RhServiceRow *rr=&c->rows[c->resume_row];
            if(rr->kind!=RH_ROW_CONTINUE||c->resume_col>=rr->count||
                rr->cards[c->resume_col].progress<1||rr->cards[c->resume_col].progress>98)goto bad;
        }
    }
    if(rd.left)goto bad;
    c->home_rows=calloc((size_t)c->count,sizeof *c->home_rows);
    c->configs=calloc((size_t)c->count,sizeof *c->configs);
    c->identities=calloc((size_t)total,sizeof *c->identities);
    if((c->count&&(!c->home_rows||!c->configs))||(total&&!c->identities))goto bad;
    *out=c;return 1;
bad:rh_catalog_free(c);return 0;
}
int rh_catalog_prepare(RhServiceCatalog *c,const RhRenderConfig *cfg){
    if(!c||!cfg)return 0;
    RhAutoRow policy[RH_HOME_MAX_ROWS];
    for(int i=0;i<c->count;i++){
        RhServiceRow *r=&c->rows[i];TipoFileira t;
        if(r->kind==RH_ROW_FOLDER)t=FILEIRA_CATALOGOS;
        else if(r->preference)t=reborn_tipoDaEscolha(r->preference);
        else if(r->kind==RH_ROW_CONTINUE||r->kind==RH_ROW_UPCOMING)t=FILEIRA_CONTINUE;
        else t=rh_catalog_profile(r->title);
        policy[i]=(RhAutoRow){r->key,r->title,r->catalog_id,r->count,r->preference,r->kind==RH_ROW_CATALOG,t};
    }
    rh_dynamic_auto(policy,c->count);
    int offset=0;
    for(int i=0;i<c->count;i++){
        RhServiceRow *r=&c->rows[i];TipoFileira t=policy[i].type;
        RhRowConfig *s=&c->configs[i];memset(s,0,sizeof *s);
        s->preference=r->preference;s->size_factor=r->size_milli/1000.0f;
        s->variant.mobile=cfg->mobile;s->variant.folder_shape=(RhFolderShape)r->shape;
        s->variant.folder_style=r->kind==RH_ROW_FOLDER&&r->preference?reborn_tipoDaEscolha(r->preference):FILEIRA_CATALOGOS;
        s->stacked=t==FILEIRA_TOP10;
        RhHomeRow *h=&c->home_rows[i];
        h->key=r->key;h->items=r->count?&c->identities[offset]:NULL;h->count=r->count;h->view_all=r->view_all||(s->stacked&&r->kind==RH_ROW_CATALOG&&r->count>0);
        for(int j=0;j<r->count;j++){
            RhServiceCard *p=&r->cards[j];c->identities[offset++]=(RhItemIdentity){p->id,p->type};
        }
        if(!rh_dynamic_measure_variant(&cfg->geometry,&s->variant,t,s->preference,s->size_factor,s->stacked,&h->geometry))return 0;
    }
    c->home=(RhHomeSnapshot){c->home_rows,c->count,cfg->geometry.hero_enabled&&c->hero_count>0,c->revision};return 1;
}
int rh_catalog_action(const RhServiceCatalog *c,int kind,int row,int col,RhServiceAction *out){
    if(!c||!out||kind<RH_ACTION_OPEN||(kind>RH_ACTION_STYLE&&kind!=RH_ACTION_CW_OPTION&&kind!=RH_ACTION_STYLE_APPLY&&kind!=RH_ACTION_TITLE_LIBRARY&&kind!=RH_ACTION_TITLE_WATCHED&&kind!=RH_ACTION_TITLE_REFRESH))return 0;
    if(row==-3){if(kind!=RH_ACTION_OPEN||col<0||col>=c->guide_count)return 0;}
    else if(row==-2){if(kind!=RH_ACTION_FOLDER||col<0||col>=c->streaming_count)return 0;}
    else if(row==-1){if(col<0||col>=c->hero_count||(kind!=RH_ACTION_HERO&&kind!=RH_ACTION_FOCUS&&kind!=RH_ACTION_TITLE_LIBRARY&&kind!=RH_ACTION_TITLE_WATCHED&&kind!=RH_ACTION_TITLE_REFRESH))return 0;}
    else if(kind==RH_ACTION_HERO)return 0;
    else {
        if(row<0||row>=c->count)return 0;
        const RhServiceRow *r=&c->rows[row];
        if(kind==RH_ACTION_LOAD||kind==RH_ACTION_MORE){if(col!=-1)return 0;
            if(kind==RH_ACTION_LOAD&&r->kind!=RH_ROW_LOADING)return 0;
            if(kind==RH_ACTION_MORE&&r->kind!=RH_ROW_CATALOG)return 0;
        } else if(kind==RH_ACTION_SEE_ALL){if((!r->view_all&&!(c->configs[row].stacked&&r->kind==RH_ROW_CATALOG))||col!=r->count)return 0;}
        else if(kind==RH_ACTION_STYLE_APPLY){
            int t=col/10000,m=col%10000;
            if(col<0||t<0||t>=FIL_TIPO_N||t==9||t==10||m<500||m>2700||
                (r->kind!=RH_ROW_CATALOG&&r->kind!=RH_ROW_FOLDER))return 0;
        }
        else if(kind==RH_ACTION_CW_OPTION){
            if(col<0||col/8>=r->count||col%8>4||(r->kind!=RH_ROW_CONTINUE&&r->kind!=RH_ROW_UPCOMING))return 0;
        }
        else if(col<0||col>=r->count)return 0;
        else if((kind==RH_ACTION_TITLE_LIBRARY||kind==RH_ACTION_TITLE_WATCHED||kind==RH_ACTION_TITLE_REFRESH)&&r->kind!=RH_ROW_CATALOG)return 0;
        else if(kind==RH_ACTION_FOLDER&&r->kind!=RH_ROW_FOLDER)return 0;
        else if(kind==RH_ACTION_CONTINUE&&r->kind!=RH_ROW_CONTINUE&&r->kind!=RH_ROW_UPCOMING)return 0;
        else if(kind==RH_ACTION_STYLE&&r->kind!=RH_ROW_CATALOG&&r->kind!=RH_ROW_FOLDER)return 0;
    }
    *out=(RhServiceAction){c->epoch,c->revision,kind,row,col};return 1;
}

int rh_catalog_preview_style(const RhServiceCatalog *c,int row,int preference,int milli,RhRowConfig *out,TipoFileira *type){
    if(!c||!out||!type||row<0||row>=c->count||preference<0||preference>=FIL_TIPO_N||preference==9||preference==10||milli<500||milli>2700)return 0;
    const RhServiceRow *target=&c->rows[row];
    if(target->kind!=RH_ROW_CATALOG&&target->kind!=RH_ROW_FOLDER)return 0;
    RhAutoRow policy[RH_HOME_MAX_ROWS];
    for(int i=0;i<c->count;i++){
        const RhServiceRow *r=&c->rows[i];int p=i==row?preference:r->preference;TipoFileira t;
        if(r->kind==RH_ROW_FOLDER)t=FILEIRA_CATALOGOS;
        else if(p)t=reborn_tipoDaEscolha(p);
        else if(r->kind==RH_ROW_CONTINUE||r->kind==RH_ROW_UPCOMING)t=FILEIRA_CONTINUE;
        else t=rh_catalog_profile(r->title);
        policy[i]=(RhAutoRow){r->key,r->title,r->catalog_id,r->count,p,r->kind==RH_ROW_CATALOG,t};
    }
    rh_dynamic_auto(policy,c->count);*type=policy[row].type;*out=c->configs[row];
    out->preference=preference;out->size_factor=milli/1000.f;out->stacked=*type==FILEIRA_TOP10;
    if(target->kind==RH_ROW_FOLDER)out->variant.folder_style=preference?reborn_tipoDaEscolha(preference):FILEIRA_CATALOGOS;
    return 1;
}
