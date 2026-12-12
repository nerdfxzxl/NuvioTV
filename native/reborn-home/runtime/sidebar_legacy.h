#ifndef RH_SIDEBAR_LEGACY_H
#define RH_SIDEBAR_LEGACY_H
/* Legacy src/menu.c:827-874,918-1018,1021-1059,1099-1119,
 * 1210-1403; src/menu.h:130-133, pinned 95576465.
 * Host route IDs differ; keep original order and dimensions.
 * Guide and Stats need real Android service destinations. */
#define RH_TV_PAINEL_X 38.0f
#define RH_TV_PAINEL_Y 38.0f
#define RH_TV_PAINEL_W 355.0f
#define RH_TV_RAIO 40.0f
#define RH_TV_CAB_H 120.0f
#define RH_TV_LINHA_H 79.0f
#define RH_TV_STREAM_HEADER 78.0f
#define RH_TV_STREAM_HINT 42.0f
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
static const int rh_tv_order[7]={6,0,5,1,3,2,4};
static const char *const rh_tv_names[6]={"Home","Explore","Library","Calendar","Settings","Search"};
static const char *const rh_tv_icons[6]={"abb4ed88a18ebee201dfc2f2c37aeb47b99418ad000000000000000000000000","6e8730551d2a431e9d9574da9dd01e3b827584d2000000000000000000000000","9d8d097db1ba9f439e1a6b284b1829e865a8db82000000000000000000000000","b3a91a3eab6d703df6238f34dbe47cbd265799e9000000000000000000000000","800779424ed30db480fb917630f6798fcdf586fa000000000000000000000000","a1a324331f2dfbfd864bb682d0445a44cbf81858000000000000000000000000"};
static inline int rh_tv_move(int mask,int current,int direction){
    int p=0;while(p<7&&rh_tv_order[p]!=current)p++;
    for(int i=p+direction;i>=0&&i<7;i+=direction)
        if(mask&(1<<rh_tv_order[i]))return rh_tv_order[i];
    return current;
}
static inline float rh_tv_layout(int mask,float ys[7]){
    for(int i=0;i<7;i++)ys[i]=-1;
    ys[6]=0;
    float y=RH_TV_CAB_H;
    for(int i=1;i<7;i++){
        int id=rh_tv_order[i];if(mask&(1<<id)){ys[id]=y;y+=RH_TV_LINHA_H;}
    }
    return y+RH_TV_PAD_BASE;
}
#endif
