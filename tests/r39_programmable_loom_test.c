#include "../Tanuki/magic.h"
#include "../Tanuki/reference_terrain.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
typedef struct {int energy,shape,flow,distance,radius,height,power,life,speed;} LoomOracle;
#include "fixtures/r39_language_restarts.h"
static bool run(Game *g,const char *src){
    Spell s;SpellError e;bool ok=spell_compile_with_library(&g->hero,LOOM,src,&s,&e);
    if(!ok){fprintf(stderr,"Compile error: %s\n%s\n",e.message,src);return false;}
    ok=spell_cast(g,&s,&e);if(!ok)fprintf(stderr,"Cast error: %s\n",e.message);return ok;
}
int main(void){
    assert(reference_terrain_open("assets/reference-terrain.ltg"));
    Game *g=calloc(1,sizeof *g),*h=calloc(1,sizeof *h);Terrain *t=calloc(1,sizeof *t);assert(g&&h&&t);
    game_init(g,t,0,TANUKI,TRAINING);g->hero.rank=5;g->hero.ink=g->hero.max_ink=30;
    memset(g->fields,0,sizeof g->fields);*h=*g;
    const char *program="weave Compare\ndefine sized(n) as n + 1\nremember d as 2\nfor each n from range(1,3)\n warp (d,sized(n),2)\n thread wind\n form disc\n flow repel (n)\n hold 2\n bind\nend";
    const char *flat="warp 2 2 2 thread wind form disc flow repel 1 hold 2 bind warp 2 3 2 thread wind form disc flow repel 2 hold 2 bind";
    assert(run(g,program)&&run(h,flat));
    assert(!memcmp(g->fields,h->fields,sizeof g->fields));
    memset(g->fields,0,sizeof g->fields);
    assert(run(g,"weave Targets\nwarp 1 1 2\nbind\nremember first-field as last-field()\nwarp 3 1 2\nbind\nremember second-field as last-field()\nshift (4,0) on first-field\ncut on second-field\nwhen value-of(first-field,field-radius) equals 1\n turn (45) on first-field\nend"));
    assert(g->fields[0].active&&!g->fields[1].active);
    assert(fabsf(xzdist(g->fields[0].pos,g->hero.body.pos)-4)<.01f);
    assert(fabsf(g->fields[0].yaw-g->hero.yaw-LEAF_PI/4)<.001f);
    Field before[MAX_FIELDS];memcpy(before,g->fields,sizeof before);
    assert(!run(g,"weave Stale\nremember f as nearest-field()\ncut on f\nwarp 1 1 1\nbind\nturn 20 on f"));
    assert(!memcmp(before,g->fields,sizeof before));
    assert(!run(g,"weave Abuse\nvigor of self becomes 1"));
    assert(!run(g,"weave Invalid\nwarp (2,7,2)\nbind"));
    assert(!run(g,"weave Invalid\nwarp 2 2 2"));
    Spell s;SpellError e;assert(spell_compile(LOOM,"seal",&s,&e));
    assert(spell_page_put(&g->hero,"LoomMath",LOOM,"weave LoomMath\ndefine side(n) as n + 1",false,&e)>=0);
    memset(g->fields,0,sizeof g->fields);
    assert(run(g,"weave Imported\nimport LoomMath\nwarp (1,side(2),2)\nbind"));
    assert(g->fields[0].radius==3);
    const char *energy[]={"wind","ink"},*shape[]={"disc","ring","beam"},*flow[]={"attract","repel","orbit","jet","updraft"};
    for(unsigned j=0;j<sizeof loom_oracle/sizeof *loom_oracle;j++){
        const LoomOracle *q=&loom_oracle[j];memset(g->fields,0,sizeof g->fields);g->wind=16;g->hero.yaw=0;
        char src[256];snprintf(src,sizeof src,"weave Oracle\nwarp (%d,%d,%d)\nthread %s\nform %s\nflow %s (%d)\nhold (%d)\nslide (%d)\nbind",q->distance,q->radius,q->height,energy[q->energy],shape[q->shape],flow[q->flow],q->power,q->life,q->speed);
        assert(run(g,src));Field *f=&g->fields[0];
        assert(f->active&&f->source==q->energy&&f->shape==q->shape&&f->flow==q->flow);
        assert(fabsf(xzdist(g->hero.body.pos,f->pos)-q->distance)<.001f&&f->radius==q->radius&&f->height==q->height&&f->power==q->power&&f->life==q->life&&f->speed==q->speed);
    }
    printf("Programmable Loom: %zu actual source compiler specifications, typed warps match flat fields, handles stay stable, imports and school limits, no partial effect.\n",sizeof loom_oracle/sizeof *loom_oracle);
    free(g);free(h);free(t);reference_terrain_close();
}
