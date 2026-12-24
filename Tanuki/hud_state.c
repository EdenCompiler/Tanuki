#include "hud_state.h"
#include "story.h"
#include "journal.h"
#include "magic.h"
#include "landmarks.h"
#include <stdio.h>
#include <string.h>
bool hud_living_world(const Game *g,bool classic){
    return g->mode==STORY&&!classic&&(!g->pilgrimage.enabled||(g->terrain->reference_grid&&g->pilgrimage.witness&&!pilgrimage_witness_demo(&g->pilgrimage)));
}
bool hud_has_goal(const Game *g,Vec3 *goal){
    if(g->terrain->reference_grid)return journal_objective_target(g,goal);
    if(!g->pilgrimage.enabled||g->pilgrimage.finished)return false;
    if(goal)*goal=pilgrimage_target(g,&g->pilgrimage);
    return true;
}
void hud_health(const Game *g,int *current,int *maximum){
    /* Source heroes display 8 life units, one extra for each glyph rank.
       The native combat body stays normalized to 100 in exploration. */
    int cap=source_hero_hearts(g);
    if(current)*current=(int)ceilf(cap*clampf(g->hero.hp/100.f,0,1)-.00001f);
    if(maximum)*maximum=cap;
}
void hud_life_clock(float clock,int *day,int *hour,int *minute){
    float t=isfinite(clock)?fmaxf(0,clock):0;
    int mins=(int)floorf(1440.f*(fmodf(t,120.f)/120.f));
    if(day)*day=1+(int)floorf(t/120.f);
    if(hour)*hour=mins/60;
    if(minute)*minute=mins%60;
}
void hud_spell_label(const Game *g,int slot,char label[32]){
    if(slot<0||slot>=5){snprintf(label,32,"Empty");return;}
    const Hero *h=&g->hero;const char *src=h->spell_slots[slot];
    if(!*src){
        const char *locked[]={"Empty",g->pilgrimage.enabled?"R2 Bloom":"R3 Bloom",
                              "Empty","R2 Burst",g->pilgrimage.enabled?"R2 Mend":"R3 Mend"};
        snprintf(label,32,"%s",locked[slot]);return;
    }
    /* The source's taught pages use these titles, regardless of the
       underlying native ASL/Loom syntax. Custom pages retain their name. */
    if(!strcmp(src,"inscribe Lantern\nradiance of nearest-lantern becomes 1"))snprintf(label,32,"Light clause");
    else if(!strcmp(src,"warp 1 1 2 thread wind form disc flow jet 1 hold 1 slide 8 bind"))snprintf(label,32,"Wind Jet");
    else if(!strcmp(src,"inscribe Sprout\ngrowth of nearest-sprout becomes 1"))snprintf(label,32,"Bloom");
    else if(!strcmp(src,"warp 0 2 2 thread wind form disc flow repel 2 hold 2 bind"))snprintf(label,32,"Burst");
    else if(!strcmp(src,"inscribe Mending\nmending of self becomes 5")||!strcmp(src,"inscribe Mending\nmending of self becomes 1"))snprintf(label,32,"Mend");
    else if(h->spell_slot_school[slot]==LOOM){
        snprintf(label,32,"Weave");
        for(int j=0;j<SPELL_PAGE_COUNT;j++)if(h->spell_page_names[j][0]&&!strcmp(src,h->spell_pages[j])){
            snprintf(label,32,"%s",h->spell_page_names[j]);break;
        }
    }else if(sscanf(src,"inscribe %31s",label)!=1&&sscanf(src,"seal %31s",label)!=1)snprintf(label,32,"Mandala");
}
