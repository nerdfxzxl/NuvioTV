#include "focus.h"
#include "layout.h"
#include "anim.h"
#include "row_style.h"
#include "gesture.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
typedef struct { RhKey key; int down,repeat; } Event;
typedef struct { Event e[64]; int n; } Trace;
static void record(void *u,RhKey key,int down,int repeat) {
  Trace *t=u; assert(t->n<64); t->e[t->n++]=(Event){key,down,repeat};
}
static void test_event(Trace *t,int i,RhKey key,int down,int repeat) {
  assert(i<t->n && t->e[i].key==key && t->e[i].down==down && t->e[i].repeat==repeat);
}
static void focus_and_layout(void) {
  Foco f; int rows[]={8,0,3,10};
  focus_iniciar(&f,4,rows);
  for(int i=0;i<5;i++) assert(focus_mover(&f,1,0));
  assert(focus_mover(&f,0,1) && focus_indice(&f,2,0));
  assert(focus_mover(&f,1,0));
  assert(focus_mover(&f,0,-1) && focus_indice(&f,0,5));
  assert(focus_mover(&f,0,1) && focus_indice(&f,2,1));
  layout_modo_definir(0); layout_tela_definir(2400,1080);
  assert(NV_TELA_W==1920 && NV_TELA_H==1080);
  layout_modo_definir(1); assert(NV_TELA_W==2400 && NV_TELA_H==1080);
  layout_tela_definir(1080,2400); assert(NV_TELA_W==1080 && NV_TELA_H==2400);
  layout_tela_definir(0,0); assert(NV_TELA_H==2400);
  layout_modo_definir(0); assert(NV_TELA_W==1920 && NV_TELA_H==1080);
}
static void style_and_anim(void) {
  assert(FIL_TIPO_N==20 && FIL_TAM_N==3);
  for(int i=0;i<FIL_TIPO_N;i++) {
    assert(strlen(reborn_style_english(i)) && strlen(fil_tipo_rotulo(i)));
    for(int j=0;j<i;j++) assert(strcmp(reborn_style_english(i),reborn_style_english(j)));
    assert(fil_tipo_fator(i)>0);
  }
  assert(reborn_tipoDaEscolha(FIL_TIPO_CARTAZ)==FILEIRA_POSTER);
  assert(reborn_tipoDaEscolha(FIL_TIPO_DESTAQUE_QUADRADO_M)==FILEIRA_DESTAQUE_QUADRADO);
  assert(reborn_tipoDaEscolha(FIL_TIPO_POSTER_GRANDE_G)==FILEIRA_POSTER_GRANDE);
  assert(reborn_tipoDaEscolha(FIL_TIPO_HEROI_DIVIDIDO)==FILEIRA_HEROI_DIVIDIDO);
  assert(fil_tipo_fator(FIL_TIPO_DESTAQUE_QUADRADO_G)==1.5f);
  assert(fil_tipo_fator(FIL_TIPO_POSTER_GRANDE_P)==0.8f);
  assert(fil_tam_escala(FIL_TAM_COMPACTO)==0.85f);
  float x=0,v=0;
  x=anim_mola2(&v,x,100,1.0f/60.0f,NV_MOLA2_SCROLL);
  assert(x>0 && x<100 && v>0);
  for(int i=0;i<60;i++) x=anim_mola2(&v,x,200,1.0f/60.0f,NV_MOLA2_SCROLL);
  assert(x>199 && x<=200);
  x=anim_mola2_reduzida(&v,x,0,1.0f/60.0f,NV_MOLA2_SCROLL,1);
  assert(x==0 && v==0);
}
static void gestures(void) {
  RhGesture g={0}; Trace t={0};
  const float x[]={.6f,.4f,.5f,.5f},y[]={.5f,.5f,.4f,.6f};
  const RhKey k[]={RH_RIGHT,RH_LEFT,RH_UP,RH_DOWN};
  for(int i=0;i<4;i++) {
    rh_gesture_cancel(&g,record,&t); t.n=0;
    rh_gesture_event(&g,1,RH_TOUCH_DOWN,1,.5f,.5f,10,record,&t);
    rh_gesture_event(&g,1,RH_TOUCH_MOVE,1,x[i],y[i],20,record,&t);
    assert(t.n==2); test_event(&t,0,k[i],1,0); test_event(&t,1,k[i],0,0);
    rh_gesture_tick(&g,1,319,record,&t); assert(t.n==2);
    rh_gesture_tick(&g,1,320,record,&t); assert(t.n==4); test_event(&t,2,k[i],1,1);
    rh_gesture_tick(&g,1,407,record,&t); assert(t.n==4);
    rh_gesture_tick(&g,1,408,record,&t); assert(t.n==6); test_event(&t,4,k[i],1,1);
    rh_gesture_event(&g,1,RH_TOUCH_UP,1,x[i],y[i],409,record,&t);
    rh_gesture_tick(&g,1,999,record,&t); assert(t.n==6);
  }
  rh_gesture_cancel(&g,record,&t);t.n=0;
  rh_gesture_event(&g,1,RH_TOUCH_DOWN,1,.5f,.5f,100,record,&t);
  rh_gesture_event(&g,1,RH_TOUCH_UP,1,.5f,.5f,110,record,&t); assert(t.n==0);
  rh_gesture_event(&g,1,RH_TOUCH_DOWN,1,.5f,.5f,200,record,&t);
  test_event(&t,0,RH_OK,1,0);
  rh_gesture_event(&g,1,RH_TOUCH_MOVE,1,.9f,.9f,300,record,&t);
  rh_gesture_tick(&g,1,1200,record,&t); assert(t.n==1);
  rh_gesture_event(&g,1,RH_TOUCH_UP,1,.9f,.9f,1300,record,&t);
  assert(t.n==2);test_event(&t,1,RH_OK,0,0);
  rh_gesture_event(&g,1,RH_TOUCH_DOWN,1,.5f,.5f,1400,record,&t);
  rh_gesture_event(&g,1,RH_TOUCH_UP,1,.5f,.5f,1410,record,&t);
  rh_gesture_event(&g,1,RH_TOUCH_DOWN,1,.5f,.5f,1420,record,&t);
  rh_gesture_event(&g,1,RH_TOUCH_DOWN,2,.5f,.5f,1430,record,&t);
  assert(t.n==4);test_event(&t,3,RH_OK,0,0);
  rh_gesture_tick(&g,1,2000,record,&t);assert(t.n==4);
  rh_gesture_cancel(&g,record,&t);
}
int main(void) {
  focus_and_layout(); style_and_anim(); gestures();
  puts("PASS original layout, focus, 20 style IDs, animation and held gesture traces");
  return 0;
}
