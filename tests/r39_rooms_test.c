#include "../Tanuki/world.h"
#include "../Tanuki/reference_terrain.h"
#include "../Tanuki/reference_scenery.h"
#include "../Tanuki/room_contents.h"
#include "../Tanuki/roads.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
typedef struct {int count;RoomSlot slots[16];} SlotCase;
typedef struct {uint32_t id;int town;BuildingKind role;int cottage;uint32_t seed;float x,z,yaw,sx,sy,sz;RoomPlan expected;SlotCase lower,upper;size_t walls;RoomCircle wall[3],door[5];} RoomCase;
#include "fixtures/r39_rooms.h"
#define COUNT(a) (sizeof(a)/sizeof((a)[0]))
static bool eq(float a,float b){return fabsf(a-b)<.001f;}
static bool plan_eq(RoomPlan a,RoomPlan b){
    return eq(a.w,b.w)&&eq(a.d,b.d)&&eq(a.deck,b.deck)&&eq(a.level,b.level)&&eq(a.upper_floor,b.upper_floor)&&
        eq(a.upper_height,b.upper_height)&&eq(a.gap,b.gap)&&eq(a.door_height,b.door_height)&&a.sides==b.sides&&
        a.roof==b.roof&&a.round==b.round&&a.upper==b.upper;
}
static bool layout_eq(RoomContents a,SlotCase b){
    if(a.count!=(size_t)b.count)return false;
    for(size_t k=0;k<a.count;k++){RoomSlot p=a.slots[k],q=b.slots[k];
        if(p.kind!=q.kind||!eq(p.x,q.x)||!eq(p.z,q.z)||!eq(p.width,q.width)||!eq(p.depth,q.depth))return false;}
    return true;
}
static bool circle_eq(RoomCircle a,RoomCircle b){return eq(a.x,b.x)&&eq(a.z,b.z)&&eq(a.r,b.r);}
int main(void){
    unsigned plan=0,layout=0,walls=0,doors=0,bad=0;
    assert(sizeof(Building)==48);
    for(unsigned i=0;i<COUNT(room_cases);i++){
        const RoomCase *a=&room_cases[i];
        Building b={.town=a->town,.role=a->role,.source_room=0xA7,.source_cottage=a->cottage,.seed=a->seed,
                    .pos=V3(a->x,0,a->z),.yaw=a->yaw,.built=true,.hp=12};
        Vec3 raw=room_blueprint(&b);b.width=raw.x*a->sx;b.length=raw.z*a->sz;b.height=raw.y*a->sy;
        RoomPlan p=room_plan(&b);bool ok=plan_eq(p,a->expected);plan+=ok;bad+=!ok;
        if(!ok&&bad<10)fprintf(stderr,"plan %u width %.4f/%.4f depth %.4f/%.4f deck %.4f/%.4f gap %.4f/%.4f upper %d/%d\n",a->id,p.w,a->expected.w,p.d,a->expected.d,p.deck,a->expected.deck,p.gap,a->expected.gap,p.upper,a->expected.upper);
        for(int floor=0;floor<2;floor++){
            RoomContents c=room_contents(&b,floor);ok=layout_eq(c,(floor?a->upper:a->lower));layout+=ok;bad+=!ok;
            if(!ok&&bad<10)fprintf(stderr,"layout %u floor %d count %zu/%d\n",a->id,floor,c.count,(floor?a->upper:a->lower).count);
        }
        RoomCircle w[512],d[5];size_t n=room_source_wall_circles(&b,0,w,512);
        ok=n==a->walls&&n<512&&circle_eq(w[0],a->wall[0])&&circle_eq(w[n/2],a->wall[1])&&circle_eq(w[n-1],a->wall[2]);
        walls+=ok;bad+=!ok;if(!ok&&bad<10)fprintf(stderr,"walls %u count %zu/%zu: %.3f %.3f vs %.3f %.3f\n",a->id,n,a->walls,w[0].x,w[0].z,a->wall[0].x,a->wall[0].z);
        ok=room_source_door_circles(&b,d)==5;for(int k=0;k<5;k++)ok=ok&&circle_eq(d[k],a->door[k]);doors+=ok;bad+=!ok;
    }
    printf("Original physical room plans: %u/%zu. Furniture layouts: %u/%zu. Wall and door circle groups: %u/%zu and %u/%zu.\n",plan,COUNT(room_cases),layout,2*COUNT(room_cases),walls,COUNT(room_cases),doors,COUNT(room_cases));
    assert(reference_terrain_open("assets/reference-terrain.ltg"));
    assert(reference_scenery_open("assets/reference-scenery-mobile.lsc",false));
    Game *g=calloc(1,sizeof *g);Terrain *t=calloc(1,sizeof *t);assert(g&&t);
    game_init(g,t,0,TANUKI,STORY);unsigned actual=0,checked=0;
    for(int k=0;k<g->building_count;k++){
        Building *b=&g->buildings[k];if(!room_is_source(b)||(!b->built&&b->role!=HALL))continue;
        uint32_t id=civic_source_building_id(g,k);
        for(unsigned j=0;j<COUNT(room_cases);j++)if(room_cases[j].id==id){
            checked++;actual+=plan_eq(room_plan(b),room_cases[j].expected);break;
        }
    }
    printf("In-game initial home/hall dimensions and room plans: %u/%u.\n",actual,checked);assert(checked==18&&actual==checked);
    free(g);free(t);reference_scenery_close();reference_terrain_close();return bad?1:0;
}
