#include "economy.h"
#include "life.h"
#include "city.h"
#include "roads.h"
#include "village_plan.h"
#include "room_plan.h"
#include "community.h"
#include <stdio.h>
#include <string.h>
static Vec3 a_point(const CivicRoad *r){return V3(r->ax,0,r->az);}
static Vec3 b_point(const CivicRoad *r){return V3(r->bx,0,r->bz);}
static CivicRoad segment(Vec3 a,Vec3 b,float width,int key,int kind){
    return (CivicRoad){a.x,a.z,b.x,b.z,width,key,0,kind};
}
float civic_road_width(const CivicRoad *r){
    return r->stage==1?fminf(1,r->half*.55f):r->stage==2?fminf(1.8f,r->half*.75f):r->half;
}
static int find(const CivicRoadPlan *p,int key){
    for(int i=0;i<p->count;i++)if(p->built[i].key==key)return i;
    return -1;
}
static float dist(const CivicRoad *r,Vec3 p){return village_segment_distance(p,a_point(r),b_point(r));}
static float score_road(const Game *g,int town,const CivicRoad *r){
    const CivicRoadPlan *p=&g->civic_roads[town];float d=1e6f;
    for(int i=0;i<g->building_count;i++){
        const Building *b=&g->buildings[i];if(b->town!=town||!b->built||b->hp<=0)continue;
        Vec3 door=room_world(b,V3(0,0,room_front(room_plan(b),false)+.7f));
        d=fminf(d,dist(r,door));
    }
    if(d>(g->towns[town].population>=14?13:8))return 1e6f;
    for(int i=0;i<p->count;i++)if(dist(&p->built[i],a_point(r))<2||dist(&p->built[i],b_point(r))<2){d-=4;break;}
    return d;
}
static bool choose(Game *g,int town,CivicRoad *out){
    CivicRoadPlan *p=&g->civic_roads[town];Town *v=&g->towns[town];int stone=0,culture=0,up=-1,advanced=-1;
    for(int i=0;i<p->count;i++){
        int stage=p->built[i].stage;stone+=stage>=2;culture+=stage==3;
        if(stage==1)up=i;if(stage==2)advanced=i;
    }
    if(v->population>=18&&v->turns>=23&&advanced>=0&&culture*3<p->count){*out=p->built[advanced];out->stage=3;return true;}
    if(v->population>=10&&p->count>=2&&up>=0&&stone*2<p->count){*out=p->built[up];out->stage=2;return true;}
    if(p->count>=CIVIC_ROAD_LIMIT)return false;
    float best=1e6f;
    for(int i=0;i<g->building_count;i++){
        const Building *b=&g->buildings[i];if(b->town!=town||!b->built||b->hp<=0||b->role==FARM)continue;
        Vec3 anchor;
        if(city_road_anchor(g,i,&anchor)){
            Vec3 door=room_world(b,V3(0,0,room_front(room_plan(b),false)+.75f));
            int n=(int)ceilf(xzdist(door,anchor)/8);
            for(int j=0;j<n;j++){
                int key=4000+i*8+j;if(find(p,key)>=0)continue;
                if(j>0&&find(p,key-1)<0)break;
                float score=-11+j*.3f;
                if(score<best){best=score;*out=segment(vlerp(anchor,door,j/(float)n),vlerp(anchor,door,(j+1)/(float)n),1.7f,key,1);}
                break;
            }
            continue;
        }
        int key=2000+i;if(find(p,key)>=0)continue;
        Vec3 door=room_world(b,V3(0,0,room_front(room_plan(b),false)+.7f)),nearest={0};
        float distance=1e6f;
        for(int k=0;k<VILLAGE_STREET_COUNT;k++)if(k!=1){
            VillageStreet s=village_street(town,k);Vec3 delta=vsub(s.b,s.a);
            Vec3 q=vadd(s.a,vmul(delta,clampf(vdot(vsub(door,s.a),delta)/vdot(delta,delta),0,1)));
            float d=xzdist(q,door);if(d<distance){nearest=q;distance=d;}
        }
        if(distance>.6f&&distance<18&&distance-20<best){
            *out=segment(door,nearest,1.25f,key,1);best=distance-20;
        }
    }
    for(int k=0;k<VILLAGE_STREET_COUNT;k++){
        if(k==1|| (k>1&&v->population<10))continue; /* no finished commons in a hamlet */
        VillageStreet s=village_street(town,k);int n=(int)ceilf(xzdist(s.a,s.b)/9);
        for(int j=0;j<n;j++){
            int key=k*100+j;if(find(p,key)>=0)continue;
            CivicRoad r=segment(vlerp(s.a,s.b,j/(float)n),vlerp(s.a,s.b,(j+1)/(float)n),s.width,key,0);
            float score=score_road(g,town,&r);if(score<best){best=score;*out=r;}
        }
    }
    if(best<1e6f){out->stage=1;return true;}
    if(v->population>=10&&up>=0){*out=p->built[up];out->stage=2;return true;}
    return false;
}
static int builder(const Game *g,int town){
    int fallback=-1;
    for(int i=0;i<g->creature_count;i++){
        const Creature *c=&g->creatures[i];
        if(!c->alive||!c->citizen||c->hostile||c->soldier||c->town!=town||c->hunger>=9||!life_can_work(g,c)||
           (g->city_projects[town].active&&g->city_projects[town].builder==i+1))continue;
        if(fallback<0)fallback=i;
        if(resident_schedule_kind(g,c)==1)return i;
    }
    return fallback;
}
static bool pay(Game *g,int town,CivicRoad r){
    CivicRoadPlan *p=&g->civic_roads[town];Town *v=&g->towns[town];
    TownResearch *stock=&g->polity.research[town];int units=(int)ceilf(xzdist(a_point(&r),b_point(&r))/5);
    if(r.stage==1){if(p->straw<units)return false;p->straw-=units;return true;}
    int stone=units+(r.stage==3?2:1),wood=r.stage==3?units:0,tools=r.stage==3&&town==5?2:1;
    if(town==3&&r.stage==3){wood=2+units*2;stone=0;}
    if((stone&&stock->stone<stone+3)||(wood&&stock->wood<wood+5)||v->tools<tools+1)return false;
    stock->stone-=stone;stock->wood-=wood;v->tools-=tools;return true;
}
void civic_roads_sync(Game *g){
    for(int t=0;t<TOWN_COUNT;t++){
        CivicRoadPlan *p=&g->civic_roads[t];
        if(g->terrain->road_count[t]!=p->count||
           memcmp(g->terrain->road_surface[t],p->built,p->count*sizeof(CivicRoad))) {
            g->terrain->road_revision++;
            g->terrain->road_count[t]=p->count;
            memcpy(g->terrain->road_surface[t],p->built,p->count*sizeof(CivicRoad));
        }
    }
}
void civic_roads_tick(Game *g){
    if(g->mode!=STORY&&g->mode!=SANDBOX)return;
    for(int t=0;t<TOWN_COUNT;t++){
        Town *v=&g->towns[t];CivicRoadPlan *p=&g->civic_roads[t];if(v->destroyed||v->hunger>=CIVIC_FAMINE||v->population<4)continue;
        p->straw=(uint8_t)fminf(100,p->straw+fmaxf(1,v->population/5));
        int i=builder(g,t);if(i<0)continue;
        if(p->active){
            p->builder=i+1;
            if(resident_schedule_kind(g,&g->creatures[i])!=1)continue;
            if(++p->work<p->required)continue;
            int old=find(p,p->project.key);
            if(old>=0)p->built[old]=p->project;
            else if(p->count<CIVIC_ROAD_LIMIT)p->built[p->count++]=p->project;
            if(v->road_level<p->project.stage)v->road_level=p->project.stage;
            char msg[96];snprintf(msg,sizeof msg,"%s completed a %s road section.",town_defs[t].name,
                p->project.stage==1?"straw":p->project.stage==2?"stone":"cultural");
            community_record(g,CIVIC_REPAIR,t,msg);p->active=false;
        }else{
            CivicRoad road;
            if(choose(g,t,&road)&&pay(g,t,road)){
                p->project=road;p->builder=i+1;p->active=true;p->work=0;
                p->required=1+(uint8_t)ceilf(xzdist(a_point(&road),b_point(&road))/9)+road.stage-1;
            }
        }
    }
    civic_roads_sync(g);
}
bool civic_road_worker_goal(const Game *g,const Creature *c,Vec3 *goal){
    const CivicRoadPlan *p=&g->civic_roads[c->town];
    if(!p->active||p->builder!=(uint16_t)(c-g->creatures+1))return false;
    *goal=vlerp(a_point(&p->project),b_point(&p->project),.5f);
    Vec3 d=vunit(vsub(b_point(&p->project),a_point(&p->project)));
    *goal=vadd(*goal,V3(d.z*.7f,0,-d.x*.7f));
    goal->y=terrain_height(g->terrain,goal->x,goal->z);return true;
}
float civic_road_rise(const Terrain *t,float x,float z){
    float rise=0;
    for(int town=0;town<TOWN_COUNT;town++){
        if(!t->road_count[town]||fabsf(x-town_defs[town].pos.x)>180||fabsf(z-town_defs[town].pos.z)>180)continue;
        for(int k=0;k<t->road_count[town];k++){
            const CivicRoad *r=&t->road_surface[town][k];
            float dx=r->bx-r->ax,dz=r->bz-r->az,px=x-r->ax,pz=z-r->az;
            float f=(px*dx+pz*dz)/fmaxf(.0001f,dx*dx+dz*dz);if(f<0||f>1)continue;
            float d=hypotf(px-f*dx,pz-f*dz)/civic_road_width(r);if(d>=1)continue;
            float h=r->stage==1?.046f:r->stage==2?.105f:.165f;
            rise=fmaxf(rise,h*(1-.30f*d*d)*(1-smoothstep(.78f,1,d)));
        }
    }
    return rise;
}
bool civic_road_near(const Game *g,int town,Vec3 p,float distance){
    const CivicRoadPlan *plan=&g->civic_roads[town];
    for(int k=0;k<plan->count;k++)if(dist(&plan->built[k],p)<distance)return true;
    return false;
}
static Color road_color(int town,int stage){
    const Color cultural[6]={{.57f,.46f,.67f,1},{.66f,.38f,.25f,1},{.57f,.72f,.79f,1},{.60f,.37f,.20f,1},{.49f,.47f,.43f,1},{.30f,.33f,.37f,1}};
    return stage==1?RGB(.68f,.53f,.31f):stage==2?RGB(.57f,.54f,.49f):cultural[town];
}
void civic_roads_model(Mesh *m,const Game *g,int town,Vec3 focus,float range,bool low){
    const CivicRoadPlan *plan=&g->civic_roads[town];
    for(int k=0;k<plan->count;k++){
        const CivicRoad *r=&plan->built[k];Vec3 a=a_point(r),b=b_point(r),forward=vunit(vsub(b,a)),side=V3(forward.z,0,-forward.x);
        if(dist(r,focus)>range+4)continue;
        float width=civic_road_width(r),length=xzdist(a,b);int n=(int)ceilf(length/(low?.75f:.48f)),across=low?4:6;
        Color base=road_color(town,r->stage);
        for(int j=0;j<n;j++)for(int col=0;col<across;col++){
            Vec3 c=vlerp(a,b,j/(float)n),d=vlerp(a,b,(j+1)/(float)n);
            float x=width*(2*col/(float)across-1),y=width*(2*(col+1)/(float)across-1);
            Vec3 q[]={vadd(c,vmul(side,x)),vadd(c,vmul(side,y)),vadd(d,vmul(side,x)),vadd(d,vmul(side,y))};
            for(int v=0;v<4;v++)q[v].y=terrain_height(g->terrain,q[v].x,q[v].z)+.009f;
            float noise=leaf_unit(leaf_hash2(r->key+j*31,col+town*73));
            float pigment=.86f+.17f*noise;
            /* Each mature road has a culture-specific visible construction
               grammar: fired terracotta bonds, alternating frost/cobble
               blocks, boardwalk planks and dark forge edging. */
            if(r->stage==3){
                if(town==1)pigment*=((j+(col/2))%3==0?.85f:1.08f);
                else if(town==2||town==4)pigment*=((j+col)%2?.95f:1.09f);
                else if(town==3)pigment*=j%2?.88f:1.07f;
                else if(town==0||town==5)pigment*=(col==0||col==across-1)?.73f:1.08f;
            }
            Color color=RGB(base.r*pigment,base.g*pigment,base.b*pigment);
            mesh_flat(m,q[0],q[2],q[1],color);mesh_flat(m,q[1],q[2],q[3],color);
            if(r->stage==1&&col%2==0&&xzdist(c,focus)<20){
                Vec3 p0=vlerp(q[0],q[1],.22f+.4f*noise),p1=vlerp(q[2],q[3],.35f+.3f*noise);
                p0.y+=.013f;p1.y+=.013f;Vec3 thin=vmul(side,.026f);
                Color straw=RGB(.82f,.69f,.42f);
                mesh_flat(m,p0,p1,vadd(p0,thin),straw);mesh_flat(m,vadd(p0,thin),p1,vadd(p1,thin),straw);
            }
            if(r->stage==3&&(town==0||town==5)&&j%4==1&&col==across/2&&xzdist(c,focus)<35){
                Vec3 center=vlerp(q[0],q[3],.5f);center.y+=.014f;
                mesh_ring(m,center,.12f,.016f,8,town==0?RGB(.83f,.66f,.95f):RGB(.77f,.64f,.43f));
            }
            if(r->stage>1&&col%2==0&&xzdist(c,focus)<35){
                Vec3 a1=vlerp(q[0],q[2],.91f),b1=vlerp(q[1],q[3],.91f);
                a1.y+=.01f;b1.y+=.01f;
                mesh_flat(m,a1,q[2],b1,RGB(base.r*.64f,base.g*.64f,base.b*.64f));
                mesh_flat(m,b1,q[2],q[3],RGB(base.r*.64f,base.g*.64f,base.b*.64f));
            }
        }
    }
    if(plan->active){
        const CivicRoad *r=&plan->project;
        Vec3 a=a_point(r),b=b_point(r),dir=vunit(vsub(b,a)),side=V3(dir.z,0,-dir.x);
        Vec3 midpoint=vadd(vlerp(a,b,.5f),vmul(side,civic_road_width(r)+.5f));
        if(xzdist(midpoint,focus)<range){
            midpoint.y=terrain_height(g->terrain,midpoint.x,midpoint.z);
            float yaw=atan2f(dir.x,dir.z);
            Color timber=RGB(.44f,.30f,.19f);
            for(int i=0;i<3;i++){
                Vec3 p=vadd(midpoint,vmul(dir,(i-1)*.45f));
                mesh_box(m,vadd(p,V3(0,.16f,0)),V3(.19f,.16f,.22f),yaw,
                    r->stage==1?RGB(.78f,.60f,.33f):RGB(.53f,.50f,.43f));
            }
            for(int i=-1;i<=1;i+=2){
                Vec3 stake=vadd(midpoint,vmul(dir,i*.9f));
                mesh_box(m,vadd(stake,V3(0,.38f,0)),V3(.035f,.38f,.035f),yaw,timber);
            }
            mesh_box(m,vadd(midpoint,V3(0,.64f,0)),V3(.055f,.035f,.9f),yaw,timber);
        }
    }
}
