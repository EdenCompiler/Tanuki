#include "fixed_step.h"
#include <math.h>
#include <string.h>
#define STEP (1.0/30.0)
void leaf_fixed_reset(LeafFixedStep *s){if(s)memset(s,0,sizeof *s);}
static void merge(Input *p,const Input *i){
    memcpy(p->down,i->down,sizeof p->down);
    for(unsigned n=0;n<KEY_COUNT;n++)p->pressed[n]|=i->pressed[n];
    p->quit|=i->quit;p->click|=i->click;p->attack|=i->attack;p->cast|=i->cast;
    p->interact|=i->interact;p->dodge|=i->dodge;p->mobile=i->mobile;
    p->mx=i->mx;p->my=i->my;
    p->mouse_dx+=i->mouse_dx;p->mouse_dy+=i->mouse_dy;
    p->touch_x=i->touch_x;p->touch_y=i->touch_y;p->touch_turn+=i->touch_turn;
    p->touch_origin_x=i->touch_origin_x;p->touch_origin_y=i->touch_origin_y;
    p->touch_buttons=i->touch_buttons;p->touch_stick=i->touch_stick;
    size_t old=0;while(old<sizeof p->text-1&&p->text[old])old++;
    size_t n=0;while(n<sizeof i->text&&i->text[n]&&old+n<sizeof p->text-1)n++;
    memcpy(p->text+old,i->text,n);p->text[old+n]=0;
}
unsigned leaf_fixed_offer(LeafFixedStep *s,const Input *i,double elapsed){
    if(!s||!i)return 0;merge(&s->pending,i);
    if(isfinite(elapsed)&&elapsed>0)s->accumulator+=fmin(elapsed,.25);
    if(s->accumulator>2*STEP){s->dropped++;s->accumulator=2*STEP;}
    return (unsigned)floor((s->accumulator+1e-10)/STEP);
}
bool leaf_fixed_take(LeafFixedStep *s,Input *i,float *dt){
    if(!s||!i||!dt||s->accumulator+1e-10<STEP)return false;
    *i=s->pending;*dt=(float)STEP;s->accumulator=fmax(0,s->accumulator-STEP);
    memset(s->pending.pressed,0,sizeof s->pending.pressed);
    s->pending.quit=s->pending.click=s->pending.attack=s->pending.cast=false;
    s->pending.interact=s->pending.dodge=false;
    s->pending.mouse_dx=s->pending.mouse_dy=s->pending.touch_turn=0;
    s->pending.text[0]=0;return true;
}
