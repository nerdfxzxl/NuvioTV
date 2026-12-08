#include "catalog_wire.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

typedef struct { const unsigned char *p; size_t left; } Reader;
static int read32(Reader *r, uint32_t *out) {
    if (r->left < 4) return 0;
    const unsigned char *p = r->p;
    *out = ((uint32_t)p[0]<<24)|((uint32_t)p[1]<<16)|((uint32_t)p[2]<<8)|p[3];
    r->p += 4; r->left -= 4; return 1;
}
static int read64(Reader *r, uint64_t *out) {
    uint32_t hi,lo;
    if (!read32(r,&hi)||!read32(r,&lo)) return 0;
    *out = ((uint64_t)hi<<32)|lo; return 1;
}
/* Strict UTF-8: reject NUL, overlongs, surrogates and partial codepoints. */
static int utf8(const unsigned char *p,size_t n) {
    for (size_t i=0;i<n;) {
        unsigned char a=p[i++];
        if (!a) return 0;
        if (a<128) continue;
        int k; uint32_t c,min;
        if (a>=0xc2&&a<=0xdf) { k=1;c=a&31;min=0x80; }
        else if (a>=0xe0&&a<=0xef) { k=2;c=a&15;min=0x800; }
        else if (a>=0xf0&&a<=0xf4) { k=3;c=a&7;min=0x10000; }
        else return 0;
        if (n-i<(size_t)k) return 0;
        while(k--) { a=p[i++]; if ((a&0xc0)!=0x80) return 0; c=(c<<6)|(a&63); }
        if(c<min||c>0x10ffff||(c>=0xd800&&c<=0xdfff)) return 0;
    }
    return 1;
}
static int str(Reader *r,char *out,size_t cap) {
    uint32_t n;
    if (!read32(r,&n)||n>=cap||n>r->left||!utf8(r->p,n)) return 0;
    memcpy(out,r->p,n);out[n]=0;r->p+=n;r->left-=n;return 1;
}
static int number(Reader *r,int max,int *out) {
    uint32_t v; if(!read32(r,&v)||v>(uint32_t)max) return 0;
    *out=(int)v;return 1;
}
static int token(const char *s) {
    if (!*s||!strcmp(s,".")||!strcmp(s,"..")) return 0;
    for(;*s;s++) if(!((*s>='A'&&*s<='Z')||(*s>='a'&&*s<='z')||
        (*s>='0'&&*s<='9')||*s=='_'||*s=='-'||*s=='.')) return 0;
    return 1;
}
static int art(Reader *r,const char *root,char *out,size_t cap) {
    char key[96];
    if(!str(r,key,sizeof key))return 0;
    if(!*key){out[0]=0;return 1;}
    if(!token(key))return 0;
    int n=snprintf(out,cap,"%s/%s",root,key);
    return n>=0&&(size_t)n<cap;
}
void reborn_catalog_free(RebornCatalog *out) {
    free(out->items);free(out->rows);memset(out,0,sizeof *out);
}
int reborn_catalog_decode(const unsigned char *data,size_t len,
    const char *root,RebornCatalog *out) {
    if(!data||!root||(!(!strcmp(root,"https://reborn.invalid/art"))&&root[0]!='/')||!out||len>REBORN_WIRE_MAX)return 0;
    RebornCatalog tmp={0};Reader r={data,len};uint32_t magic;
    if(!read32(&r,&magic)||magic!=0x524e4831||
       !read64(&r,&tmp.generation)||!read64(&r,&tmp.sequence)||
       !tmp.generation||!tmp.sequence||tmp.generation>INT64_MAX||tmp.sequence>INT64_MAX||
       !number(&r,CAT_FIL_MAX,&tmp.row_count)||!number(&r,CAT_MAX,&tmp.item_count))return 0;
    /* Minimum record size blocks allocations claimed by tiny malformed packets. */
    if((size_t)tmp.item_count>r.left/60||(size_t)tmp.row_count>r.left/20)return 0;
    tmp.items=calloc((size_t)tmp.item_count,sizeof(CatItem));
    tmp.rows=calloc((size_t)tmp.row_count,sizeof(CatFileira));
    if((tmp.item_count&&!tmp.items)||(tmp.row_count&&!tmp.rows))goto bad;
    int pos=0;
    for(int i=0;i<tmp.row_count;i++){
        CatFileira *row=&tmp.rows[i];
        if(!str(&r,row->chave,sizeof row->chave)||!token(row->chave)||
           !str(&r,row->titulo,sizeof row->titulo)||!str(&r,row->tipo,sizeof row->tipo)||
           !number(&r,1,&row->estado)||!number(&r,tmp.item_count-pos,&row->n)||
           (row->estado&&row->n))goto bad;
        for(int j=0;j<i;j++)if(!strcmp(tmp.rows[j].chave,row->chave))goto bad;
        row->ini=pos;
        for(int j=0;j<row->n;j++,pos++){
            CatItem *it=&tmp.items[pos];
            if(!str(&r,it->imdb,sizeof it->imdb)||!*it->imdb||
               !str(&r,it->tipo,sizeof it->tipo)||!*it->tipo||
               !str(&r,it->titulo,sizeof it->titulo)||
               !str(&r,it->genero,sizeof it->genero)||!str(&r,it->meta,sizeof it->meta)||
               !str(&r,it->sinopse,sizeof it->sinopse)||
               !art(&r,root,it->poster,sizeof it->poster)||
               !art(&r,root,it->backdrop,sizeof it->backdrop)||
               !art(&r,root,it->logo,sizeof it->logo)||
               !str(&r,it->nomeEpisodio,sizeof it->nomeEpisodio)||
               !number(&r,100,&it->nota)||!number(&r,100,&it->progresso)||
               !number(&r,100000,&it->temporada)||!number(&r,100000,&it->episodio)||
               !number(&r,100000,&it->restanteMin))goto bad;
            snprintf(it->backdropCatalogo,sizeof it->backdropCatalogo,"%s",it->backdrop);
            it->ranking=j+1;
        }
    }
    if(pos!=tmp.item_count||r.left)goto bad;
    *out=tmp;return 1;
bad:
    reborn_catalog_free(&tmp);return 0;
}
