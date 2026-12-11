#include "gesture.h"
#include <math.h>
#include <string.h>
/* Adapted from Legacy main.c phoneRemoteGesture/phoneRemoteRepeat.
 * Original thresholds, balanced direction pulses, repeat flags and held OK.
 * The host cancels/reset after all pointers lift, on focus/mode/lifecycle loss. */
static void pulse(RhEmit emit, void *u, RhKey key, int repeat) {
  emit(u,key,1,repeat); emit(u,key,0,0);
}
void rh_gesture_cancel(RhGesture *g, RhEmit emit, void *u) {
  if (g->second_tap) emit(u,RH_OK,0,0);
  memset(g,0,sizeof *g);
}
void rh_gesture_event(RhGesture *g,int enabled,RhTouch event,int64_t finger,
                      float x,float y,uint32_t now,RhEmit emit,void *u) {
  if (!enabled || event==RH_TOUCH_CANCEL) { rh_gesture_cancel(g,emit,u); return; }
  if (g->blocked) return;
  if (event==RH_TOUCH_DOWN) {
    if (g->finger_down) {
      rh_gesture_cancel(g,emit,u); g->blocked=1; return;
    }
    g->finger=finger; g->finger_down=1;
    g->start_x=x; g->start_y=y; g->direction=RH_NONE;
    g->second_tap=g->tap_valid && now-g->last_tap<430u &&
      fabsf(x-g->tap_x)<0.07f && fabsf(y-g->tap_y)<0.07f;
    if (g->second_tap) { g->tap_valid=0; emit(u,RH_OK,1,0); }
    return;
  }
  if (!g->finger_down || finger!=g->finger) return;
  if (event==RH_TOUCH_MOVE) {
    if (g->second_tap) return;
    float dx=x-g->start_x,dy=y-g->start_y;
    if (fabsf(dx)>0.048f || fabsf(dy)>0.048f) {
      RhKey dir=fabsf(dx)>fabsf(dy) ? (dx>0?RH_RIGHT:RH_LEFT) : (dy>0?RH_DOWN:RH_UP);
      if (dir!=g->direction) {
        g->direction=dir; g->tap_valid=0;
        pulse(emit,u,dir,0); g->next_repeat=now+300u;
      }
    }
    return;
  }
  if (event==RH_TOUCH_UP) {
    if (g->second_tap) { emit(u,RH_OK,0,0); g->second_tap=0; g->tap_valid=0; }
    else if (g->direction==RH_NONE) { g->tap_valid=1; g->last_tap=now; g->tap_x=g->start_x; g->tap_y=g->start_y; }
    g->finger_down=0; g->direction=RH_NONE;
  }
}
void rh_gesture_tick(RhGesture *g,int enabled,uint32_t now,RhEmit emit,void *u) {
  if (!enabled) { rh_gesture_cancel(g,emit,u); return; }
  if (!g->finger_down || g->direction==RH_NONE || g->blocked) return;
  if ((int32_t)(now-g->next_repeat)>=0) {
    pulse(emit,u,g->direction,1); g->next_repeat=now+88u;
  }
}
