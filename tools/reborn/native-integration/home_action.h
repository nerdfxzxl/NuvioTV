#ifndef REBORN_HOME_ACTION_H
#define REBORN_HOME_ACTION_H
#include <stdint.h>
typedef struct {
    uint64_t generation, sequence;
    int kind, season, episode;
    char row[192], id[64], type[8];
} RbHomeAction;
enum { RB_ACTION_OPEN=1, RB_ACTION_RESUME=2, RB_ACTION_MENU=3 };
/* Single pending user action, acknowledged by the consuming shell. */
int rb_action_offer(const RbHomeAction *);
int rb_action_take(RbHomeAction *);
void rb_action_clear(void);
#endif
