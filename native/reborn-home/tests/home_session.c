#include "home_session.h"
#include <assert.h>
#include <stdio.h>
static RhHomeSession s;
int main(void){
    RhGeometry g={1920,1080,198,1816,1,1,1,1,0,0,0,1};
    RhRowGeometry narrow,wide;
    assert(rh_dynamic_measure(&g,FILEIRA_POSTER,FIL_TIPO_CARTAZ,1,0,&narrow));
    assert(rh_dynamic_measure(&g,FILEIRA_DESTAQUE,FIL_TIPO_DESTAQUE,1,0,&wide));
    const RhItemIdentity a[]={{"A","movie"},{"B","movie"},{"B","series"},{"C","movie"},{"D","movie"}};
    const RhItemIdentity b[]={{"X","movie"},{"Y","movie"},{"Z","movie"}};
    const RhHomeRow rows[]={{"a",a,5,0,narrow},{"empty",NULL,0,0,narrow},{"b",b,3,1,wide}};
    RhHomeSnapshot p={rows,3,1,1};
    rh_home_reset(&s);assert(rh_home_publish(&s,&p));assert(s.hero_focus);
    rh_home_step(&s,&g,0,0.016f,1);assert(s.scroll_y==-1012);
    assert(rh_home_key(&s,RH_NAV_DOWN,0,0)==RH_HOME_MOVED && !s.hero_focus);
    for(int i=0;i<3;i++) assert(rh_home_key(&s,RH_NAV_RIGHT,0,0)==RH_HOME_MOVED);
    assert(rh_home_key(&s,RH_NAV_DOWN,0,0)==RH_HOME_MOVED && s.focus.fileira==2 && s.focus.coluna==1);
    assert(rh_home_key(&s,RH_NAV_UP,0,0)==RH_HOME_MOVED && s.focus.fileira==0);
    assert(s.focus.coluna==4); /* wide center 1000 is closest to narrow center 1050 */
    assert(rh_home_key(&s,RH_NAV_LEFT,0,0)==RH_HOME_MOVED && s.focus.coluna==3);
    assert(rh_home_key(&s,RH_NAV_LEFT,0,0)==RH_HOME_MOVED && s.focus.coluna==2);
    rh_home_release(&s,RH_NAV_LEFT);
    const RhItemIdentity changed[]={{"B","movie"},{"A","movie"},{"C","movie"},{"D","movie"},{"B","series"}};
    const RhHomeRow reordered[]={{"b",b,3,1,wide},{"a",changed,5,0,narrow}};
    RhHomeSnapshot next={reordered,2,1,2};
    assert(rh_home_publish(&s,&next) && s.focus.fileira==1 && s.focus.coluna==4);
    assert(!rh_home_publish(&s,&p) && s.focus.coluna==4);
    assert(rh_home_key(&s,RH_NAV_BACK,0,0)==RH_HOME_MOVED && s.focus.coluna==0 && !s.hero_focus);
    RhHomeSnapshot next2={rows,3,1,3};
    assert(rh_home_publish(&s,&next2) && s.focus.fileira==0 && s.focus.coluna==0);
    assert(rh_home_key(&s,RH_NAV_RIGHT,0,0)==RH_HOME_MOVED);
    assert(rh_home_key(&s,RH_NAV_LEFT,0,0)==RH_HOME_MOVED);
    assert(rh_home_key(&s,RH_NAV_LEFT,1,0)==RH_HOME_NONE);
    assert(rh_home_key(&s,RH_NAV_LEFT,0,0)==RH_HOME_NONE);
    rh_home_release(&s,RH_NAV_LEFT);
    assert(rh_home_key(&s,RH_NAV_LEFT,0,0)==RH_HOME_MENU);
    assert(rh_home_key(&s,RH_NAV_BACK,0,0)==RH_HOME_MOVED && s.hero_focus);
    assert(rh_home_key(&s,RH_NAV_BACK,0,0)==RH_HOME_BACK_AT_ROOT);
    const RhHomeRow duplicate[]={rows[0],rows[0]};
    RhHomeSnapshot bad={duplicate,2,1,4};assert(!rh_home_publish(&s,&bad));
    RhHomeSnapshot empty={NULL,0,1,4};assert(rh_home_publish(&s,&empty));
    assert(rh_home_key(&s,RH_NAV_DOWN,0,0)==RH_HOME_NONE);
    rh_home_reset(&s);assert(rh_home_publish(&s,&p) && s.hero_focus && s.focus.coluna==0);
    puts("PASS session identity, generation rejection, spatial navigation, Back and held Left");
    return 0;
}
