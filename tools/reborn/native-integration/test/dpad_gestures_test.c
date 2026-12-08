#include "dpad_gestures.h"
#include <assert.h>
#include <stdio.h>
static int count;
static RbKey keys[32];
static int downs[32];
static void emit(RbKey k,int d,void *u) { (void)u; assert(count<32); keys[count]=k; downs[count++]=d; }
int main(void) {
    RbDpad s={0};
    rb_dpad_down(&s,.5f,.5f,100); rb_dpad_up(&s,.5f,.5f,130,emit,0);
    assert(count==0);
    rb_dpad_down(&s,.5f,.5f,200); rb_dpad_up(&s,.5f,.5f,240,emit,0);
    assert(count==2 && keys[0]==RB_OK && downs[0] && !downs[1]);
    rb_dpad_down(&s,.5f,.5f,500); rb_dpad_move(&s,.6f,.51f,emit,0);
    rb_dpad_up(&s,.6f,.51f,550,emit,0);
    assert(count==4 && keys[2]==RB_RIGHT);
    rb_dpad_down(&s,.5f,.5f,1000); rb_dpad_up(&s,.5f,.5f,1050,emit,0);
    rb_dpad_down(&s,.5f,.5f,1200); rb_dpad_tick(&s,1699,700,emit,0);
    assert(count==4);
    rb_dpad_tick(&s,1700,700,emit,0); assert(count==5 && keys[4]==RB_OK && downs[4]);
    rb_dpad_up(&s,.5f,.5f,1800,emit,0); assert(count==5);
    rb_dpad_tick(&s,2399,700,emit,0); assert(count==5);
    rb_dpad_tick(&s,2432,700,emit,0); assert(count==6 && !downs[5]);
    rb_dpad_down(&s,.5f,.5f,2500); rb_dpad_cancel(&s);
    rb_dpad_up(&s,.5f,.5f,2550,emit,0); assert(count==6);
    puts("D-pad gesture contract passed"); return 0;
}
