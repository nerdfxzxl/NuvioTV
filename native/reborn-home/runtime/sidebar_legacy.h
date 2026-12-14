#ifndef RH_SIDEBAR_LEGACY_H
#define RH_SIDEBAR_LEGACY_H
#include <stddef.h>
/* Legacy src/menu.c:827-874,918-1018,1021-1059,1099-1119,
 * 1210-1403; src/menu.h:130-133, pinned 95576465.
 * Host route IDs differ; keep original order and dimensions.
 * Guide and Stats use the configured Android channel/history services. */
#define RH_TV_PAINEL_X 38.0f
#define RH_TV_PAINEL_Y 38.0f
#define RH_TV_PAINEL_W 355.0f
#define RH_TV_RAIO 40.0f
#define RH_TV_CAB_H 120.0f
#define RH_TV_LINHA_H 79.0f
#define RH_TV_STREAM_HEADER 78.0f
#define RH_TV_STREAM_HINT 76.0f
#define RH_TV_STREAM_DUR .42f
#define RH_TV_STREAM_STEP .05f
#define RH_TV_STREAM_DY 22.f
#define RH_TV_STREAM_HEIGHT_SPEED 10.f
#define RH_TV_PILULA_H 74.0f
#define RH_TV_PAD_X 18.0f
#define RH_TV_PAD_BASE 14.0f
#define RH_TV_ICONE 28.0f
#define RH_TV_COL_CX 32.0f
#define RH_TV_ROT_X 66.0f
#define RH_TV_AVATAR 44.0f
#define RH_TV_CHIP 46.0f
#define RH_TV_FOCO_CRESC 3.0f
#define RH_TV_MIOLO_MIN .88f
#define RH_TV_MOLA_ABRE 13.0f
#define RH_TV_MOLA_FECHA 17.0f
#define RH_TV_MOLA_PILULA 10.0f
#define RH_TV_MOLA_ROLAR 14.0f
enum {RH_TV_GUIDE=7,RH_TV_STATS=8,RH_TV_COUNT=9,RH_TV_STREAM_FIRST=9};
static const int rh_tv_order[RH_TV_COUNT]={6,0,5,1,7,3,2,8,4};
static const char *const rh_tv_names[RH_TV_COUNT]={"Home","Explore","Library","Calendar","Settings","Search","Profile","TV Guide","Profile & Stats"};
static const char *const rh_tv_icons[RH_TV_COUNT]={"abb4ed88a18ebee201dfc2f2c37aeb47b99418ad000000000000000000000000","6e8730551d2a431e9d9574da9dd01e3b827584d2000000000000000000000000","9d8d097db1ba9f439e1a6b284b1829e865a8db82000000000000000000000000","b3a91a3eab6d703df6238f34dbe47cbd265799e9000000000000000000000000","800779424ed30db480fb917630f6798fcdf586fa000000000000000000000000","a1a324331f2dfbfd864bb682d0445a44cbf81858000000000000000000000000",NULL,"2e97a2c7e277f19104ec8be2fefb4df23bf9c095000000000000000000000000","a441d6bcd00f9d777adf40c930b4a8c3ddf64bb2000000000000000000000000"};
static inline int rh_tv_move(int mask,int current,int direction){
    int p=0;while(p<RH_TV_COUNT&&rh_tv_order[p]!=current)p++;
    for(int i=p+direction;i>=0&&i<RH_TV_COUNT;i+=direction)
        if(mask&(1<<rh_tv_order[i]))return rh_tv_order[i];
    return current;
}
static inline float rh_tv_layout(int mask,float ys[RH_TV_COUNT]){
    for(int i=0;i<RH_TV_COUNT;i++)ys[i]=-1;
    ys[6]=0;
    float y=RH_TV_CAB_H;
    for(int i=1;i<RH_TV_COUNT;i++){
        int id=rh_tv_order[i];if(mask&(1<<id)){ys[id]=y;y+=RH_TV_LINHA_H;}
    }
    return y+RH_TV_PAD_BASE;
}
#endif
