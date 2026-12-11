#include "shader_bank.h"
#include <stdio.h>
#define NV_GLSL_PREFIXO "precision mediump float;\n"
#include "legacy_shaders.inc"
const char *rh_vertex_source(void){return VS;}
int rh_shader_sdf(GfxModo mode){return (unsigned)mode<GFX_NMODOS?PRECISA[mode].sdf:0;}
size_t rh_fragment_source(GfxModo mode,char *out,size_t cap){
    if((unsigned)mode>=GFX_NMODOS||!out||!cap)return 0;
    const char *body=FS_CORPO[mode==GFX_CARD_HERO?GFX_CARD:mode];
    if(!body)return 0;
    int n=snprintf(out,cap,"%s%s%s%s%s",FS_CABECA,mode==GFX_CARD_HERO?"#define HERO_CARD\n":"",
        PRECISA[mode].sdf?FS_SDF:"",PRECISA[mode].cover?FS_COVER:"",body);
    return n>0&&(size_t)n<cap?(size_t)n:0;
}
