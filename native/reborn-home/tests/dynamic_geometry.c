#include "dynamic_geometry.h"
#include "layout.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
static int near(float a,float b){return fabsf(a-b)<0.01f;}
int main(void){
    const RhGeometry g={1920,1080,198,1816,1,1,1,1,0,0,0,1};
    RhRowGeometry rows[20];
    for(int i=1;i<FIL_TIPO_N;i++){
        assert(rh_dynamic_measure(&g,reborn_tipoDaEscolha(i),i,1,i==FIL_TIPO_TOP10,&rows[i]));
        assert(rows[i].width>0 && rows[i].height>0 && rows[i].step>=rows[i].width*0.66f);
    }
    assert(near(rows[FIL_TIPO_CARTAZ].width,NV_CARD_W));
    assert(near(rows[FIL_TIPO_DESTAQUE].width,NV_DIN_DEST_W));
    assert(near(rows[FIL_TIPO_DESTAQUE_QUADRADO_G].height,607.5f));
    assert(near(rows[FIL_TIPO_POSTER_GRANDE_G].height,575.0f));
    assert(near(rows[FIL_TIPO_HEROI].width,1618.0f));
    assert(near(rows[FIL_TIPO_TOP10].width,680.0f));
    assert(near(rows[FIL_TIPO_RANKING].gap,NV_CARD_GAP+NV_TOP10_NUM_FAIXA));
    RhRowGeometry normal=rows[FIL_TIPO_CARTAZ],list[]={normal,normal,normal,normal,normal};
    assert(near(rh_dynamic_center(&g,list,5,0),0));
    assert(near(rh_dynamic_center(&g,list,5,1),155));
    assert(near(rh_dynamic_center(&g,list,5,4),1158));
    assert(near(rh_dynamic_center(&g,list,1,0),0));
    assert(near(rh_dynamic_hero_push(&g),1012));
    assert(near(rh_dynamic_hero_y(&g,-1012),0));
    assert(near(rh_dynamic_hero_y(&g,0),-1012));
    assert(near(rh_dynamic_horizontal(&g,&normal,0,0,0,0),0));
    assert(rh_dynamic_horizontal(&g,&normal,7,0,1,0)>rh_dynamic_horizontal(&g,&normal,7,0,0,0));
    assert(rh_dynamic_fade(&normal,-500)==0 && rh_dynamic_fade(&normal,100)==1);
    float v=0,x=rh_dynamic_scroll_step(&v,0,155,1.0f/60.0f,0);
    assert(x>0 && x<155 && v>0);
    puts("PASS Dynamic TV/landscape row geometry, centering, expansion overhang, fade and hero geometry");
    return 0;
}
