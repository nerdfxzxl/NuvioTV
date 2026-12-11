#ifndef REBORN_HOME_GESTURE_H
#define REBORN_HOME_GESTURE_H
#include <stdint.h>
typedef enum { RH_NONE, RH_LEFT, RH_RIGHT, RH_UP, RH_DOWN, RH_OK } RhKey;
typedef enum { RH_TOUCH_DOWN, RH_TOUCH_MOVE, RH_TOUCH_UP, RH_TOUCH_CANCEL } RhTouch;
typedef void (*RhEmit)(void *user, RhKey key, int down, int repeat);
typedef struct {
  int finger_down, second_tap, blocked, tap_valid;
  int64_t finger;
  float start_x, start_y, tap_x, tap_y;
  uint32_t last_tap, next_repeat;
  RhKey direction;
} RhGesture;
void rh_gesture_event(RhGesture *g, int enabled, RhTouch event, int64_t finger,
                      float x, float y, uint32_t now, RhEmit emit, void *user);
void rh_gesture_tick(RhGesture *g, int enabled, uint32_t now, RhEmit emit, void *user);
void rh_gesture_cancel(RhGesture *g, RhEmit emit, void *user);
#endif
