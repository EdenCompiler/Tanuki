#include "../Tanuki/roads.h"
#include "../Tanuki/world.h"
#include "../Tanuki/reference_terrain.h"
#include "../Tanuki/reference_scenery.h"
#include "../Tanuki/community.h"
#include "../Tanuki/life.h"
#include "../Tanuki/room_doors.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
typedef struct {float x,z,y;uint8_t room,request,open;} RoomTravelSample;
typedef struct {int town;uint32_t person,home;float sx,sz,speed;RoomTravelSample samples[100];} RoomTravel;
#include "fixtures/r39_room_travel.h"
#define COUNT(a) (sizeof(a)/sizeof((a)[0]))
int main(void){
    assert(reference_terrain_open("assets/reference-terrain.ltg"));
    assert(reference_scenery_open("assets/reference-scenery-mobile.lsc",false));
    Game *g=calloc(1,sizeof *g),*cold=calloc(1,sizeof *cold);Terrain *t=calloc(1,sizeof *t);assert(g&&cold&&t);
    unsigned xz=0,states=0,cold_equal=0,checks=0,entered=0,exited=0,raised=0,bad=0;
    for(unsigned k=0;k<COUNT(room_travel);k++){
        const RoomTravel *a=&room_travel[k];game_init(g,t,0,TANUKI,STORY);
        int actor=-1,home=-1;
        for(int i=0;i<g->creature_count;i++){
            Creature *c=&g->creatures[i];const ResidentLife *l=life_record(g,c);
            if(l&&resident_reference_identity(g,c,l)==a->person)actor=i;
            else c->alive=false;
        }
        for(int i=0;i<g->building_count;i++)if(civic_source_building_id(g,i)==a->home)home=i;
        assert(actor>=0&&home>=0);
        Creature *c=&g->creatures[actor];ResidentLife *l=&g->life[actor];const Building *house=&g->buildings[home];
        assert(house->built&&room_is_source(house));
        c->body.pos=V3(a->sx,terrain_height(t,a->sx,a->sz),a->sz);c->body.velocity=V3(0,0,0);
        g->households[actor].home=(uint16_t)home+1;l->room=l->door=l->work=0;l->hunger=l->fatigue=0;
        g->resident_routes[actor]=(ResidentRoute){0};g->resident_minds[actor]=(ResidentMind){0};
        g->hero.body.pos=V3(a->sx+10,0,a->sz);
        *cold=*g;cold->cold_count=1;cold->creatures[actor].alive=false;
        ColdCitizen *p=&cold->cold_people[0];
        *p=(ColdCitizen){.life=*l,.pos=c->body.pos,.yaw=c->yaw,.hp=c->hp,.name_key=c->name_key,.town=(uint8_t)c->town,
            .role=(uint8_t)c->role,.species=(uint8_t)c->species,.job=c->job,.temperament=c->temperament,.appearance=c->appearance,
            .home=(uint16_t)home+1,.flags=c->handborn?1:0};
        bool was_inside=false;
        for(int i=0;i<100;i++){
            float now=(i<50?5.f:40.f)+(i%50)*.05f;
            g->time=cold->time=now;
            life_doors_step(g);life_doors_step(cold);
            room_doors_step(g,.05f);room_doors_step(cold,.05f);
            life_reference_move(g,c,.05f,a->speed);life_cold_step(cold,.05f);
            const RoomTravelSample *e=&a->samples[i];
            bool match=xzdist(c->body.pos,V3(e->x,0,e->z))<.04f;
            bool state=(l->room!=0)==e->room&&(l->door!=0)==e->request&&g->room_doors[home].target_open==e->open;
            bool equal=xzdist(c->body.pos,p->pos)<.005f&&fabsf(c->body.pos.y-p->pos.y)<.005f&&
                l->room==p->life.room&&l->door==p->life.door&&g->room_doors[home].target_open==cold->room_doors[home].target_open;
            xz+=match;states+=state;cold_equal+=equal;checks++;
            if(!match||!state||!equal){if(bad<15)fprintf(stderr,"town %d frame %d: C %.3f %.3f flags %d %d %d versus src %.3f %.3f %d %d %d, cold %.3f %.3f\n",
                a->town,i,c->body.pos.x,c->body.pos.z,l->room!=0,l->door!=0,g->room_doors[home].target_open,e->x,e->z,e->room,e->request,e->open,p->pos.x,p->pos.z);bad++;}
            if(l->room){was_inside=true;RoomPlan plan=room_plan(house);
                float ground=terrain_height(t,c->body.pos.x,c->body.pos.z);
                float expected=fmaxf(ground,house->pos.y+plan.deck+.035f*plan.sy);
                if(fabsf(c->body.pos.y-expected)<.01f)raised++;}
        }
        entered+=was_inside;exited+=was_inside&&!l->room;
        /* Door reservation includes a cold occupant even after request clear. */
        p->life.door=0;p->life.room=0;RoomPlan plan=room_plan(house);
        p->pos=room_world(house,V3(0,0,room_front(plan,false)));
        assert(life_door_occupied(cold,home,.85f));
        cold->room_doors[home].initialized=true;cold->room_doors[home].seed=house->seed;cold->room_doors[home].target_open=true;
        cold->life_auto_doors[home]=true;life_doors_step(cold);assert(cold->room_doors[home].target_open);
    }
    printf("Original room travel: %u/%u positions, %u/%u logical doors/rooms. Active/cold equivalent: %u/%u. Entered %u/%zu and exited %u/%zu, raised floor %u frames.\n",xz,checks,states,checks,cold_equal,checks,entered,COUNT(room_travel),exited,COUNT(room_travel),raised);
    assert(entered==COUNT(room_travel)&&exited==COUNT(room_travel)&&raised>0);
    /* Drive the real game-step dispatcher, not only its shared walk helper. */
    const RoomTravel *a=room_travel;game_init(g,t,0,TANUKI,STORY);
    int actor=-1,home=-1;for(int i=0;i<g->creature_count;i++){
        Creature *c=&g->creatures[i];const ResidentLife *l=life_record(g,c);
        if(l&&resident_reference_identity(g,c,l)==a->person)actor=i;else c->alive=false;
    }
    for(int i=0;i<g->building_count;i++)if(civic_source_building_id(g,i)==a->home)home=i;
    assert(actor>=0&&home>=0);
    Creature *walker=&g->creatures[actor];ResidentLife *life=&g->life[actor];
    walker->body.pos=V3(a->sx,terrain_height(t,a->sx,a->sz),a->sz);
    walker->body.velocity=V3(0,0,0);walker->body.grounded=true;
    g->households[actor].home=(uint16_t)home+1;life->room=life->door=life->work=0;life->hunger=life->fatigue=0;
    g->resident_routes[actor]=(ResidentRoute){0};g->resident_minds[actor]=(ResidentMind){0};
    float hx=a->sx+10,hz=a->sz;g->hero.body.pos=V3(hx,terrain_height(t,hx,hz),hz);
    unsigned loop_positions=0,loop_states=0;
    for(int i=0;i<100;i++){
        if(i==0)g->time=4.95f;else if(i==50)g->time=39.95f;
        game_step(g,(MoveInput){0},.05f);
        const RoomTravelSample *e=&a->samples[i];
        loop_positions+=xzdist(walker->body.pos,V3(e->x,0,e->z))<.04f;
        loop_states+=(life->room!=0)==e->room&&(life->door!=0)==e->request;
    }
    printf("Ordinary game-step indoor route: %u/100 positions and %u/100 room/request states.\n",loop_positions,loop_states);
    assert(loop_positions>=99&&loop_states>=98);
    free(g);free(cold);free(t);reference_scenery_close();reference_terrain_close();return bad?1:0;
}
