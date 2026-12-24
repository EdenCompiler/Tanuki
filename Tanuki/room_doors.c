#include "life.h"
#include "room_doors.h"
#include <stdio.h>

bool room_door_valid(const Building *b){return b&&b->built&&b->hp>0&&b->role!=FARM&&b->role!=SHRINE;}
static const RoomDoorState *state(const Game *g,const Building *b){
    if(!g||b<g->buildings||b>=g->buildings+g->building_count)return NULL;
    const RoomDoorState *s=&g->room_doors[b-g->buildings];
    return s->initialized&&s->seed==b->seed?s:NULL;
}
float room_door_angle(const Game *g,const Building *b){
    const RoomDoorState *s=state(g,b);return s?clampf(s->angle,-1.52f,1.52f):0;
}
void room_door_segment(RoomPlan p,float angle,Vec3 *hinge,Vec3 *tip){
    *hinge=V3(-p.gap*.5f,p.deck,room_front(p,false)+.045f);
    *tip=vadd(*hinge,rotate_y(V3(p.gap-.075f,0,0),angle));
}
static float leaf_distance(RoomPlan p,float angle,Vec3 q){
    Vec3 a,b;room_door_segment(p,angle,&a,&b);
    Vec3 d=vsub(b,a);float t=clampf(((q.x-a.x)*d.x+(q.z-a.z)*d.z)/fmaxf(.001f,d.x*d.x+d.z*d.z),0,1);
    return hypotf(q.x-a.x-t*d.x,q.z-a.z-t*d.z);
}
const Building *room_door_near(const Game *g){
    const Building *best=NULL;float distance=2.1f;
    for(int i=0;i<g->building_count;i++){
        const Building *b=&g->buildings[i];if(!room_door_valid(b)||xzdist(g->hero.body.pos,b->pos)>15)continue;
        RoomPlan p=room_plan(b);Vec3 q=room_local(b,g->hero.body.pos);
        if(fabsf(q.x)>1.35f||fabsf(q.z-room_front(p,false))>1.55f||q.y>p.deck+1.2f||q.y<-.5f)continue;
        float d=hypotf(q.x,q.z-room_front(p,false));
        if(d<distance){best=b;distance=d;}
    }
    return best;
}
const char *room_door_hint(const Game *g){
    const Building *b=room_door_near(g);if(!b)return NULL;
    const RoomDoorState *s=state(g,b);
    return s&&s->target_open?"E Close door":"E Open door";
}
bool room_door_interact(Game *g){
    const Building *b=room_door_near(g);if(!b)return false;
    RoomPlan p=room_plan(b);Vec3 q=room_local(b,g->hero.body.pos);
    RoomDoorState *s=&g->room_doors[b-g->buildings];
    if(!state(g,b))*s=(RoomDoorState){.seed=b->seed,.initialized=true,.side=1};
    g->life_auto_doors[b-g->buildings]=false;
    if(s->target_open){
        /* A body in the doorway must clear the full closed-leaf footprint. */
        if(leaf_distance(p,0,q)<g->hero.body.radius+.18f||life_door_occupied(g,(int)(b-g->buildings),.85f)){
            game_notice(g,"Step away from the doorway first.");return true;
        }
        s->target_open=false;game_notice(g,"Closing door.");
    }else{
        if(fabsf(s->angle)<.08f)s->side=q.z>=room_front(p,false)?1:-1;
        s->target_open=true;game_notice(g,"Opening door.");
    }
    return true;
}
void room_doors_step(Game *g,float dt){
    for(int i=0;i<g->building_count;i++){
        const Building *b=&g->buildings[i];RoomDoorState *s=&g->room_doors[i];
        if(!room_door_valid(b)){s->initialized=false;continue;}
        if(!state(g,b))continue;
        if(!s->target_open&&life_door_occupied(g,i,.85f)){s->target_open=true;g->life_auto_doors[i]=true;}
        float target=s->target_open?(s->side<0?-1.50f:1.50f):0;
        float angle=s->angle+clampf(target-s->angle,-dt*4.6f,dt*4.6f);
        if(fabsf(angle-s->angle)<.0001f)continue;
        /* Check the actual swept leaf, including intermediate angles. If
           a player approaches during closure it reopens instead of trapping. */
        if(xzdist(g->hero.body.pos,b->pos)<15){
            RoomPlan p=room_plan(b);Vec3 q=room_local(b,g->hero.body.pos);
            bool blocked=false;
            if(q.y>=p.deck-.3f&&q.y<p.deck+p.door_height){
                float old=leaf_distance(p,s->angle,q);
                for(int k=1;k<=4;k++){
                    float d=leaf_distance(p,lerpf(s->angle,angle,k*.25f),q);
                    if(d<g->hero.body.radius+.08f&&d+.002f<old){blocked=true;break;}
                }
            }
            if(blocked){
                if(!s->target_open){s->target_open=true;game_notice(g,"Door reopened: doorway occupied.");}
                continue;
            }
        }
        s->angle=angle;
    }
}
bool room_door_crossed(const Game *g,const Building *b,Vec3 old,Vec3 next,float radius){
    if(!room_door_valid(b))return false;RoomPlan p=room_plan(b);
    if(next.y<p.deck-.5f||next.y>p.deck+p.door_height)return false;
    float angle=room_door_angle(g,b),limit=radius+.07f,prior=leaf_distance(p,angle,old);
    for(int k=1;k<=6;k++){
        float d=leaf_distance(p,angle,vlerp(old,next,k/6.f));
        if(d<limit&&(prior>=limit||d+.001f<prior))return true;
    }
    return false;
}

size_t room_source_wall_circles(const Building *b,int floor,RoomCircle *out,size_t cap){
    if(!b||!out)return 0;RoomPlan p=room_plan(b);if(!p.source)return 0;
    float upper=room_scale(p,floor==1);size_t count=0;
    for(unsigned face=0;face<p.sides;face++){
        Vec3 a=room_corner(p,floor==1,face),z=room_corner(p,floor==1,(face+1)%p.sides);
        float width=(p.round?2*p.w*sinf(LEAF_PI/p.sides)/p.sx:
                     (face%2?2*p.d/p.sz:2*p.w/p.sx))*upper;
        int parts=face==0&&floor==0?2:1;
        for(int k=0;k<parts;k++){
            float lo=-.5f*width,hi=.5f*width;
            if(parts==2){if(k==0)hi=-.5f*p.gap/p.sx;else lo=.5f*p.gap/p.sx;}
            int n=(int)fmaxf(1,ceilf((hi-lo)/.48f));
            for(int j=0;j<=n;j++){
                float u=(lerpf(lo,hi,(float)j/n)+width*.5f)/width;
                Vec3 q=room_world(b,vlerp(a,z,u));
                if(count<cap)out[count]=(RoomCircle){q.x,q.z,parts==2?.15f:.30f};
                count++;
            }
        }
    }
    return count;
}
size_t room_source_door_circles(const Building *b,RoomCircle out[5]){
    if(!b||!out)return 0;RoomPlan p=room_plan(b);if(!p.source)return 0;
    for(int i=0;i<5;i++){
        Vec3 q=room_world(b,V3(lerpf(-p.gap*.5f,p.gap*.5f,i*.25f),0,room_front(p,false)));
        out[i]=(RoomCircle){q.x,q.z,.18f};
    }
    return 5;
}
