#include "../Tanuki/elemental.h"
#include "../Tanuki/magic.h"
#include "../Leaf/fxgeo.h"
#include <assert.h>
#include <stdlib.h>
#include <stdio.h>
static bool cast(Game *g,const char *src){Spell s;SpellError e;assert(spell_compile(MANDALA,src,&s,&e));return spell_cast(g,&s,&e);}
static AuraPaint paint(Mesh *p,Mesh *s,const Game *g,bool reduced){
    mesh_clear(p);mesh_clear(s);
    return elemental_auras(p,s,g,g->hero.body.pos,V3(1,0,0),V3(0,1,0),true,reduced);
}
int main(void){
    Game *g=calloc(1,sizeof *g);Terrain *t=calloc(1,sizeof *t);assert(g&&t);
    game_init(g,t,12345678,TANUKI,STORY);
    for(int i=0;i<g->creature_count;i++)g->creatures[i].alive=false;
    g->hero.rank=5;g->hero.ink=g->hero.max_ink=100;g->hero.body.pos=V3(0,0,0);
    Creature *a=game_spawn(g,SHELL,V3(0,0,3),true,false,-1);assert(a);a->hp=a->max_hp=100;
    Mesh p={0},s={0};AuraPaint x=paint(&p,&s,g,false);assert(!p.count&&!s.count&&!x.actors);
    assert(cast(g,"inscribe Mark\nsignature of nearest-foe becomes 1"));
    x=paint(&p,&s,g,false);assert(x.marked==1&&!x.wet&&!p.count&&s.count);
    float high=0;for(size_t i=0;i<s.count;i++)high=fmaxf(high,s.v[i].position.y);assert(high>2.7f);
    assert(cast(g,"inscribe Ward\nprotection of self becomes 1"));
    assert(cast(g,"inscribe Mirror\nreflection of self becomes 1"));
    x=paint(&p,&s,g,false);assert(x.ward&&x.mirror&&x.marked&&!p.count);
    assert(cast(g,"inscribe Rain\nwetness of nearest-foe becomes 1"));
    x=paint(&p,&s,g,false);assert(x.wet&&!x.frozen&&p.count);
    assert(cast(g,"inscribe Rime\nfrost-state of nearest-wet becomes 1"));
    x=paint(&p,&s,g,false);assert(x.frozen&&!x.wet&&p.count);
    assert(cast(g,"inscribe Crack\nfracture of nearest-frozen becomes 1"));
    assert(cast(g,"inscribe Flame\nheat of nearest-foe becomes 1"));
    x=paint(&p,&s,g,false);assert(x.burning&&!x.frozen&&!x.wet&&p.count);
    mesh_clear(&p);mesh_clear(&s);
    x=elemental_auras_view(&p,&s,g,g->hero.body.pos,V3(1,0,0),V3(0,1,0),true,false);
    assert(x.burning&&p.count&&p.v[0].surface[0]==191&&p.v[0].surface[3]==255);
        size_t normal=s.count; x=paint(&p,&s,g,true);assert(x.burning&&s.count<=normal);
    g->time+=10;elemental_tick(g,a,10);
    x=paint(&p,&s,g,false);assert(!x.actors&&!x.ward&&!x.mirror&&!p.count&&!s.count);
    printf("Source status art: mark-only has no water; simultaneous five/silver-four gems, wet to ice to burn, reduced flash and complete expiry.\n");
    mesh_free(&p);mesh_free(&s);free(t);free(g);return 0;
}
