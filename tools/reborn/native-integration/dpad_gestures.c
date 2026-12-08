#include "dpad_gestures.h"
#include <math.h>
#define DOUBLE_MS 300u
#define HOLD_MS 500u
#define TAP_SLOP .018f
#define SWIPE .045f
static float dist(float x,float y) { return fmaxf(fabsf(x),fabsf(y)); }
static void pulse(RbKey key,RbEmit emit,void *user) { emit(key,1,user); emit(key,0,user); }
void rb_dpad_down(RbDpad *s,float x,float y,uint32_t now) {
    if(s->held) return;
    s->second=s->last_tap && now-s->last<=DOUBLE_MS &&
        dist(x-s->last_x,y-s->last_y)<=.065f;
    s->last_tap=0; s->active=1; s->moved=0; s->fired=0;
    s->x=x; s->y=y; s->start=now;
}
void rb_dpad_move(RbDpad *s,float x,float y,RbEmit emit,void *user) {
    if(!s->active || s->fired || s->held) return;
    float dx=x-s->x,dy=y-s->y;
    if(dist(dx,dy)>TAP_SLOP) s->moved=1;
    if(dist(dx,dy)>=SWIPE) {
        s->fired=1; s->last_tap=0;
        pulse(fabsf(dx)>fabsf(dy)?(dx>0?RB_RIGHT:RB_LEFT):(dy>0?RB_DOWN:RB_UP),emit,user);
    }
}
void rb_dpad_tick(RbDpad *s,uint32_t now,uint32_t native_hold_ms,RbEmit emit,void *user) {
    if(s->held && (int32_t)(now-s->release_at)>=0) {
        s->held=0; emit(RB_OK,0,user);
    }
    if(s->active && s->second && !s->moved && !s->fired && now-s->start>=HOLD_MS) {
        s->fired=1; s->held=1; s->release_at=now+native_hold_ms+32u;
        emit(RB_OK,1,user);
    }
}
void rb_dpad_up(RbDpad *s,float x,float y,uint32_t now,RbEmit emit,void *user) {
    if(!s->active) return;
    rb_dpad_move(s,x,y,emit,user);
    if(!s->fired && !s->moved) {
        if(s->second) pulse(RB_OK,emit,user);
        else if(now-s->start<HOLD_MS) {
            s->last_tap=1; s->last=now; s->last_x=x; s->last_y=y;
        }
    }
    s->active=0;
}
void rb_dpad_cancel(RbDpad *s) {
    /* A committed timed OK must still receive its matching release. */
    s->active=0; s->last_tap=0; s->second=0;
}
