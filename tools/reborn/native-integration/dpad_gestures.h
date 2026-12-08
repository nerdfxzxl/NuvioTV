#ifndef REBORN_DPAD_GESTURES_H
#define REBORN_DPAD_GESTURES_H
#include <stdint.h>
typedef enum { RB_UP, RB_DOWN, RB_LEFT, RB_RIGHT, RB_OK } RbKey;
typedef void (*RbEmit)(RbKey key, int down, void *user);
typedef struct {
    int active, second, moved, fired, last_tap, held;
    uint32_t start, last, release_at;
    float x, y, last_x, last_y;
} RbDpad;
/* Coordinates are normalized to the drawable. All calls are render-thread only.
 * A recognized long gesture is delivered as a REAL timed key pair, not a
 * synthetic instantaneous down/up, so Legacy's context-menu hold works. */
void rb_dpad_down(RbDpad *, float x, float y, uint32_t now);
void rb_dpad_move(RbDpad *, float x, float y, RbEmit, void *);
void rb_dpad_up(RbDpad *, float x, float y, uint32_t now, RbEmit, void *);
void rb_dpad_tick(RbDpad *, uint32_t now, uint32_t native_hold_ms, RbEmit, void *);
void rb_dpad_cancel(RbDpad *);
#endif
