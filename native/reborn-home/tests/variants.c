#include "dynamic_geometry.h"
#include "stage.h"
#include "layout.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
static int near(float a,float b){return fabsf(a-b)<0.02f;}
int main(void){
    RhGeometry g={1920,1080,198,1816,1,1,1,1,0,0,0,1};
    RhGeometryVariant v={0,0,0,0,FILEIRA_CATALOGOS,RH_FOLDER_SQUARE};
    RhRowGeometry r,q;
    assert(rh_dynamic_measure_variant(&g,&v,FILEIRA_CATALOGOS,FIL_TIPO_AUTO,1,0,&r));
    assert(near(r.width,322)&&near(r.height,322));
    v.folder_style=FILEIRA_TOP10_NUM;
    assert(rh_dynamic_measure_variant(&g,&v,FILEIRA_CATALOGOS,FIL_TIPO_RANKING,1,0,&r));
    assert(near(r.step,236)&&near(r.x_offset,0));
    v.social_style=2;v.social_invite=0;
    assert(rh_dynamic_measure_variant(&g,&v,FILEIRA_SOCIAL,FIL_TIPO_AUTO,1,0,&r)&&near(r.height,410));
    v.social_invite=1;
    assert(rh_dynamic_measure_variant(&g,&v,FILEIRA_SOCIAL,FIL_TIPO_AUTO,1,0,&r)&&near(r.height,312));
    v.stage_split=1;
    assert(rh_dynamic_stage_split(0,FILEIRA_PALCO)&&!rh_dynamic_stage_split(1,FILEIRA_PALCO));
    assert(near(rh_dynamic_variant_top(&g,&v),518)&&near(rh_dynamic_variant_gap(&g,&v),80));
    assert(rh_dynamic_measure_variant(&g,&v,FILEIRA_DESTAQUE,FIL_TIPO_DESTAQUE,1,0,&r)&&near(r.width,568));
    assert(rh_dynamic_measure_variant(&g,&v,FILEIRA_HEROI_DIVIDIDO,FIL_TIPO_HEROI_DIVIDIDO,1,0,&r));
    assert(r.height<=324.0f);
    assert(rh_dynamic_measure_variant(&g,&v,FILEIRA_POSTER_GRANDE,FIL_TIPO_POSTER_GRANDE_G,1,0,&r));
    assert(r.height<575 && r.width>0);
    assert(rh_dynamic_measure_variant(&g,&v,FILEIRA_PALCO,FIL_TIPO_PALCO,1,0,&r));
    RhRowGeometry rows[]={r,r};assert(near(rh_dynamic_variant_scroll_y(&g,&v,rows,2,1),64+r.total_height+80));
    float x0,x1,scale;rh_stage_card(&r,2,2,0,&x0,&scale);assert(near(scale,1));
    rh_stage_card(&r,2,3,0,&x1,&scale);assert(near(scale,NV_PALCO_VIZ)&&x1>x0+NV_PALCO_INFO_W);
    assert(rh_stage_nearest(&r,2,10,x1)==3 && rh_stage_extent(&r,2,10)>x1);
    RhStage st={0};rh_stage_step(&st,&g,&r,0,0,100,0);
    rh_stage_step(&st,&g,&r,3,0,110,0);assert(near(st.position,0));
    rh_stage_step(&st,&g,&r,3,0,250,0);assert(st.position>0&&st.position<3);
    float previous=st.position;rh_stage_step(&st,&g,&r,4,0,250,0);assert(near(st.position,previous));
    rh_stage_step(&st,&g,&r,4,0,630,0);assert(near(st.position,4)&&near(st.text,1));
    v.mobile=1;v.stage_split=0;g.width=1080;g.height=2400;g.content_x=48;g.content_right=1032;
    assert(rh_dynamic_measure_variant(&g,&v,FILEIRA_POSTER,FIL_TIPO_CARTAZ,1,0,&q)&&near(q.width,984*.28f));
    assert(near(rh_dynamic_variant_hero_push(&g,&v),536));
    assert(rh_dynamic_measure_variant(&g,&v,FILEIRA_DESTAQUE_QUADRADO,FIL_TIPO_DESTAQUE_QUADRADO_G,2,0,&q)&&q.width<=984*.9f+.02f);
    puts("PASS Legacy folder/social/portrait geometry, Stage/Split layout and Stage retargeting");
    return 0;
}
