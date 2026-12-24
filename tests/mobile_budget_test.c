#include "Leaf/mobile_budget.h"
#include <assert.h>
#include <stdio.h>
int main(void){
    LeafMobileBudget b={0};
    for(int i=0;i<15;i++)leaf_mobile_budget_update(&b,.033f,31,27,0,true);
    assert(b.level==0);
    leaf_mobile_budget_update(&b,.1f,170,30,0,true);assert(b.level==0);
    for(int i=0;i<120;i++)leaf_mobile_budget_update(&b,.05f,76,101,1,true);
    assert(b.level==3&&leaf_mobile_scenery_budget(false,b.level)==17500);
    for(int i=0;i<200;i++)leaf_mobile_budget_update(&b,.05f,29,25,0,true);
    assert(b.level==3);
    for(int i=0;i<1400;i++)leaf_mobile_budget_update(&b,.05f,29,25,0,true);
    assert(b.level==0);leaf_mobile_budget_update(&b,.016f,28,25,3,true);assert(b.level>=2);
    assert(leaf_mobile_budget_update(&b,.016f,28,25,3,false)==0);
    puts("Adaptive mobile governor: sustained pressure, isolated hitch, cooldown hysteresis, thermal and opt-out passed.");return 0;
}
