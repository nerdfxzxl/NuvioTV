#include "dynamic_policy.h"
#include "expansion.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
static int near(float a,float b){return fabsf(a-b)<0.02f;}
int main(void) {
    assert(rh_catalog_profile("Top 100 Movies")==FILEIRA_TOP10);
    /* Preserve the actual Legacy keyword table, not an invented English alias. */
    assert(rh_catalog_profile("Filmografia")==FILEIRA_LINHA_TEMPO);
    assert(rh_catalog_profile("Timeline")==FILEIRA_LINHA_TEMPO);
    assert(rh_catalog_profile("Filmography")==FILEIRA_NORMAL);
    assert(rh_catalog_profile("Netflix")==FILEIRA_SERVICO);
    assert(rh_catalog_profile("Oscar winners")==FILEIRA_COLECAO);
    RhAutoRow rows[]={
        {"continue_watching","Continue","",7,0,0,FILEIRA_NORMAL},
        {"a","Christopher Nolan","a",8,0,1,FILEIRA_NORMAL},
        {"b","Trending","b",9,0,1,FILEIRA_NORMAL},
        {"c","Popular","c",9,0,1,FILEIRA_NORMAL},
        {"d","Other","d",8,0,1,FILEIRA_NORMAL},
        {"e","Top 10","e",10,FIL_TIPO_TOP10,1,FILEIRA_TOP10},
        {"f","Empty","f",0,0,1,FILEIRA_NORMAL}
    };
    rh_dynamic_auto(rows,7);
    assert(rows[0].type==FILEIRA_NORMAL && rows[1].type==FILEIRA_NORMAL);
    assert(rows[2].type==FILEIRA_TOP10_NUM && rows[3].type==FILEIRA_NORMAL);
    assert(rows[4].type==FILEIRA_LARGA && rows[5].type==FILEIRA_TOP10 && rows[6].type==FILEIRA_NORMAL);
    assert(rh_expansion_allowed(FILEIRA_POSTER,1,0,1));
    assert(!rh_expansion_allowed(FILEIRA_NORMAL,1,0,1));
    assert(!rh_expansion_allowed(FILEIRA_POSTER,0,1,1));
    RhGeometry g={1920,1080,198,1816,1,1,1,1,0,0,0,1}; RhRowGeometry r;
    assert(rh_dynamic_measure(&g,FILEIRA_POSTER,FIL_TIPO_CARTAZ,1,0,&r));
    RhExpansion s; RhCardAnim cards[3]={0};rh_expansion_reset(&s);
    rh_expansion_retarget(&s,cards,3,0,1,100);
    for(int i=0;i<3;i++) rh_expansion_step(&s,&cards[i],0,i,i==1,205,1.0f/60.0f,0);
    assert(near(cards[1].open,.5f) && cards[0].open==0);
    float left=rh_expansion_left(&r,cards,3,1,1,1),offset=-left;
    RhCardRect a=rh_expansion_rect(&r,&cards[0],0,0,1,1,&offset);
    RhCardRect b=rh_expansion_rect(&r,&cards[1],r.step,0,1,1,&offset);
    RhCardRect c=rh_expansion_rect(&r,&cards[2],2*r.step,0,1,1,&offset);
    assert(a.x<0 && b.w>r.width && c.x>2*r.step);
    assert(near(b.x-(a.x+a.w),r.gap) && near(c.x-(b.x+b.w),r.gap));
    rh_expansion_retarget(&s,cards,3,0,2,205);
    rh_expansion_step(&s,&cards[1],0,1,0,205,0,0);
    assert(near(cards[1].open,.5f));
    rh_expansion_step(&s,&cards[1],0,1,0,415,1.0f/60.0f,0);
    rh_expansion_step(&s,&cards[2],0,2,1,415,1.0f/60.0f,0);
    assert(cards[1].open==0 && cards[2].open==1);
    rh_expansion_retarget(&s,cards,3,-1,-1,420);
    rh_expansion_step(&s,&cards[2],0,2,0,420,0,1);
    assert(cards[2].open==0 && cards[2].focus==0);
    puts("PASS original Dynamic AUTO policy and retargetable expansion geometry");
    return 0;
}
